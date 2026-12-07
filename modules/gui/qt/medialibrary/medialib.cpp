/*****************************************************************************
 * Copyright (C) 2019 VLC authors and VideoLAN
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * ( at your option ) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#include "medialib.hpp"
#include "mlhelper.hpp"
#include "playlist/playlist_controller.hpp"
#include "util/shared_input_item.hpp"

#include <algorithm>
#include <QScopeGuard>
#include <random>
#include <string>
#include <unordered_set>
#include <utility>
#include <map>
#include <tuple>
#include <vector>

#include <QQmlEngine>

MediaLib::MediaLib(qt_intf_t *_intf, vlc::playlist::PlaylistController* playlistController, QObject *_parent)
    : QObject( _parent )
    , m_intf( _intf )
    , m_playlistController(playlistController)
    , m_ml( vlc_ml_instance_get( _intf ) )
    , m_event_cb( nullptr, [this](vlc_ml_event_callback_t* cb ) {
        vlc_ml_event_unregister_callback( m_ml, cb );
      })
{
    m_event_cb.reset( vlc_ml_event_register_callback( m_ml, MediaLib::onMediaLibraryEvent,
                                                      this ) );
    m_runner = new ThreadRunner();

    m_lastQueueCount = m_playlistController->count();

    connect(m_playlistController, &vlc::playlist::PlaylistController::countChanged, this, [this](int count) {
        const bool added = count > m_lastQueueCount;
        m_lastQueueCount = count;
        if (!m_queueShuffled)
            return;
        if (count == 0)
        {
            // An emptied queue has no order to go back to
            m_queueShuffled = false;
            m_orderBeforeShuffle.clear();
            emit queueShuffledChanged();
        }
        else if (added)
        {
            // New tracks go to the end of the saved order, and are shuffled in
            std::unordered_set<vlc_playlist_item_t*> known;
            for (const PlaylistItem& item : std::as_const(m_orderBeforeShuffle))
                known.insert(item.raw());
            for (const PlaylistItem& item : m_playlistController->items())
                if (!known.count(item.raw()))
                    m_orderBeforeShuffle.push_back(item);
            m_passReshuffled = false;
            shuffleQueue(ShuffleScope::Upcoming);
        }
    });

    // Repeat all: reshuffle the next pass while the last work is playing
    connect(m_playlistController, &vlc::playlist::PlaylistController::currentIndexChanged, this, [this](ssize_t index) {
        if (index < m_lastQueueIndex)
            m_passReshuffled = false; // a new pass has begun (or the user jumped back)
        m_lastQueueIndex = static_cast<int>(index);
        if (m_queueShuffled && !m_passReshuffled
            && m_playlistController->getRepeatMode() == vlc::playlist::PlaylistController::PLAYBACK_REPEAT_ALL)
            shuffleQueue(ShuffleScope::PassEnd);
    });
}

MediaLib::~MediaLib()
{
    m_runner->destroy();
}

static void convertMLItemToPlaylistMedias(vlc_medialibrary_t* ml, const MLItemId & itemId, const QStringList &options, QVector<vlc::playlist::Media>& medias)
{
    //invalid item
    if (itemId.id == 0)
        return;

    if (itemId.type == VLC_ML_PARENT_UNKNOWN)
    {
        SharedInputItem item( vlc_ml_get_input_item( ml, itemId.id ), false );
        if (item)
            medias.push_back(vlc::playlist::Media(item.get(), options));
    }
    else
    {
        vlc_ml_query_params_t query = vlc_ml_query_params_create();
        ml_unique_ptr<vlc_ml_media_list_t> media_list(vlc_ml_list_media_of( ml, &query, itemId.type, itemId.id));
        if (media_list == nullptr || media_list->i_nb_items == 0)
            return;

        for (const vlc_ml_media_t* m : mediaToPlay( media_list.get(), itemId.type ))
        {
            SharedInputItem item(vlc_ml_get_input_item( ml, m->i_id ), false);
            medias.push_back(vlc::playlist::Media(item.get(), options));
        }
    }
}

static void convertQUrlToPlaylistMedias(QUrl mrl, const QStringList& options, QVector<vlc::playlist::Media>& medias)
{
    vlc::playlist::Media media{ mrl.toString(QUrl::FullyEncoded), mrl.fileName(), options };
    medias.push_back(media);
}

static void convertQStringToPlaylistMedias(const QString &mrl, const QStringList& options, QVector<vlc::playlist::Media>& medias)
{
    vlc::playlist::Media media{ mrl, mrl, options };
    medias.push_back(media);
}


static void convertQVariantListToPlaylistMedias(vlc_medialibrary_t* ml, QVariantList itemIdList, const QStringList& options, QVector<vlc::playlist::Media>& medias)
{
    for (const QVariant& varValue: itemIdList)
    {
        if (varValue.canConvert<QUrl>())
        {
            auto mrl = varValue.value<QUrl>();
            convertQUrlToPlaylistMedias(mrl, options, medias);
        }
        else if (varValue.canConvert<QString>())
        {
            auto mrl = varValue.value<QString>();
            convertQStringToPlaylistMedias(mrl, options, medias);
        }
        else if (varValue.canConvert<MLItemId>())
        {
            MLItemId itemId = varValue.value<MLItemId>();
            convertMLItemToPlaylistMedias(ml, itemId, options, medias);
        }
        // else ignore
    }
}

MLItemId MediaLib::deserializeMlItemIdFromString(const QString& serialized_id) {
    return MLItemId::fromString(serialized_id);
}

void MediaLib::addToPlaylist(const QString& mrl, const QStringList &options)
{
    QVector<vlc::playlist::Media> medias;
    convertQStringToPlaylistMedias(mrl, options, medias);
    m_playlistController->append(medias, false);
}

void MediaLib::addToPlaylist(const QUrl& mrl, const QStringList &options)
{
    QVector<vlc::playlist::Media> medias;
    convertQUrlToPlaylistMedias(mrl, options, medias);
    m_playlistController->append(medias, false);
}

// A specific item has been asked to be added to the playlist
void MediaLib::addToPlaylist(const MLItemId & itemId, const QStringList &options)
{
    struct Context {
        QVector<vlc::playlist::Media> medias;
    };
    runOnMLThread<Context>(this,
    //ML thread
    [itemId, options]
    (vlc_medialibrary_t* ml, Context& ctx){
        convertMLItemToPlaylistMedias(ml, itemId, options, ctx.medias);
    },
    //UI thread
    [this](quint64, Context& ctx){
        if (!ctx.medias.empty())
            m_playlistController->append(ctx.medias, false);
    });
}

void MediaLib::addToPlaylist(const QVariantList& itemIdList, const QStringList &options)
{
    struct Context {
        QVector<vlc::playlist::Media> medias;
    };
    runOnMLThread<Context>(this,
    //ML thread
    [itemIdList, options]
    (vlc_medialibrary_t* ml, Context& ctx)
    {
        convertQVariantListToPlaylistMedias(ml, itemIdList, options, ctx.medias);
    },
    //UI thread
    [this](quint64, Context& ctx){
        if (!ctx.medias.empty())
            m_playlistController->append(ctx.medias, false);
    });
}

// A specific item has been asked to be played,
// so it's added to the playlist and played
void MediaLib::addAndPlay(const MLItemId & itemId, const QStringList &options )
{
    struct Context {
        QVector<vlc::playlist::Media> medias;
    };
    runOnMLThread<Context>(this,
    //ML thread
    [itemId, options]
    (vlc_medialibrary_t* ml, Context& ctx)
    {
        convertMLItemToPlaylistMedias(ml, itemId, options, ctx.medias);
    },
    //UI thread
    [this](quint64, Context& ctx){
        if (!ctx.medias.empty())
            m_playlistController->append(ctx.medias, true);
    });


}

void MediaLib::shuffleQueueByWork()
{
    shuffleQueue(ShuffleScope::All);
}

void MediaLib::shuffleQueue(ShuffleScope scope)
{
    // One at a time: remember the strongest request made meanwhile
    if (m_shuffleBusy)
    {
        m_pendingShuffle = m_pendingShuffle ? std::max(*m_pendingShuffle, scope) : scope;
        return;
    }

    const QVector<PlaylistItem> items = m_playlistController->items();
    if (items.size() < 2)
        return;
    const int currentIndex = [&] {
        const int index = m_playlistController->currentIndex();
        return index < items.size() ? index : -1;
    }();

    auto mrls = std::make_shared<std::vector<std::string>>();
    mrls->reserve(items.size());
    for (const auto& item : items)
    {
        input_item_t* input = item.inputItem();
        char* uri = input ? input_item_GetURI(input) : nullptr;
        mrls->emplace_back(uri ? uri : "");
        free(uri);
    }

    struct Ctx { std::vector<QueueTrackInfo> info; };
    const auto cache = m_queueInfoCache;
    m_shuffleBusy = true;

    runOnMLThread<Ctx>(this,
    //ML thread
    [mrls, cache](vlc_medialibrary_t* ml, Ctx& ctx) {
        ctx.info.resize(mrls->size());
        for (size_t i = 0; i < mrls->size(); ++i)
        {
            const std::string& mrl = (*mrls)[i];
            if (mrl.empty())
                continue;
            const auto cached = cache.constFind(QString::fromStdString(mrl));
            if (cached != cache.constEnd())
            {
                ctx.info[i] = *cached;
                continue;
            }
            ml_unique_ptr<vlc_ml_media_t> media(vlc_ml_get_media_by_mrl(ml, mrl.c_str()));
            if (!media || media->i_work_id <= 0)
                continue;
            QueueTrackInfo& info = ctx.info[i];
            info.work = media->i_work_id;
            if (media->i_subtype == VLC_ML_MEDIA_SUBTYPE_ALBUMTRACK)
            {
                info.album = media->album_track.i_album_id;
                info.disc = media->album_track.i_disc_nb;
                info.track = media->album_track.i_track_nb;
            }
        }
    },
    //UI thread
    [this, items, mrls, scope, currentIndex](quint64, Ctx& ctx) {
        const auto done = qScopeGuard([this] {
            m_shuffleBusy = false;
            if (m_pendingShuffle)
            {
                const ShuffleScope next = *m_pendingShuffle;
                m_pendingShuffle.reset();
                shuffleQueue(next);
            }
        });

        for (size_t i = 0; i < mrls->size(); ++i)
            if (!(*mrls)[i].empty())
                m_queueInfoCache.insert(QString::fromStdString((*mrls)[i]), ctx.info[i]);

        const int count = items.size();
        // Items of one work of one recording share a key; any other item is alone
        using Key = std::pair<int64_t, int64_t>;
        const auto keyOf = [&ctx](int i) {
            return ctx.info[i].work > 0 ? Key{ctx.info[i].work, ctx.info[i].album}
                                        : Key{-1 - i, 0};
        };
        const bool currentHasWork = currentIndex >= 0 && ctx.info[currentIndex].work > 0;

        // The part of the queue that is shuffled: [first, last)
        int first = 0;
        int last = count;
        bool pinCurrentWork = false; // the rest of the current work goes first
        if (scope == ShuffleScope::Upcoming && currentIndex >= 0)
        {
            first = currentIndex + 1;
            pinCurrentWork = currentHasWork;
        }
        else if (scope == ShuffleScope::PassEnd)
        {
            if (currentIndex < 0)
                return;
            // Only when the current work is the last one of the queue
            const Key currentKey = keyOf(currentIndex);
            for (int i = currentIndex + 1; i < count; ++i)
                if (keyOf(i) != currentKey)
                    return;
            int start = currentIndex;
            while (currentHasWork && start > 0 && keyOf(start - 1) == currentKey)
                --start;
            last = start;
            if (last < 2)
                return;
            m_passReshuffled = true;
        }
        if (last - first < 1)
            return;

        // Movements keep the recording's order (disc, track) when it is known,
        // the current queue order otherwise
        const auto sortMembers = [&ctx](std::vector<int>& members) {
            if (members.size() < 2)
                return;
            const bool ordered = std::all_of(members.begin(), members.end(),
                                             [&ctx](int i) { return ctx.info[i].track > 0; });
            if (ordered)
                std::stable_sort(members.begin(), members.end(), [&ctx](int a, int b) {
                    return std::tie(ctx.info[a].disc, ctx.info[a].track)
                         < std::tie(ctx.info[b].disc, ctx.info[b].track);
                });
        };

        std::vector<std::vector<int>> groups;
        std::vector<int> pinned;
        std::map<Key, size_t> groupOfKey;
        const Key currentKey = currentIndex >= 0 ? keyOf(currentIndex) : Key{};
        for (int i = first; i < last; ++i)
        {
            if (pinCurrentWork && keyOf(i) == currentKey)
            {
                pinned.push_back(i);
                continue;
            }
            const Key key = keyOf(i);
            const auto it = groupOfKey.find(key);
            if (it == groupOfKey.end())
            {
                groupOfKey.emplace(key, groups.size());
                groups.push_back({i});
            }
            else
                groups[it->second].push_back(i);
        }
        sortMembers(pinned);
        for (auto& group : groups)
            sortMembers(group);

        std::mt19937 rng{std::random_device{}()};
        std::shuffle(groups.begin(), groups.end(), rng);

        QVector<PlaylistItem> wanted;
        wanted.reserve(count);
        for (int i = 0; i < first; ++i)
            wanted.push_back(items[i]);
        for (int i : pinned)
            wanted.push_back(items[i]);
        for (const auto& group : groups)
            for (int i : group)
                wanted.push_back(items[i]);
        for (int i = last; i < count; ++i)
            wanted.push_back(items[i]);

        // Items by value: keeps working if the queue changed in the meantime
        m_playlistController->reorder(wanted);
    });
}

void MediaLib::toggleQueueShuffle()
{
    if (m_queueShuffled)
    {
        m_playlistController->reorder(m_orderBeforeShuffle);
        m_orderBeforeShuffle.clear();
    }
    else
    {
        // The work-aware shuffle replaces the random playback order
        if (m_playlistController->isRandom())
            m_playlistController->setRandom(false);
        m_orderBeforeShuffle = m_playlistController->items();
        m_queueInfoCache.clear();
        m_lastQueueCount = m_orderBeforeShuffle.size();
        m_passReshuffled = false;
        shuffleQueueByWork();
    }
    m_queueShuffled = !m_queueShuffled;
    emit queueShuffledChanged();
}

void MediaLib::addAndPlay(const QString& mrl, const QStringList &options)
{
    vlc::playlist::Media media{ mrl, mrl, options };
    m_playlistController->append( QVector<vlc::playlist::Media>{media}, true );
}

void MediaLib::addAndPlay(const QUrl& mrl, const QStringList &options)
{
    vlc::playlist::Media media{ mrl.toString(QUrl::FullyEncoded), mrl.fileName(), options };
    m_playlistController->append( QVector<vlc::playlist::Media>{media}, true );
}


void MediaLib::addAndPlay(const QVariantList& itemIdList, const QStringList &options)
{
    struct Context {
        QVector<vlc::playlist::Media> medias;
    };
    runOnMLThread<Context>(this,
    //ML thread
    [itemIdList, options]
    (vlc_medialibrary_t* ml, Context& ctx)
    {
        convertQVariantListToPlaylistMedias(ml, itemIdList, options, ctx.medias);
    },
    //UI thread
    [this](quint64, Context& ctx){
        if (!ctx.medias.empty())
            m_playlistController->append(ctx.medias, true);
    });
}

void MediaLib::insertIntoPlaylist(const size_t index, const QVariantList &itemIdList, const QStringList &options)
{
    struct Context {
        QVector<vlc::playlist::Media> medias;
    };
    runOnMLThread<Context>(this,
    //ML thread
    [itemIdList, options]
    (vlc_medialibrary_t* ml, Context& ctx )
    {
        convertQVariantListToPlaylistMedias(ml, itemIdList, options, ctx.medias);
    },
    //UI thread
    [this, index]
    (quint64, Context& ctx) {
        if (!ctx.medias.isEmpty())
            m_playlistController->insert( index, ctx.medias );
    });
}

void MediaLib::reload()
{
    runOnMLThread(this,
    //ML thread
    [](vlc_medialibrary_t* ml){
        vlc_ml_reload_folder(ml, nullptr);
    });
}

void MediaLib::mlInputItem(const QVector<MLItemId>& itemIdVector, QJSValue callback)
{
    if (!callback.isCallable()) // invalid argument
    {
        msg_Warn(m_intf, "callback is not callbable");
        return;
    }

    struct Ctx {
        std::vector<SharedInputItem> items;
    };

    if (itemIdVector.empty())
    {
        //call the callback with and empty list
        auto jsEngine = qjsEngine(this);
        if (!jsEngine)
            return;
        auto jsArray = jsEngine->newArray(0);
        callback.call({jsArray});
        return;
    }

    auto it = m_inputItemQuery.find(itemIdVector);

    if (it == m_inputItemQuery.end())
    {
        it = m_inputItemQuery.insert(itemIdVector, {callback});
    }
    else
    {
        // be patient

        for (const auto& it2 : it.value())
        {
            if (callback.strictlyEquals(it2))
                return;
        }

        it.value().push_back(callback); // FIXME: Use an ordered set
        return;
    }

    runOnMLThread<Ctx>(this,
    //ML thread
    [itemIdVector](vlc_medialibrary_t* ml, Ctx& ctx){
        for (auto mlId : itemIdVector)
        {
            // NOTE: When we have a parent it's a collection of media(s).
            if (mlId.type == VLC_ML_PARENT_UNKNOWN)
            {
                ctx.items.emplace_back(vlc_ml_get_input_item(ml, mlId.id), false);
            }
            else
            {
                ml_unique_ptr<vlc_ml_media_list_t> list;

                vlc_ml_query_params_t query = vlc_ml_query_params_create();

                list.reset(vlc_ml_list_media_of(ml, &query, mlId.type, mlId.id));

                if (list == nullptr)
                    continue;

                for (const vlc_ml_media_t* media : mediaToPlay(list.get(), mlId.type))
                    ctx.items.emplace_back(vlc_ml_get_input_item(ml, media->i_id), false);
            }
        }
    },
    //UI thread
    [this, it](quint64, Ctx& ctx) mutable
    {
        auto jsEngine = qjsEngine(this);
        if (!jsEngine)
            return;

        auto jsArray = jsEngine->newArray(ctx.items.size());

        int i  = 0;
        for (const auto& inputItem : ctx.items)
        {
            jsArray.setProperty(i, jsEngine->toScriptValue(inputItem));
            i++;
        }

        for (const auto& cb : std::as_const(it.value()))
        {
            cb.call({jsArray});
        }

        m_inputItemQuery.erase(it);
    });
}

vlc_ml_event_callback_t* MediaLib::registerEventListener( void (*callback)(void*, const vlc_ml_event_t*), void* data)
{
    return vlc_ml_event_register_callback( m_ml , callback , data ) ;
}

void MediaLib::unregisterEventListener(vlc_ml_event_callback_t* cb)
{
    vlc_ml_event_unregister_callback( m_ml , cb );
}

void MediaLib::onMediaLibraryEvent( void* data, const vlc_ml_event_t* event )
{
    MediaLib* self = static_cast<MediaLib*>( data );
    switch ( event->i_type )
    {
        case VLC_ML_EVENT_PARSING_PROGRESS_UPDATED:
        {
            int percent =  event->parsing_progress.i_percent;
            QMetaObject::invokeMethod(self, [self, percent]() {
                self->m_parsingProgress = percent;
                self->emit parsingProgressChanged(percent);
            });
            break;
        }
        case VLC_ML_EVENT_DISCOVERY_STARTED:
        {
            QMetaObject::invokeMethod(self, [self]() {
                self->m_discoveryPending = true;
                self->emit discoveryPendingChanged(self->m_discoveryPending);
                self->emit discoveryStarted();
            });
            break;
        }
        case VLC_ML_EVENT_DISCOVERY_PROGRESS:
        {
            const QUrl entryPoint{ event->discovery_progress.psz_entry_point };
            const QString entryPointStr = entryPoint.isLocalFile()
                                              ? entryPoint.toLocalFile()
                                              : entryPoint.toDisplayString();

            QMetaObject::invokeMethod(self, [self, entryPointStr]() {
                self->m_discoveryEntryPoint = entryPointStr;
                self->emit discoveryEntryPointChanged(entryPointStr);
            });
            break;
        }
        case VLC_ML_EVENT_DISCOVERY_COMPLETED:
        {
            QMetaObject::invokeMethod(self, [self]() {
                self->m_discoveryPending = false;
                self->emit discoveryPendingChanged(self->m_discoveryPending);
                self->emit discoveryCompleted();
            });
            break;
        }
        case VLC_ML_EVENT_BACKGROUND_IDLE_CHANGED:
        {
            bool idle = event->background_idle_changed.b_idle;
            QMetaObject::invokeMethod(self, [self, idle]() {
                self->m_idle = idle;
                self->emit idleChanged();
            });
            break;
        }
        default:
            break;
    }
}

quint64 MediaLib::runOnMLThread(const QObject* obj,
                std::function< void(vlc_medialibrary_t* ml)> mlCb,
                std::function< void()> uiCb,
                const char* queue)
{
    struct NoCtx{};
    return m_runner->runOnThread<NoCtx>(obj,
    [mlCb, ml=m_ml](NoCtx&){
        mlCb(ml);
    },
    [uiCb](quint64, NoCtx&){
        uiCb();
    },
    queue);
}

quint64 MediaLib::runOnMLThread(const QObject* obj,
                std::function< void(vlc_medialibrary_t* ml)> mlCb,
                std::function< void(quint64)> uiCb, const char* queue)
{
    struct NoCtx{};
    return m_runner->runOnThread<NoCtx>(obj,
    [mlCb, ml=m_ml](NoCtx&){
        mlCb(ml);
    },
    [uiCb](quint64 requestId, NoCtx&){
        uiCb(requestId);
    },
    queue);
}

quint64 MediaLib::runOnMLThread(const QObject* obj,
                std::function< void(vlc_medialibrary_t* ml)> mlCb,
                const char* queue)
{
    struct NoCtx{};
    return m_runner->runOnThread<NoCtx>(obj,
    [mlCb, ml=m_ml](NoCtx&){
        mlCb(ml);
    },
    [](quint64, NoCtx&){
    },
    queue);
}

void MediaLib::cancelMLTask(const QObject* object, quint64 taskId)
{
    m_runner->cancelTask(object, taskId);
}

