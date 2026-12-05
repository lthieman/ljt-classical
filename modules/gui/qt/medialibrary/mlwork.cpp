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

#include "qt.hpp"

MLWork::MLWork(const vlc_ml_work_t *_data)
    : MLItem( MLItemId( _data->i_id, VLC_ML_PARENT_WORK ) )
    , m_title    ( QString::fromUtf8( _data->psz_title ) )
    , m_catalogue( QString::fromUtf8( _data->psz_catalogue ) )
    , m_category ( _data->i_category )
    , m_nbTracks ( (unsigned int)_data->i_nb_present_tracks )
{
}

MLWork::MLWork(MLItemId id, const QString& title, unsigned int nbTracks)
    : MLItem( id )
    , m_title    ( title )
    , m_category ( 10 ) /* other */
    , m_nbTracks ( nbTracks )
{
}

unsigned int MLWork::getCategory() const
{
    return m_category;
}

QString MLWork::getCategoryName() const
{
    return categoryName(m_category);
}

QString MLWork::categoryName(unsigned int category)
{
    switch (category)
    {
    case 0: return qtr("Symphonies");
    case 1: return qtr("Concertos");
    case 2: return qtr("Chamber music");
    case 3: return qtr("Sonatas");
    case 4: return qtr("Piano & solo pieces");
    case 5: return qtr("Variations");
    case 6: return qtr("Orchestral");
    case 7: return qtr("Vocal");
    case 8: return qtr("Sacred & choral");
    case 9: return qtr("Opera & ballet");
    default: return qtr("Other");
    }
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
