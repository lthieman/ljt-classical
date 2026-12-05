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
#include "mlwork.hpp"

MLWork::MLWork(const vlc_ml_work_t *_data)
    : MLItem( MLItemId( _data->i_id, VLC_ML_PARENT_WORK ) )
    , m_title    ( QString::fromUtf8( _data->psz_title ) )
    , m_catalogue( QString::fromUtf8( _data->psz_catalogue ) )
    , m_nbTracks ( (unsigned int)_data->i_nb_present_tracks )
{
}

MLWork::MLWork(MLItemId id, const QString& title, unsigned int nbTracks)
    : MLItem( id )
    , m_title    ( title )
    , m_nbTracks ( nbTracks )
{
}

QString MLWork::getCatalogue() const
{
    return m_catalogue;
}

QString MLWork::getTitle() const
{
    return m_title;
}

unsigned int MLWork::getNbTracks() const
{
    return m_nbTracks;
}
