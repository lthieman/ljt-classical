/*****************************************************************************
 * mlradio.cpp: LJT-Classical radio mode (desktop side)
 *****************************************************************************
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * ( at your option ) any later version.
 *****************************************************************************/
#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "mlradio.hpp"

#include <algorithm>
#include <cmath>

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QFrame>
#include <QLineEdit>
#include <QLabel>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>

#include <vlc_media_library.h>
#include <vlc_input_item.h>

#include "medialib.hpp"
#include "mlhelper.hpp"
#include "player/player_controller.hpp"
#include "playlist/playlist_controller.hpp"
#include "util/shared_input_item.hpp"

using vlc::playlist::PlaylistController;

namespace
{
/* Events are sent in the order they happen */
constexpr const char* RadioQueue = "radio";
/* A piece counts as finished when its last track was heard to this point */
constexpr double FinishedFraction = 0.97;
constexpr int KeptPieces = 8;
}

/* Runs on the library thread. kind 0: next piece of a station (a: station,
 * b: previous work, c: previous track); 1: another recording of a work
 * (a: work, b: a track of the recording to move away from). */
static void loadPick(vlc_medialibrary_t* ml, int kind, int64_t a, int64_t b,
                     int64_t c, RadioPick& out)
{
    vlc_ml_radio_pick_t* pick = kind == 0 ? vlc_ml_radio_next(ml, a, b, c, VLC_ML_DEVICE_DESKTOP)
                                          : vlc_ml_radio_another_version(ml, a, b);
    if (pick == nullptr)
        return;
    out.piece.work = pick->i_work_id;
    out.piece.station = pick->i_station_id;
    out.piece.title = QString::fromUtf8(pick->psz_work_title);
    for (size_t i = 0; i < pick->i_nb_media; ++i)
    {
        const int64_t id = pick->p_media_ids[i];
        SharedInputItem item(vlc_ml_get_input_item(ml, id), false);
        if (!item)
            continue;
        char* uri = input_item_GetURI(item.get());
        RadioTrack t;
        t.mrl = QString::fromUtf8(uri ? uri : "");
        free(uri);
        t.id = id;
        ml_unique_ptr<vlc_ml_media_t> media(vlc_ml_get_media(ml, id));
        t.durationMs = media ? media->i_duration : 0;
        out.piece.tracks.push_back(t);
        out.medias.push_back(vlc::playlist::Media(item.get(), {}));
    }
    out.ok = !out.medias.isEmpty();
    vlc_ml_radio_pick_release(pick);
}

RadioSession::RadioSession(MediaLib* mediaLib, PlaylistController* playlist,
                           PlayerController* player, QObject* parent)
    : QObject(parent)
    , m_mediaLib(mediaLib)
    , m_playlist(playlist)
    , m_player(player)
{
    connect(m_playlist, &PlaylistController::currentItemChanged,
            this, &RadioSession::onCurrentItemChanged);
    connect(m_player, &PlayerController::positionUpdated, this,
            [this](double, VLCTime time, VLCDuration) { onPosition(time); });
}

bool RadioSession::canChangeVersion() const
{
    const int p = pieceBySeq(m_curSeq);
    return m_active && p >= 0 && m_pieces[p].work != 0;
}

QString RadioSession::pieceTitle() const
{
    const int p = pieceBySeq(m_curSeq);
    return p >= 0 ? m_pieces[p].title : QString();
}

void RadioSession::showMessage(const QString& text)
{
    m_message = text;
    emit messageChanged();
}

void RadioSession::setLiked(bool v)
{
    if (m_liked == v)
        return;
    m_liked = v;
    emit likedChanged();
}

int RadioSession::pieceBySeq(int seq) const
{
    for (int i = 0; i < m_pieces.size(); ++i)
        if (m_pieces[i].seq == seq)
            return i;
    return -1;
}

/* Which piece and track of the session a queue entry is. When the same
 * recording is queued twice, the one being played, then the next, wins. */
RadioSession::Where RadioSession::locate(const QString& mrl) const
{
    Where best;
    int bestRank = 1 << 30;
    for (int p = 0; p < m_pieces.size(); ++p)
    {
        const RadioPiece& piece = m_pieces[p];
        for (int t = 0; t < piece.tracks.size(); ++t)
        {
            if (piece.tracks[t].mrl != mrl)
                continue;
            int rank = piece.seq >= m_curSeq ? piece.seq - m_curSeq : (1 << 20) + (m_curSeq - piece.seq);
            if (rank < bestRank)
            {
                bestRank = rank;
                best = { p, t };
            }
        }
    }
    return best;
}

double RadioSession::fraction(const RadioPiece& piece, int track, qint64 trackMs) const
{
    qint64 done = trackMs;
    for (int i = 0; i < track && i < piece.tracks.size(); ++i)
        done += piece.tracks[i].durationMs;
    if (piece.totalMs <= 0)
        return piece.tracks.isEmpty() ? 0.0 : double(track) / piece.tracks.size();
    return std::clamp(double(done) / double(piece.totalMs), 0.0, 1.0);
}

void RadioSession::record(const RadioPiece& piece, int action, double frac)
{
    if (piece.tracks.isEmpty())
        return;
    struct Ctx {};
    const int64_t media = piece.tracks[0].id;
    const int64_t work = piece.work;
    const int64_t station = piece.station;
    m_mediaLib->runOnMLThread<Ctx>(this,
        [=](vlc_medialibrary_t* ml, Ctx&) {
            vlc_ml_record_play_event(ml, media, work, station,
                                     static_cast<vlc_ml_play_event_action_t>(action), frac,
                                     VLC_ML_DEVICE_DESKTOP);
        },
        [](quint64, Ctx&) {}, RadioQueue);
}

QStringList RadioSession::categoryNames()
{
    return { tr("Symphonies"), tr("Concertos"), tr("Chamber music"), tr("Sonatas"),
             tr("Piano and solo pieces"), tr("Variations"), tr("Orchestral"), tr("Vocal"),
             tr("Sacred and choral"), tr("Opera and ballet"), tr("Other") };
}

QString RadioSession::describeStation(const QString& filterJson)
{
    const QJsonObject f = QJsonDocument::fromJson(filterJson.toUtf8()).object();
    QStringList parts;
    if (f.contains("genre"))
        parts << f.value("genre").toString();
    if (f.contains("composer"))
        parts << f.value("composer").toString();
    if (f.contains("category"))
    {
        const int c = f.value("category").toInt(-1);
        if (c >= 0 && c < categoryNames().size())
            parts << categoryNames().at(c);
    }
    return parts.isEmpty() ? tr("The whole library") : parts.join(QString::fromUtf8(" \u00B7 "));
}

void RadioSession::refreshStations()
{
    struct Ctx { QVariantList list; };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [](vlc_medialibrary_t* ml, Ctx& ctx) {
            vlc_ml_station_list_t* l = vlc_ml_list_stations(ml);
            if (l == nullptr)
                return;
            for (size_t i = 0; i < l->i_nb_items; ++i)
            {
                QVariantMap m;
                m["id"] = qint64(l->p_items[i].i_id);
                m["name"] = QString::fromUtf8(l->p_items[i].psz_name);
                m["builtin"] = bool(l->p_items[i].b_builtin);
                m["pieces"] = qint64(l->p_items[i].i_nb_pieces);
                m["played"] = qint64(l->p_items[i].i_nb_played);
                m["filter"] = QString::fromUtf8(l->p_items[i].psz_filter ? l->p_items[i].psz_filter : "");
                ctx.list.push_back(m);
            }
            vlc_ml_station_list_release(l);
        },
        [this](quint64, Ctx& ctx) {
            m_stations = ctx.list;
            emit stationsChanged();
        });
}

void RadioSession::refreshMood()
{
    struct Ctx { int mood = 0; };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [](vlc_medialibrary_t* ml, Ctx& ctx) { ctx.mood = int(vlc_ml_radio_get_mood(ml, nullptr)); },
        [this](quint64, Ctx& ctx) {
            if (ctx.mood != m_mood)
            {
                m_mood = ctx.mood;
                emit moodChanged();
            }
        });
}

void RadioSession::setMood(int mood)
{
    struct Ctx { int ok = 0; };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [mood](vlc_medialibrary_t* ml, Ctx& ctx) {
            ctx.ok = vlc_ml_radio_set_mood(ml, vlc_ml_radio_mood_t(mood)) == VLC_SUCCESS;
        },
        [this, mood](quint64, Ctx& ctx) {
            if (!ctx.ok)
                return;
            m_mood = mood;
            emit moodChanged();
        }, RadioQueue);
}

void RadioSession::refreshChoices()
{
    struct Ctx { QStringList genres, composers; };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [](vlc_medialibrary_t* ml, Ctx& ctx) {
            vlc_ml_query_params_t params = vlc_ml_query_params_create();
            if (vlc_ml_genre_list_t* g = vlc_ml_list_genres(ml, &params))
            {
                for (size_t i = 0; i < g->i_nb_items; ++i)
                    ctx.genres << QString::fromUtf8(g->p_items[i].psz_name);
                vlc_ml_release(g);
            }
            if (vlc_ml_composer_list_t* c = vlc_ml_list_composers(ml, &params))
            {
                for (size_t i = 0; i < c->i_nb_items; ++i)
                    ctx.composers << QString::fromUtf8(c->p_items[i].psz_name);
                vlc_ml_release(c);
            }
            ctx.genres.sort(Qt::CaseInsensitive);
            ctx.composers.sort(Qt::CaseInsensitive);
        },
        [this](quint64, Ctx& ctx) {
            m_genres = ctx.genres;
            m_composers = ctx.composers;
            emit choicesChanged();
        });
}

void RadioSession::createStation(const QString& name, const QString& genre,
                                 const QString& composer, int category)
{
    QJsonObject filter;
    if (!genre.isEmpty())
        filter["genre"] = genre;
    if (!composer.isEmpty())
        filter["composer"] = composer;
    if (category >= 0)
        filter["category"] = category;
    const QByteArray json = QJsonDocument(filter).toJson(QJsonDocument::Compact);
    const QByteArray n = name.trimmed().toUtf8();
    struct Ctx { int64_t id = 0; };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [n, json](vlc_medialibrary_t* ml, Ctx& ctx) {
            ctx.id = vlc_ml_station_create(ml, n.constData(), json.constData());
        },
        [this](quint64, Ctx& ctx) {
            showMessage(ctx.id != 0 ? tr("Station added.")
                                    : tr("The station needs a name that isn't used yet."));
            refreshStations();
        }, RadioQueue);
}

void RadioSession::deleteStation(qint64 stationId)
{
    struct Ctx { bool ok = false; };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [stationId](vlc_medialibrary_t* ml, Ctx& ctx) {
            ctx.ok = vlc_ml_station_delete(ml, stationId) == VLC_SUCCESS;
        },
        [this, stationId](quint64, Ctx& ctx) {
            if (ctx.ok && m_active && m_station == stationId)
                stop();
            showMessage(ctx.ok ? tr("Station removed.") : tr("This station can't be removed."));
            refreshStations();
        }, RadioQueue);
}

void RadioSession::start(qint64 stationId)
{
    if (m_starting)
        return;
    m_starting = true;
    QString name;
    for (const QVariant& v : std::as_const(m_stations))
        if (v.toMap().value("id").toLongLong() == stationId)
            name = v.toMap().value("name").toString();

    struct Ctx { RadioPick* pick = nullptr; ~Ctx() { delete pick; } };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [stationId](vlc_medialibrary_t* ml, Ctx& ctx) {
            ctx.pick = new RadioPick;
            loadPick(ml, 0, stationId, 0, 0, *ctx.pick);
        },
        [this, stationId, name](quint64, Ctx& ctx) {
            m_starting = false;
            if (!ctx.pick || !ctx.pick->ok)
            {
                showMessage(tr("Nothing in this station can be played."));
                return;
            }
            /* the radio takes over the queue */
            m_playlist->clear();
            m_pieces.clear();
            m_curSeq = 0;
            m_station = stationId;
            m_stationName = name;
            m_active = true;
            m_leaveHandled = false;
            setLiked(false);
            showMessage(QString());
            emit activeChanged();
            takePick(*ctx.pick, true);
        });
}

void RadioSession::stop()
{
    if (!m_active)
        return;
    m_active = false;
    m_pieces.clear();
    m_curSeq = 0;
    showMessage(QString());
    emit activeChanged();
    emit pieceChanged();
}

/* Adds a piece to the end of the queue */
void RadioSession::takePick(RadioPick& pick, bool play)
{
    pick.piece.seq = ++m_seq;
    qint64 total = 0;
    for (const RadioTrack& t : std::as_const(pick.piece.tracks))
        total += t.durationMs;
    pick.piece.totalMs = total;
    m_pieces.push_back(pick.piece);
    while (m_pieces.size() > KeptPieces)
        m_pieces.removeFirst();
    m_playlist->append(pick.medias, play);
}

/* Fetches the piece that follows the playing one and queues it */
void RadioSession::queueNext(bool play)
{
    if (m_fetching || !m_active)
        return;
    const int p = pieceBySeq(m_curSeq);
    int64_t work = 0, media = 0;
    if (p >= 0)
    {
        work = m_pieces[p].work;
        media = m_pieces[p].tracks.isEmpty() ? 0 : m_pieces[p].tracks[0].id;
    }
    const int64_t station = m_station;
    m_fetching = true;
    struct Ctx { RadioPick* pick = nullptr; ~Ctx() { delete pick; } };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [=](vlc_medialibrary_t* ml, Ctx& ctx) {
            ctx.pick = new RadioPick;
            loadPick(ml, 0, station, work, media, *ctx.pick);
        },
        [this, play](quint64, Ctx& ctx) {
            m_fetching = false;
            if (!m_active)
                return;
            if (!ctx.pick || !ctx.pick->ok)
            {
                showMessage(tr("Nothing more to play in this station."));
                return;
            }
            takePick(*ctx.pick, play);
        }, RadioQueue);
}

int RadioSession::playlistIndexOf(const QString& mrl) const
{
    const auto items = m_playlist->items();
    for (int i = 0; i < items.size(); ++i)
    {
        input_item_t* in = items[i].inputItem();
        char* uri = in ? input_item_GetURI(in) : nullptr;
        const bool same = uri && QString::fromUtf8(uri) == mrl;
        free(uri);
        if (same)
            return i;
    }
    return -1;
}

void RadioSession::onPosition(const VLCTime& time)
{
    if (!m_active)
        return;
    const qint64 ms = MS_FROM_VLC_TICK(time.toVLCTick());
    if (ms > m_trackMaxMs)
        m_trackMaxMs = ms;
}

/* The listener left the piece being played (or it ended) */
void RadioSession::leavePiece(bool handled)
{
    const int p = pieceBySeq(m_curSeq);
    if (p < 0 || handled)
        return;
    const RadioPiece& piece = m_pieces[p];
    const double f = fraction(piece, m_curTrack, m_trackMaxMs);
    const bool atEnd = m_curTrack == piece.tracks.size() - 1 && f >= FinishedFraction;
    record(piece, atEnd ? VLC_ML_PLAY_EVENT_FINISHED : VLC_ML_PLAY_EVENT_SKIPPED, atEnd ? 1.0 : f);
}

void RadioSession::onCurrentItemChanged()
{
    if (!m_active || m_starting)
        return;
    const PlaylistItem item = m_playlist->getCurrentItem();
    input_item_t* in = item ? item.inputItem() : nullptr;
    char* uri = in ? input_item_GetURI(in) : nullptr;
    const QString mrl = uri ? QString::fromUtf8(uri) : QString();
    free(uri);

    const Where w = mrl.isEmpty() ? Where{} : locate(mrl);
    if (w.piece < 0)
    {
        /* Nothing is playing any more: the last piece ended with nothing queued after it */
        if (mrl.isEmpty() && m_curSeq != 0)
        {
            leavePiece(m_leaveHandled);
            m_leaveHandled = true;
            queueNext(true);
            return;
        }
        /* The listener started something else: the radio is over */
        if (!mrl.isEmpty())
            stop();
        return;
    }

    const RadioPiece& piece = m_pieces[w.piece];
    if (piece.seq != m_curSeq)
    {
        if (m_curSeq != 0)
            leavePiece(m_leaveHandled);
        m_leaveHandled = false;
        m_curSeq = piece.seq;
        setLiked(false);
        emit pieceChanged();
    }
    m_curTrack = w.track;
    m_trackMaxMs = 0;

    /* the last movement is the time to get what follows ready */
    bool hasNext = false;
    for (const RadioPiece& other : std::as_const(m_pieces))
        hasNext = hasNext || other.seq > piece.seq;
    if (w.track == piece.tracks.size() - 1 && !hasNext)
        queueNext(false);
}

void RadioSession::thumbUp()
{
    const int p = pieceBySeq(m_curSeq);
    if (!m_active || p < 0 || m_liked)
        return;
    const RadioPiece& piece = m_pieces[p];
    record(piece, VLC_ML_PLAY_EVENT_THUMB_UP, fraction(piece, m_curTrack, m_trackMaxMs));
    setLiked(true);
    showMessage(tr("Liked. You will hear more like this."));
}

void RadioSession::thumbDown()
{
    const int p = pieceBySeq(m_curSeq);
    if (!m_active || p < 0)
        return;
    const RadioPiece piece = m_pieces[p];
    record(piece, VLC_ML_PLAY_EVENT_THUMB_DOWN, fraction(piece, m_curTrack, m_trackMaxMs));
    m_leaveHandled = true;
    showMessage(tr("Noted. Moving on."));

    /* go to the first track of the next piece (fetching it if it isn't there yet) */
    for (const RadioPiece& other : std::as_const(m_pieces))
    {
        if (other.seq > piece.seq && !other.tracks.isEmpty())
        {
            const int index = playlistIndexOf(other.tracks[0].mrl);
            if (index >= 0)
            {
                m_playlist->goTo(index, true);
                return;
            }
        }
    }
    m_playlist->stop();
    queueNext(true);
}

void RadioSession::anotherVersion()
{
    const int p = pieceBySeq(m_curSeq);
    if (!m_active || p < 0 || m_fetching)
        return;
    const RadioPiece old = m_pieces[p];
    if (old.work == 0 || old.tracks.isEmpty())
    {
        showMessage(tr("This one has no other recording."));
        return;
    }
    const int64_t work = old.work;
    const int64_t media = old.tracks[std::min(m_curTrack, int(old.tracks.size()) - 1)].id;
    const double heard = fraction(old, m_curTrack, m_trackMaxMs);
    m_fetching = true;
    struct Ctx { RadioPick* pick = nullptr; ~Ctx() { delete pick; } };
    m_mediaLib->runOnMLThread<Ctx>(this,
        [=](vlc_medialibrary_t* ml, Ctx& ctx) {
            ctx.pick = new RadioPick;
            loadPick(ml, 1, work, media, 0, *ctx.pick);
        },
        [this, old, heard](quint64, Ctx& ctx) {
            m_fetching = false;
            if (!m_active)
                return;
            if (!ctx.pick || !ctx.pick->ok)
            {
                showMessage(tr("No other recording of this one."));
                return;
            }
            record(old, VLC_ML_PLAY_EVENT_ANOTHER_VERSION, heard);
            m_leaveHandled = true;

            /* the new recording goes right after the old one, which is removed once it is playing */
            const int oldLast = playlistIndexOf(old.tracks.last().mrl);
            ctx.pick->piece.station = old.station;
            ctx.pick->piece.seq = ++m_seq;
            qint64 total = 0;
            for (const RadioTrack& t : std::as_const(ctx.pick->piece.tracks))
                total += t.durationMs;
            ctx.pick->piece.totalMs = total;
            m_pieces.push_back(ctx.pick->piece);
            const RadioPiece fresh = ctx.pick->piece;

            const auto items = m_playlist->items();
            QVector<PlaylistItem> doomed;
            for (int i = 0; i < items.size(); ++i)
            {
                input_item_t* in = items[i].inputItem();
                char* uri = in ? input_item_GetURI(in) : nullptr;
                const QString mrl = uri ? QString::fromUtf8(uri) : QString();
                free(uri);
                for (const RadioTrack& t : old.tracks)
                    if (t.mrl == mrl)
                        doomed.push_back(items[i]);
            }
            const size_t at = oldLast >= 0 ? size_t(oldLast) + 1 : size_t(items.size());
            m_playlist->insert(at, ctx.pick->medias, false);
            const int index = playlistIndexOf(fresh.tracks[0].mrl);
            if (index >= 0)
                m_playlist->goTo(index, true);
            if (!doomed.isEmpty())
                m_playlist->remove(doomed, -1);
            showMessage(tr("Another recording"));
        }, RadioQueue);
}

/* ------------------------------------------------------------ why this piece */

namespace
{
struct WhyFactor
{
    int kind = 0, value = 0;
    double multiplier = 1;
    unsigned composerPlays = 0, composerEnjoyed = 0, genrePlays = 0, genreEnjoyed = 0;
};
struct WhyEvent
{
    qint64 time = 0;
    int action = 0;
    double fraction = 0;
};
struct Why
{
    bool ok = false;
    QString title, composer, genre;
    double stars = 0, scoreWeight = 0, averageWeight = 1, contextFactor = 1, momentum = 1;
    unsigned momentumEvents = 0;
    int ratedStars = 0;
    bool neverPlayed = true;
    unsigned recordings = 1, finished = 0, skipped = 0, thumbsUp = 0, thumbsDown = 0;
    qint64 lastPlayed = 0;
    QVector<WhyFactor> factors;
    QVector<WhyEvent> recent;
};

/* "x1.3", "x0.8": how a multiplier is shown */
QString times(double v)
{
    return QString::fromUtf8("\u00D7") + QString::number(v, 'f', 2);
}

QString circumstanceName(const WhyFactor& f)
{
    switch (f.kind)
    {
    case 0:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "at night"), QT_TRANSLATE_NOOP("RadioSession", "in the morning"), QT_TRANSLATE_NOOP("RadioSession", "in the afternoon"), QT_TRANSLATE_NOOP("RadioSession", "in the evening") };
        return f.value >= 1 && f.value <= 4 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 1:
        return f.value == 2 ? RadioSession::tr("at the weekend") : RadioSession::tr("on a weekday");
    case 2:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "in winter"), QT_TRANSLATE_NOOP("RadioSession", "in spring"), QT_TRANSLATE_NOOP("RadioSession", "in summer"), QT_TRANSLATE_NOOP("RadioSession", "in autumn") };
        return f.value >= 1 && f.value <= 4 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 3:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "when it is clear"), QT_TRANSLATE_NOOP("RadioSession", "when it is cloudy"), QT_TRANSLATE_NOOP("RadioSession", "when it is foggy"), QT_TRANSLATE_NOOP("RadioSession", "when it rains"), QT_TRANSLATE_NOOP("RadioSession", "when it snows"), QT_TRANSLATE_NOOP("RadioSession", "in a storm") };
        return f.value >= 1 && f.value <= 6 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 4:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "when it is freezing"), QT_TRANSLATE_NOOP("RadioSession", "when it is cold"), QT_TRANSLATE_NOOP("RadioSession", "when it is mild"), QT_TRANSLATE_NOOP("RadioSession", "when it is warm"), QT_TRANSLATE_NOOP("RadioSession", "when it is hot") };
        return f.value >= 1 && f.value <= 5 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 6:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "when you are in a calm mood"), QT_TRANSLATE_NOOP("RadioSession", "when you are in a cheerful mood"), QT_TRANSLATE_NOOP("RadioSession", "when you are in a wistful mood"), QT_TRANSLATE_NOOP("RadioSession", "when you are in a dramatic mood"), QT_TRANSLATE_NOOP("RadioSession", "when you are in an energetic mood"), QT_TRANSLATE_NOOP("RadioSession", "when you want to focus") };
        return f.value >= 1 && f.value <= 6 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 7:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "at night"), QT_TRANSLATE_NOOP("RadioSession", "at dawn"), QT_TRANSLATE_NOOP("RadioSession", "in daylight"), QT_TRANSLATE_NOOP("RadioSession", "at dusk") };
        return f.value >= 1 && f.value <= 4 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 8:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "in Advent"), QT_TRANSLATE_NOOP("RadioSession", "at Christmas"), QT_TRANSLATE_NOOP("RadioSession", "in Lent"), QT_TRANSLATE_NOOP("RadioSession", "in Holy Week"), QT_TRANSLATE_NOOP("RadioSession", "in Eastertide") };
        return f.value >= 1 && f.value <= 5 ? RadioSession::tr(v[f.value]) : QString();
    }
    case 9:
    {
        const char* v[] = { "", QT_TRANSLATE_NOOP("RadioSession", "on New Year's Day"), QT_TRANSLATE_NOOP("RadioSession", "on Martin Luther King Jr. Day"), QT_TRANSLATE_NOOP("RadioSession", "on Presidents' Day"), QT_TRANSLATE_NOOP("RadioSession", "on Memorial Day"), QT_TRANSLATE_NOOP("RadioSession", "on Juneteenth"), QT_TRANSLATE_NOOP("RadioSession", "on Independence Day"), QT_TRANSLATE_NOOP("RadioSession", "on Labor Day"), QT_TRANSLATE_NOOP("RadioSession", "on Columbus Day"), QT_TRANSLATE_NOOP("RadioSession", "on Veterans, Remembrance or Armistice Day"), QT_TRANSLATE_NOOP("RadioSession", "on Thanksgiving"), QT_TRANSLATE_NOOP("RadioSession", "on Christmas Day"), QT_TRANSLATE_NOOP("RadioSession", "on Canada Day"), QT_TRANSLATE_NOOP("RadioSession", "on Canadian Thanksgiving"), QT_TRANSLATE_NOOP("RadioSession", "on Victoria Day"), QT_TRANSLATE_NOOP("RadioSession", "on Good Friday"), QT_TRANSLATE_NOOP("RadioSession", "on Easter Monday"), QT_TRANSLATE_NOOP("RadioSession", "on Boxing Day"), QT_TRANSLATE_NOOP("RadioSession", "on the early May bank holiday"), QT_TRANSLATE_NOOP("RadioSession", "on the spring bank holiday"), QT_TRANSLATE_NOOP("RadioSession", "on the summer bank holiday"), QT_TRANSLATE_NOOP("RadioSession", "on May Day"), QT_TRANSLATE_NOOP("RadioSession", "on Ascension Day"), QT_TRANSLATE_NOOP("RadioSession", "on Whit Monday"), QT_TRANSLATE_NOOP("RadioSession", "on German Unity Day"), QT_TRANSLATE_NOOP("RadioSession", "on Bastille Day"), QT_TRANSLATE_NOOP("RadioSession", "on the Assumption"), QT_TRANSLATE_NOOP("RadioSession", "on All Saints' Day"), QT_TRANSLATE_NOOP("RadioSession", "on Australia Day"), QT_TRANSLATE_NOOP("RadioSession", "on Anzac Day"), QT_TRANSLATE_NOOP("RadioSession", "on the King's Birthday") };
        return f.value >= 1 && f.value <= 30 ? RadioSession::tr(v[f.value]) : QString();
    }
    default:
        return f.value == 2 ? RadioSession::tr("on the phone or in the browser")
                            : RadioSession::tr("on this computer");
    }
}

QString actionName(int action)
{
    switch (action)
    {
    case VLC_ML_PLAY_EVENT_FINISHED: return RadioSession::tr("played to the end");
    case VLC_ML_PLAY_EVENT_SKIPPED: return RadioSession::tr("skipped");
    case VLC_ML_PLAY_EVENT_THUMB_UP: return RadioSession::tr("liked");
    case VLC_ML_PLAY_EVENT_THUMB_DOWN: return RadioSession::tr("not for me");
    case VLC_ML_PLAY_EVENT_ANOTHER_VERSION: return RadioSession::tr("another recording asked for");
    case VLC_ML_PLAY_EVENT_RATED: return RadioSession::tr("rated by hand");
    }
    return QString();
}

QString whyHtml(const Why& w)
{
    auto esc = [](const QString& t) { return t.toHtmlEscaped(); };
    QString h = "<p><b>" + esc(w.title) + "</b>";
    QStringList who;
    if (!w.composer.isEmpty())
        who << esc(w.composer);
    if (!w.genre.isEmpty())
        who << esc(w.genre);
    if (!who.isEmpty())
        h += "<br>" + who.join(QString::fromUtf8(" \u00B7 "));
    h += "</p>";

    h += "<p><b>" + RadioSession::tr("The score") + "</b><br>";
    h += RadioSession::tr("This recording stands at %1 of 5 stars.").arg(w.stars, 0, 'f', 1) + " ";
    if (w.ratedStars > 0)
        h += RadioSession::tr("You rated it %1 out of 5 stars by hand; what you do with it moves the score from there.").arg(w.ratedStars);
    else if (w.neverPlayed)
        h += RadioSession::tr("It has not been played yet, so it gets a boost to be tried.");
    else
        h += RadioSession::tr("It moves up when you finish or like it and down when you skip it or say it is not for you.");
    if (w.recordings > 1)
        h += " " + RadioSession::tr("The work has %1 recordings; the radio counts the average of their scores.").arg(w.recordings);
    h += "<br>" + RadioSession::tr("On the score alone, the piece is worth %1 as much as an average piece of the library.")
            .arg(times(w.scoreWeight / std::max(w.averageWeight, 1e-9))) + "</p>";

    h += "<p><b>" + RadioSession::tr("The circumstances now") + "</b><br>";
    if (w.factors.isEmpty())
        h += RadioSession::tr("They make no difference yet: there is not enough history about this composer or genre, or the circumstances are switched off in Preferences &gt; Radio.");
    else
    {
        for (const WhyFactor& f : w.factors)
        {
            QString name = circumstanceName(f);
            name = name.left(1).toUpper() + name.mid(1);
            h += esc(name) + ": <b>" + times(f.multiplier) + "</b>";
            QStringList evidence;
            if (f.composerPlays > 0)
                evidence << RadioSession::tr("%1 of %2 plays of this composer's pieces were enjoyed")
                            .arg(f.composerEnjoyed).arg(f.composerPlays);
            if (f.genrePlays > 0)
                evidence << RadioSession::tr("%1 of %2 plays in this genre were enjoyed")
                            .arg(f.genreEnjoyed).arg(f.genrePlays);
            if (!evidence.isEmpty())
                h += " (" + esc(evidence.join("; ")) + ")";
            h += "<br>";
        }
        h += RadioSession::tr("Together (never more than double or half): <b>%1</b>").arg(times(w.contextFactor));
    }
    h += "</p>";

    if (w.momentumEvents > 0 && std::abs(w.momentum - 1.0) >= 0.005)
        h += "<p><b>" + RadioSession::tr("This sitting") + "</b><br>" +
             RadioSession::tr("What the last %1 pieces did: <b>%2</b>").arg(w.momentumEvents).arg(times(w.momentum)) + "</p>";

    const double overall = w.scoreWeight * w.contextFactor * w.momentum / std::max(w.averageWeight, 1e-9);
    h += "<p><b>" + RadioSession::tr("So") + "</b><br>" +
         RadioSession::tr("Right now this piece is about <b>%1</b> as likely to be chosen as an average piece.").arg(times(overall)) + "</p>";

    h += "<p><b>" + RadioSession::tr("History") + "</b><br>" +
         RadioSession::tr("Played to the end %1, skipped %2, liked %3, not for me %4.")
            .arg(w.finished).arg(w.skipped).arg(w.thumbsUp).arg(w.thumbsDown);
    if (w.lastPlayed > 0)
        h += " " + RadioSession::tr("Last played %1.").arg(QLocale().toString(
                QDateTime::fromSecsSinceEpoch(w.lastPlayed).toLocalTime(), QLocale::ShortFormat));
    if (!w.recent.isEmpty())
    {
        h += "<br><br>";
        for (const WhyEvent& e : w.recent)
        {
            h += QLocale().toString(QDateTime::fromSecsSinceEpoch(e.time).toLocalTime(), QLocale::ShortFormat)
                 + ": " + actionName(e.action);
            if (e.action == VLC_ML_PLAY_EVENT_SKIPPED || e.action == VLC_ML_PLAY_EVENT_THUMB_DOWN
                || e.action == VLC_ML_PLAY_EVENT_THUMB_UP)
                h += " (" + RadioSession::tr("%1% heard").arg(int(e.fraction * 100 + 0.5)) + ")";
            else if (e.action == VLC_ML_PLAY_EVENT_RATED)
                h += " (" + RadioSession::tr("%1 out of 5 stars").arg(int(e.fraction * 5 + 0.5)) + ")";
            h += "<br>";
        }
    }
    h += "</p>";
    return h;
}
}

void RadioSession::manageStations()
{
    static QPointer<QDialog> open;
    if (open)
    {
        open->raise();
        open->activateWindow();
        return;
    }
    auto* dialog = new QDialog();
    open = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Manage stations"));
    dialog->resize(520, 520);
    auto* layout = new QVBoxLayout(dialog);

    auto* ownTitle = new QLabel(tr("<b>Your own stations</b>"));
    layout->addWidget(ownTitle);
    auto* ownBox = new QVBoxLayout;
    layout->addLayout(ownBox);

    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    layout->addWidget(line);

    layout->addWidget(new QLabel(tr("<b>Add a station</b>")));
    auto* name = new QLineEdit;
    name->setPlaceholderText(tr("Name"));
    layout->addWidget(name);
    auto* genre = new QComboBox;
    auto* composer = new QComboBox;
    auto* category = new QComboBox;
    const QStringList kinds = categoryNames();
    category->addItem(tr("Any kind of work"));
    category->addItems(kinds);
    const std::pair<QString, QComboBox*> rows[] = {
        { tr("Genre:"), genre }, { tr("Composer:"), composer }, { tr("Kind of work:"), category } };
    for (const auto& row : rows)
    {
        auto* h = new QHBoxLayout;
        auto* l = new QLabel(row.first);
        l->setMinimumWidth(100);
        h->addWidget(l);
        h->addWidget(row.second, 1);
        layout->addLayout(h);
    }
    auto* add = new QPushButton(tr("Add the station"));
    add->setEnabled(false);
    layout->addWidget(add, 0, Qt::AlignRight);
    connect(name, &QLineEdit::textChanged, dialog,
            [add](const QString& t) { add->setEnabled(!t.trimmed().isEmpty()); });

    auto* status = new QLabel(message());
    status->setWordWrap(true);
    layout->addWidget(status);
    layout->addStretch(1);
    auto* close = new QPushButton(tr("Close"));
    layout->addWidget(close, 0, Qt::AlignRight);
    connect(close, &QPushButton::clicked, dialog, &QDialog::close);

    auto fillChoices = [this, genre, composer]() {
        const QString g = genre->currentText(), c = composer->currentText();
        genre->clear();
        genre->addItem(tr("Any genre"));
        genre->addItems(m_genres);
        composer->clear();
        composer->addItem(tr("Any composer"));
        composer->addItems(m_composers);
        if (int i = genre->findText(g); i > 0)
            genre->setCurrentIndex(i);
        if (int i = composer->findText(c); i > 0)
            composer->setCurrentIndex(i);
    };
    auto fillStations = [this, ownBox, dialog]() {
        while (QLayoutItem* it = ownBox->takeAt(0))
        {
            delete it->widget();
            delete it;
        }
        bool any = false;
        for (const QVariant& v : std::as_const(m_stations))
        {
            const QVariantMap m = v.toMap();
            if (m.value("builtin").toBool())
                continue;
            any = true;
            const qint64 id = m.value("id").toLongLong();
            auto* row = new QWidget;
            auto* h = new QHBoxLayout(row);
            h->setContentsMargins(0, 0, 0, 0);
            auto* l = new QLabel(QString("<b>%1</b><br>%2").arg(m.value("name").toString().toHtmlEscaped(),
                                 describeStation(m.value("filter").toString()).toHtmlEscaped()));
            h->addWidget(l, 1);
            auto* remove = new QPushButton(tr("Remove"));
            h->addWidget(remove);
            connect(remove, &QPushButton::clicked, dialog, [this, id]() { deleteStation(id); });
            ownBox->addWidget(row);
        }
        if (!any)
            ownBox->addWidget(new QLabel(tr("You haven't added any stations yet.")));
    };
    connect(this, &RadioSession::choicesChanged, dialog, fillChoices);
    connect(this, &RadioSession::stationsChanged, dialog, fillStations);
    connect(this, &RadioSession::messageChanged, dialog, [this, status]() { status->setText(message()); });
    connect(add, &QPushButton::clicked, dialog, [this, name, genre, composer, category]() {
        createStation(name->text(),
                      genre->currentIndex() > 0 ? genre->currentText() : QString(),
                      composer->currentIndex() > 0 ? composer->currentText() : QString(),
                      category->currentIndex() - 1);
        name->clear();
    });
    fillChoices();
    fillStations();
    refreshChoices();
    refreshStations();
    dialog->show();
}

void RadioSession::whyThisPiece()
{
    const int p = pieceBySeq(m_curSeq);
    if (!m_active || p < 0 || m_pieces[p].tracks.isEmpty())
        return;
    const RadioPiece& piece = m_pieces[p];
    const int64_t work = piece.work;
    const int64_t media = piece.tracks[std::min(m_curTrack, int(piece.tracks.size()) - 1)].id;

    auto* dialog = new QDialog();
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Why this piece?"));
    dialog->resize(560, 560);
    auto* layout = new QVBoxLayout(dialog);
    auto* text = new QLabel(tr("Looking it up..."));
    text->setWordWrap(true);
    text->setTextFormat(Qt::RichText);
    text->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(text);
    layout->addWidget(scroll, 1);

    auto* rateRow = new QHBoxLayout;
    rateRow->addWidget(new QLabel(tr("Your rating of this recording:")));
    auto* rating = new QComboBox;
    rating->addItem(tr("None (let the radio decide)"));
    /* plain text per item: a plural form (%n) came out blank in the list */
    rating->addItem(tr("1 star"));
    rating->addItem(tr("2 stars"));
    rating->addItem(tr("3 stars"));
    rating->addItem(tr("4 stars"));
    rating->addItem(tr("5 stars"));
    rateRow->addWidget(rating, 1);
    auto* save = new QPushButton(tr("Save the rating"));
    rateRow->addWidget(save);
    layout->addLayout(rateRow);
    auto* close = new QPushButton(tr("Close"));
    layout->addWidget(close, 0, Qt::AlignRight);
    connect(close, &QPushButton::clicked, dialog, &QDialog::close);

    QPointer<QDialog> guard(dialog);
    struct Ctx { Why why; };
    auto load = [this, guard, text, rating, work, media]() {
        m_mediaLib->runOnMLThread<Ctx>(this,
            [=](vlc_medialibrary_t* ml, Ctx& ctx) {
                vlc_ml_radio_explanation_t* e = vlc_ml_radio_explain(ml, work, media, VLC_ML_DEVICE_DESKTOP);
                if (e == nullptr)
                    return;
                Why& w = ctx.why;
                w.ok = true;
                w.title = QString::fromUtf8(e->psz_title);
                w.composer = QString::fromUtf8(e->psz_composer);
                w.genre = QString::fromUtf8(e->psz_genre);
                w.stars = e->f_stars;
                w.ratedStars = e->i_rated_stars;
                w.neverPlayed = e->b_never_played;
                w.recordings = e->i_nb_recordings;
                w.scoreWeight = e->f_score_weight;
                w.averageWeight = e->f_average_weight;
                w.contextFactor = e->f_context_factor;
                w.momentum = e->f_momentum_factor;
                w.momentumEvents = e->i_momentum_events;
                w.finished = e->i_finished;
                w.skipped = e->i_skipped;
                w.thumbsUp = e->i_thumbs_up;
                w.thumbsDown = e->i_thumbs_down;
                w.lastPlayed = e->i_last_played;
                for (size_t i = 0; i < e->i_nb_factors; ++i)
                {
                    const vlc_ml_radio_factor_t& f = e->p_factors[i];
                    w.factors.push_back({ f.i_kind, f.i_value, f.f_multiplier, f.i_composer_plays,
                                          f.i_composer_enjoyed, f.i_genre_plays, f.i_genre_enjoyed });
                }
                if (e->p_recent != nullptr)
                    for (size_t i = 0; i < e->p_recent->i_nb_items; ++i)
                        w.recent.push_back({ e->p_recent->p_items[i].i_timestamp,
                                             e->p_recent->p_items[i].i_action,
                                             e->p_recent->p_items[i].f_fraction });
                vlc_ml_radio_explanation_release(e);
            },
            [guard, text, rating](quint64, Ctx& ctx) {
                if (!guard)
                    return;
                if (!ctx.why.ok)
                {
                    text->setText(RadioSession::tr("The library knows nothing about this piece yet."));
                    return;
                }
                text->setText(whyHtml(ctx.why));
                rating->setCurrentIndex(ctx.why.ratedStars);
            });
    };
    connect(save, &QPushButton::clicked, dialog, [this, rating, media, load]() {
        const int stars = rating->currentIndex();
        struct SetCtx {};
        m_mediaLib->runOnMLThread<SetCtx>(this,
            [=](vlc_medialibrary_t* ml, SetCtx&) { vlc_ml_media_set_rating(ml, media, stars); },
            [load](quint64, SetCtx&) { load(); }, RadioQueue);
    });
    load();
    dialog->show();
}
