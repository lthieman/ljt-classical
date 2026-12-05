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
#ifndef MLCONDUCTOR_HPP
#define MLCONDUCTOR_HPP

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "mlqmltypes.hpp"

class MLConductor : public MLItem
{
public:
    MLConductor(const vlc_ml_conductor_t * _data);

    QString getName() const;
    unsigned int getNbTracks() const;

private:
    QString m_name;
    unsigned int m_nbTracks;
};

#endif
