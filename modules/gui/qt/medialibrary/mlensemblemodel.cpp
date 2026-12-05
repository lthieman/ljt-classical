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
#include "mlensemblemodel.hpp"

#include "mlhelper.hpp"
#include "mlcustomcover.hpp"

// NOTE: We multiply by 3 to cover most dpi settings.
static const int ML_COVER_WIDTH  = 260 * 3;
static const int ML_COVER_HEIGHT = 130 * 3;

static const int ML_COVER_COUNTX = 4;
static const int ML_COVER_COUNTY = 2;

static const int ML_COVER_BLUR = 4;

MLEnsembleModel::MLEnsembleModel(QObject *parent)
    : MLBaseModel(parent)
{
}

QVariant MLEnsembleModel::itemRoleData(const MLItem *item, const int role) const
{
    auto ensemble = static_cast<const MLEnsemble *>(item);
    if (!ensemble)
        return QVariant();

    switch (role)
    {
    case ENSEMBLE_ID:
        return QVariant::fromValue( ensemble->getId() );
    case ENSEMBLE_NAME:
        return QVariant::fromValue( ensemble->getName() );
    case ENSEMBLE_NB_TRACKS:
        return QVariant::fromValue( ensemble->getNbTracks() );
    case ENSEMBLE_COVER:
        return getCover(ensemble, ML_COVER_BLUR);
    case ENSEMBLE_COVER_NONBLUR:
        return getCover(ensemble, 0);
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> MLEnsembleModel::roleNames() const
{
    return {
        { ENSEMBLE_ID, QByteArrayLiteral("id") },
        { ENSEMBLE_NAME, QByteArrayLiteral("name") },
        { ENSEMBLE_NB_TRACKS, QByteArrayLiteral("nb_tracks") },
        { ENSEMBLE_COVER, QByteArrayLiteral("cover") },
        { ENSEMBLE_COVER_NONBLUR, QByteArrayLiteral("coverNonBlur") },
    };
}

QString MLEnsembleModel::getCoverDefault() const
{
    return m_coverDefault;
}

void MLEnsembleModel::setCoverDefault(const QString& defaultCover)
{
    if (m_coverDefault == defaultCover)
        return;
    m_coverDefault = defaultCover;
    emit coverDefaultChanged();
}

QString MLEnsembleModel::getCover(const MLEnsemble* ensemble, int blur) const
{
    /* A mosaic of the covers of this ensemble's tracks */
    return MLCustomCover::url(ensemble->getId()
                            , QSize(ML_COVER_WIDTH, ML_COVER_HEIGHT)
                            , m_coverDefault
                            , ML_COVER_COUNTX
                            , ML_COVER_COUNTY
                            , blur
                            , true);
}

void MLEnsembleModel::onVlcMlEvent(const MLEvent &event)
{
    switch (event.i_type)
    {
        /* There are no events for ensembles: when tracks come or go, reload the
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

vlc_ml_sorting_criteria_t MLEnsembleModel::nameToCriteria(QByteArray name) const
{
    return QHash<QByteArray, vlc_ml_sorting_criteria_t> {
        {QByteArrayLiteral("name"), VLC_ML_SORTING_ALPHA},
    }.value(name, VLC_ML_SORTING_DEFAULT);
}

std::unique_ptr<MLListCacheLoader>
MLEnsembleModel::createMLLoader() const
{
    return std::make_unique<MLListCacheLoader>(m_mediaLib, std::make_shared<MLEnsembleModel::Loader>(*this));
}

size_t MLEnsembleModel::Loader::count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    return vlc_ml_count_ensembles( ml, queryParams );
}

std::vector<std::unique_ptr<MLItem>>
MLEnsembleModel::Loader::load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    ml_unique_ptr<vlc_ml_ensemble_list_t> list( vlc_ml_list_ensembles( ml, queryParams ) );
    if ( list == nullptr )
        return {};
    std::vector<std::unique_ptr<MLItem>> res;
    for( const vlc_ml_ensemble_t& ensemble: ml_range_iterate<vlc_ml_ensemble_t>( list ) )
        res.emplace_back( std::make_unique<MLEnsemble>( &ensemble ) );
    return res;
}

std::unique_ptr<MLItem>
MLEnsembleModel::Loader::loadItemById(vlc_medialibrary_t*, MLItemId) const
{
    /* No "get one ensemble" request yet; only used to refresh an item after a
     * change event, which these don't send yet either. */
    return nullptr;
}
