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
#include "mlcomposer.hpp"

MLComposer::MLComposer(const vlc_ml_composer_t *_data, unsigned int nbWorks)
    : MLItem( MLItemId( _data->i_id, VLC_ML_PARENT_COMPOSER ) )
    , m_name     ( QString::fromUtf8( _data->psz_name ) )
    , m_displayName( QString::fromUtf8( _data->psz_display_name ) )
    , m_nbTracks ( (unsigned int)_data->i_nb_present_tracks )
    , m_nbWorks  ( nbWorks )
{
}

QString MLComposer::getDisplayName() const
{
    return m_displayName;
}

QString MLComposer::getName() const
{
    return m_name;
}

unsigned int MLComposer::getNbTracks() const
{
    return m_nbTracks;
}

unsigned int MLComposer::getNbWorks() const
{
    return m_nbWorks;
}
