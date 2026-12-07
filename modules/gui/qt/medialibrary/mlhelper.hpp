/*****************************************************************************
 * Copyright (C) 2019 VLC authors and VideoLAN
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

#ifndef MLHELPER_HPP
#define MLHELPER_HPP

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <memory>
#include <vector>

#include <vlc_media_library.h>

#include <QString>
#include <QUrl>
#include <QVariant>

template<typename T>
class MLDeleter
{
public:
    void operator() (T* obj) {
        vlc_ml_release(obj);
    }
};

template<typename T>
using ml_unique_ptr = std::unique_ptr<T, MLDeleter<T> >;

template<typename T>
class MLListRange
{
public:
    MLListRange( T* begin, T* end )
        : m_begin(begin)
        , m_end(end)
    {
    }

    T* begin() const
    {
        return m_begin;
    }

    T* end() const
    {
        return m_end;
    }

private:
    T* m_begin;
    T* m_end;
};

template<typename T, typename L>
MLListRange<T> ml_range_iterate(L& list)
{
    return MLListRange<T>{ list->p_items, list->p_items + list->i_nb_items };
}

QString toValidLocalFile(const char *mrl);

QString channelNameFromNbChannels(unsigned nbChannels);
QString resolutionNameFromSize(unsigned maxWidth, unsigned maxHeight);

template <typename T, typename O>
void thumbnailCopy(const MLListRange<T> &list, O dst, const int max)
{
    int count = 0;
    for (const auto &item : list)
    {
        if (item.thumbnails[VLC_ML_THUMBNAIL_SMALL].i_status != VLC_ML_THUMBNAIL_STATUS_AVAILABLE)
            continue;

        const auto path = toValidLocalFile(item.thumbnails[VLC_ML_THUMBNAIL_SMALL].psz_mrl);
        if (path.isEmpty())
            continue;

        *dst++ = path;
        ++count;
        if (count == max)
            return;
    }
}

template<typename T>
QVariantList getVariantList(const QList<T> & desc)
{
    QVariantList list;

    for (const T & item : desc)
    {
        list.append(QVariant::fromValue(item));
    }

    return list;
}

/* The tracks to play for a collection. A classical work can exist in several
 * recordings (albums): playing a work plays its first recording only, the
 * works' tracks page still lists them all. The list is sorted by recording. */
inline std::vector<const vlc_ml_media_t*> mediaToPlay(const vlc_ml_media_list_t* list, vlc_ml_parent_type parentType)
{
    std::vector<const vlc_ml_media_t*> res;
    if (list == nullptr)
        return res;
    int64_t firstAlbum = 0;
    for (size_t i = 0; i < list->i_nb_items; ++i)
    {
        const vlc_ml_media_t& media = list->p_items[i];
        const int64_t album = media.i_subtype == VLC_ML_MEDIA_SUBTYPE_ALBUMTRACK
                                ? media.album_track.i_album_id : 0;
        if (parentType == VLC_ML_PARENT_WORK)
        {
            if (i == 0)
                firstAlbum = album;
            else if (album != firstAlbum)
                continue;
        }
        res.push_back(&media);
    }
    return res;
}

QString urlToDisplayString(const QUrl &url);

QUrl getParentURLFromURL(const QString &);
QString getFirstSymbol(const QString &);

#endif // MLHELPER_HPP
