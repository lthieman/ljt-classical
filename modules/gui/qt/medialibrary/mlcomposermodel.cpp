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
#include "mlcomposermodel.hpp"

#include "mlhelper.hpp"
#include "mlcustomcover.hpp"

// NOTE: We multiply by 3 to cover most dpi settings.
static const int ML_COVER_WIDTH  = 260 * 3;
static const int ML_COVER_HEIGHT = 130 * 3;

static const int ML_COVER_COUNTX = 4;
static const int ML_COVER_COUNTY = 2;

static const int ML_COVER_BLUR = 4;

MLComposerModel::MLComposerModel(QObject *parent)
    : MLBaseModel(parent)
{
}

QVariant MLComposerModel::itemRoleData(const MLItem *item, const int role) const
{
    auto composer = static_cast<const MLComposer *>(item);
    if (!composer)
        return QVariant();

    switch (role)
    {
    case COMPOSER_ID:
        return QVariant::fromValue( composer->getId() );
    case COMPOSER_NAME:
        return QVariant::fromValue( composer->getName() );
    case COMPOSER_DISPLAY_NAME:
        return QVariant::fromValue( composer->getDisplayName() );
    case COMPOSER_NB_TRACKS:
        return QVariant::fromValue( composer->getNbTracks() );
    case COMPOSER_NB_WORKS:
        return QVariant::fromValue( composer->getNbWorks() );
    case COMPOSER_COVER:
        return getCover(composer, ML_COVER_BLUR);
    case COMPOSER_COVER_NONBLUR:
        return getCover(composer, 0);
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> MLComposerModel::roleNames() const
{
    return {
        { COMPOSER_ID, QByteArrayLiteral("id") },
        { COMPOSER_NAME, QByteArrayLiteral("name") },
        { COMPOSER_DISPLAY_NAME, QByteArrayLiteral("display_name") },
        { COMPOSER_NB_TRACKS, QByteArrayLiteral("nb_tracks") },
        { COMPOSER_NB_WORKS, QByteArrayLiteral("nb_works") },
        { COMPOSER_COVER, QByteArrayLiteral("cover") },
        { COMPOSER_COVER_NONBLUR, QByteArrayLiteral("coverNonBlur") },
    };
}

QString MLComposerModel::getCoverDefault() const
{
    return m_coverDefault;
}

void MLComposerModel::setCoverDefault(const QString& defaultCover)
{
    if (m_coverDefault == defaultCover)
        return;
    m_coverDefault = defaultCover;
    emit coverDefaultChanged();
}

QString MLComposerModel::getCover(const MLComposer* composer, int blur) const
{
    /* A mosaic of the covers of this composer's tracks */
    return MLCustomCover::url(composer->getId()
                            , QSize(ML_COVER_WIDTH, ML_COVER_HEIGHT)
                            , m_coverDefault
                            , ML_COVER_COUNTX
                            , ML_COVER_COUNTY
                            , blur
                            , true);
}

void MLComposerModel::onVlcMlEvent(const MLEvent &event)
{
    switch (event.i_type)
    {
        /* There are no events for composers: when tracks come or go, reload the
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

vlc_ml_sorting_criteria_t MLComposerModel::nameToCriteria(QByteArray name) const
{
    return QHash<QByteArray, vlc_ml_sorting_criteria_t> {
        {QByteArrayLiteral("name"), VLC_ML_SORTING_ALPHA},
        {QByteArrayLiteral("display_name"), VLC_ML_SORTING_ALPHA},
    }.value(name, VLC_ML_SORTING_DEFAULT);
}

std::unique_ptr<MLListCacheLoader>
MLComposerModel::createMLLoader() const
{
    return std::make_unique<MLListCacheLoader>(m_mediaLib, std::make_shared<MLComposerModel::Loader>(*this));
}

size_t MLComposerModel::Loader::count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    return vlc_ml_count_composers( ml, queryParams );
}

std::vector<std::unique_ptr<MLItem>>
MLComposerModel::Loader::load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const
{
    ml_unique_ptr<vlc_ml_composer_list_t> list( vlc_ml_list_composers( ml, queryParams ) );
    if ( list == nullptr )
        return {};
    std::vector<std::unique_ptr<MLItem>> res;
    for( const vlc_ml_composer_t& composer: ml_range_iterate<vlc_ml_composer_t>( list ) )
    {
        /* The number of works shown is what opening the composer lists */
        const size_t nbWorks = vlc_ml_count_composer_works( ml, nullptr, composer.i_id );
        res.emplace_back( std::make_unique<MLComposer>( &composer, (unsigned int)nbWorks ) );
    }
    return res;
}

std::unique_ptr<MLItem>
MLComposerModel::Loader::loadItemById(vlc_medialibrary_t*, MLItemId) const
{
    /* There is no "get one composer" request yet; only used to refresh an
     * item after a change event, which composers don't send yet either. */
    return nullptr;
}
