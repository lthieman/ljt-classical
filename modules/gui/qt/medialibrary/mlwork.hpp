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
#ifndef MLWORK_HPP
#define MLWORK_HPP

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "mlqmltypes.hpp"

class MLWork : public MLItem
{
public:
    MLWork(const vlc_ml_work_t * _data);

    /* For the "Other tracks" row of a composer: an entry that isn't a real work */
    MLWork(MLItemId id, const QString& title, unsigned int nbTracks);

    QString getTitle() const;
    unsigned int getCategory() const;
    QString getCategoryName() const;
    static QString categoryName(unsigned int category);
    QString getCatalogue() const;
    unsigned int getNbTracks() const;

private:
    QString m_title;
    QString m_catalogue;
    unsigned int m_category;
    unsigned int m_nbTracks;
};

#endif
