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
    };
}

vlc_ml_sorting_criteria_t MLWorkModel::nameToCriteria(QByteArray name) const
{
    return QHash<QByteArray, vlc_ml_sorting_criteria_t> {
        {QByteArrayLiteral("title"), VLC_ML_SORTING_ALPHA},
    }.value(name, VLC_ML_SORTING_DEFAULT);
}

std::unique_ptr<MLListCacheLoader>
MLWorkModel::createMLLoader() const
{
    return std::make_unique<MLListCacheLoader>(m_mediaLib, std::make_shared<MLWorkModel::Loader>(*this));
}

size_t MLWorkModel::Loader::count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    if ( m_parent.id <= 0 )
        return 0;
    return vlc_ml_count_composer_works( ml, queryParams, m_parent.id );
}

std::vector<std::unique_ptr<MLItem>>
MLWorkModel::Loader::load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    if ( m_parent.id <= 0 )
        return {};
    ml_unique_ptr<vlc_ml_work_list_t> list(
        vlc_ml_list_composer_works( ml, queryParams, m_parent.id ) );
    if ( list == nullptr )
        return {};
    std::vector<std::unique_ptr<MLItem>> res;
    for( const vlc_ml_work_t& work: ml_range_iterate<vlc_ml_work_t>( list ) )
        res.emplace_back( std::make_unique<MLWork>( &work ) );
    return res;
}

std::unique_ptr<MLItem>
MLWorkModel::Loader::loadItemById(vlc_medialibrary_t*, MLItemId) const
{
    /* There is no "get one work" request yet; only used to refresh an
     * item after a change event, which works don't send yet either. */
    return nullptr;
}
