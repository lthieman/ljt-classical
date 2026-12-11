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
#ifndef MLWORKMODEL_HPP
#define MLWORKMODEL_HPP

#ifdef HAVE_CONFIG_H
#include <functional>
#include "config.h"
#endif

#include <memory>
#include "mlbasemodel.hpp"
#include "mlwork.hpp"

/* The works of one composer: set parentId to the composer's id */
class MLWorkModel : public MLBaseModel
{
    Q_OBJECT
    QML_ELEMENT

public:
    enum Roles
    {
        WORK_ID = Qt::UserRole + 1,
        WORK_TITLE,
        WORK_NB_TRACKS,
        WORK_CATALOGUE,
        WORK_CATEGORY,
        WORK_CATEGORY_NAME,
    };

public:
    explicit MLWorkModel(QObject *parent = nullptr);
    virtual ~MLWorkModel() = default;

    QHash<int, QByteArray> roleNames() const override;

    /* Plays (or enqueues) all the works of a category of the composer, in
     * title order. \a categoryName is the translated name of the category. */
    Q_INVOKABLE void playCategory(const QString& categoryName, bool enqueueOnly);

    /* Opens the "Add to a playlist" dialog with all the works of a category */
    Q_INVOKABLE void addCategoryToAPlaylist(const QString& categoryName);

private:
    void forCategoryWorks(const QString& categoryName, std::function<void(const QVariantList&)> callback);

protected:
    QVariant itemRoleData(const MLItem *item, int role) const override;

    std::unique_ptr<MLListCacheLoader> createMLLoader() const override;

private:
    void onVlcMlEvent(const MLEvent &event) override;
    vlc_ml_sorting_criteria_t nameToCriteria(QByteArray name) const override;

    struct Loader : public MLListCacheLoader::MLOp
    {
        using MLListCacheLoader::MLOp::MLOp;
        size_t count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const override;
        std::vector<std::unique_ptr<MLItem>> load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const override;
        std::unique_ptr<MLItem> loadItemById(vlc_medialibrary_t* ml, MLItemId itemId) const override;
    };
};

#endif // MLWORKMODEL_HPP
