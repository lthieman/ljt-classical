/*****************************************************************************
 * Copyright (C) 2026 VLC authors and VideoLAN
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
#include "mlworkmodel.hpp"

#include "mlhelper.hpp"
#include "qt.hpp"
#include "dialogs/dialogs_provider.hpp"

MLWorkModel::MLWorkModel(QObject *parent)
    : MLBaseModel(parent)
{
}

QVariant MLWorkModel::itemRoleData(const MLItem *item, const int role) const
{
    auto work = static_cast<const MLWork *>(item);
    if (!work)
        return QVariant();

    switch (role)
    {
    case WORK_ID:
        return QVariant::fromValue( work->getId() );
    case WORK_TITLE:
        return QVariant::fromValue( work->getTitle() );
    case WORK_NB_TRACKS:
        return QVariant::fromValue( work->getNbTracks() );
    case WORK_CATALOGUE:
        return QVariant::fromValue( work->getCatalogue() );
    case WORK_CATEGORY:
        return QVariant::fromValue( work->getCategory() );
    case WORK_CATEGORY_NAME:
        return QVariant::fromValue( work->getCategoryName() );
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> MLWorkModel::roleNames() const
{
    return {
        { WORK_ID, QByteArrayLiteral("id") },
        { WORK_TITLE, QByteArrayLiteral("title") },
        { WORK_NB_TRACKS, QByteArrayLiteral("nb_tracks") },
        { WORK_CATALOGUE, QByteArrayLiteral("catalogue") },
        { WORK_CATEGORY, QByteArrayLiteral("category") },
        { WORK_CATEGORY_NAME, QByteArrayLiteral("category_name") },
    };
}

void MLWorkModel::forCategoryWorks(const QString& categoryName, std::function<void(const QVariantList&)> callback)
{
    if (!m_mediaLib || m_parent.id <= 0)
        return;

    struct Ctx { QVariantList ids; };
    m_mediaLib->runOnMLThread<Ctx>(this,
    //ML thread
    [parentId = m_parent.id, categoryName](vlc_medialibrary_t* ml, Ctx& ctx) {
        vlc_ml_query_params_t params = vlc_ml_query_params_create();
        params.i_sort = VLC_ML_SORTING_CATEGORY;
        ml_unique_ptr<vlc_ml_work_list_t> list(
            vlc_ml_list_composer_works(ml, &params, parentId));
        if (list == nullptr)
            return;
        for (const vlc_ml_work_t& work: ml_range_iterate<vlc_ml_work_t>(list))
            if (MLWork::categoryName(work.i_category) == categoryName)
                ctx.ids.push_back(QVariant::fromValue(MLItemId(work.i_id, VLC_ML_PARENT_WORK)));
    },
    //UI thread
    [callback = std::move(callback)](quint64, Ctx& ctx) {
        if (!ctx.ids.isEmpty())
            callback(ctx.ids);
    });
}

void MLWorkModel::playCategory(const QString& categoryName, bool enqueueOnly)
{
    forCategoryWorks(categoryName, [this, enqueueOnly](const QVariantList& ids) {
        if (!m_mediaLib)
            return;
        if (enqueueOnly)
            m_mediaLib->addToPlaylist(ids);
        else
            m_mediaLib->addAndPlay(ids);
    });
}

void MLWorkModel::addCategoryToAPlaylist(const QString& categoryName)
{
    forCategoryWorks(categoryName, [](const QVariantList& ids) {
        DialogsProvider::getInstance()->playlistsDialog(ids);
    });
}

void MLWorkModel::onVlcMlEvent(const MLEvent &event)
{
    switch (event.i_type)
    {
        /* There are no events for works: when tracks come or go, reload the
         * list once the library is idle (see MLBaseModel::onVlcMlEvent) */
        case VLC_ML_EVENT_MEDIA_ADDED:
        case VLC_ML_EVENT_MEDIA_DELETED:
            m_need_reset = true;
            break;
        default:
            break;
    }

    MLBaseModel::onVlcMlEvent(event);
}

vlc_ml_sorting_criteria_t MLWorkModel::nameToCriteria(QByteArray name) const
{
    return QHash<QByteArray, vlc_ml_sorting_criteria_t> {
        {QByteArrayLiteral("title"), VLC_ML_SORTING_ALPHA},
        {QByteArrayLiteral("catalogue"), VLC_ML_SORTING_CATALOGUE},
        {QByteArrayLiteral("category"), VLC_ML_SORTING_CATEGORY},
        {QByteArrayLiteral("category_name"), VLC_ML_SORTING_CATEGORY},
    }.value(name, VLC_ML_SORTING_DEFAULT);
}

std::unique_ptr<MLListCacheLoader>
MLWorkModel::createMLLoader() const
{
    return std::make_unique<MLListCacheLoader>(m_mediaLib, std::make_shared<MLWorkModel::Loader>(*this));
}

/* The list is the composer's works, followed by one "Other tracks" row when
 * the composer has tracks that belong to no work, so no track is unreachable. */
size_t MLWorkModel::Loader::count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    if ( m_parent.id <= 0 )
        return 0;
    const size_t works = vlc_ml_count_composer_works( ml, queryParams, m_parent.id );
    const bool hasOther = vlc_ml_count_composer_no_work_tracks( ml, nullptr, m_parent.id ) > 0;
    return works + (hasOther ? 1 : 0);
}

std::vector<std::unique_ptr<MLItem>>
MLWorkModel::Loader::load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    if ( m_parent.id <= 0 )
        return {};

    std::vector<std::unique_ptr<MLItem>> res;
    const size_t works = vlc_ml_count_composer_works( ml, queryParams, m_parent.id );
    const size_t offset = queryParams->i_offset;
    const size_t limit = queryParams->i_nbResults; /* 0: no limit */

    if ( offset < works )
    {
        ml_unique_ptr<vlc_ml_work_list_t> list(
            vlc_ml_list_composer_works( ml, queryParams, m_parent.id ) );
        if ( list != nullptr )
            for( const vlc_ml_work_t& work: ml_range_iterate<vlc_ml_work_t>( list ) )
                res.emplace_back( std::make_unique<MLWork>( &work ) );
    }

    /* The extra row sits right after the last work, whatever the sort order */
    const bool windowReachesEnd = limit == 0 || offset + limit > works;
    if ( windowReachesEnd )
    {
        const size_t other = vlc_ml_count_composer_no_work_tracks( ml, nullptr, m_parent.id );
        if ( other > 0 )
            res.emplace_back( std::make_unique<MLWork>(
                MLItemId( m_parent.id, VLC_ML_PARENT_COMPOSER_NO_WORK ),
                qtr( "Other tracks" ), (unsigned int)other ) );
    }
    return res;
}

std::unique_ptr<MLItem>
MLWorkModel::Loader::loadItemById(vlc_medialibrary_t*, MLItemId) const
{
    /* There is no "get one work" request yet; only used to refresh an
     * item after a change event, which works don't send yet either. */
    return nullptr;
}
