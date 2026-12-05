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
#include "mlconductormodel.hpp"

#include "mlhelper.hpp"

MLConductorModel::MLConductorModel(QObject *parent)
    : MLBaseModel(parent)
{
}

QVariant MLConductorModel::itemRoleData(const MLItem *item, const int role) const
{
    auto conductor = static_cast<const MLConductor *>(item);
    if (!conductor)
        return QVariant();

    switch (role)
    {
    case CONDUCTOR_ID:
        return QVariant::fromValue( conductor->getId() );
    case CONDUCTOR_NAME:
        return QVariant::fromValue( conductor->getName() );
    case CONDUCTOR_NB_TRACKS:
        return QVariant::fromValue( conductor->getNbTracks() );
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> MLConductorModel::roleNames() const
{
    return {
        { CONDUCTOR_ID, QByteArrayLiteral("id") },
        { CONDUCTOR_NAME, QByteArrayLiteral("name") },
        { CONDUCTOR_NB_TRACKS, QByteArrayLiteral("nb_tracks") },
    };
}

vlc_ml_sorting_criteria_t MLConductorModel::nameToCriteria(QByteArray name) const
{
    return QHash<QByteArray, vlc_ml_sorting_criteria_t> {
        {QByteArrayLiteral("name"), VLC_ML_SORTING_ALPHA},
    }.value(name, VLC_ML_SORTING_DEFAULT);
}

std::unique_ptr<MLListCacheLoader>
MLConductorModel::createMLLoader() const
{
    return std::make_unique<MLListCacheLoader>(m_mediaLib, std::make_shared<MLConductorModel::Loader>(*this));
}

size_t MLConductorModel::Loader::count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    return vlc_ml_count_conductors( ml, queryParams );
}

std::vector<std::unique_ptr<MLItem>>
MLConductorModel::Loader::load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    ml_unique_ptr<vlc_ml_conductor_list_t> list( vlc_ml_list_conductors( ml, queryParams ) );
    if ( list == nullptr )
        return {};
    std::vector<std::unique_ptr<MLItem>> res;
    for( const vlc_ml_conductor_t& conductor: ml_range_iterate<vlc_ml_conductor_t>( list ) )
        res.emplace_back( std::make_unique<MLConductor>( &conductor ) );
    return res;
}

std::unique_ptr<MLItem>
MLConductorModel::Loader::loadItemById(vlc_medialibrary_t*, MLItemId) const
{
    /* No "get one conductor" request yet; only used to refresh an item after a
     * change event, which these don't send yet either. */
    return nullptr;
}
