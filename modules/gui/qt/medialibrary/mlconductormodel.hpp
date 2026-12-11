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
#ifndef MLCONDUCTORMODEL_HPP
#define MLCONDUCTORMODEL_HPP

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <memory>
#include "mlbasemodel.hpp"
#include "mlconductor.hpp"

class MLConductorModel : public MLBaseModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString coverDefault READ getCoverDefault WRITE setCoverDefault
               NOTIFY coverDefaultChanged FINAL)

public:
    enum Roles
    {
        CONDUCTOR_ID = Qt::UserRole + 1,
        CONDUCTOR_NAME,
        CONDUCTOR_NB_TRACKS,
        CONDUCTOR_COVER,
        CONDUCTOR_COVER_NONBLUR,
    };

public:
    explicit MLConductorModel(QObject *parent = nullptr);
    virtual ~MLConductorModel() = default;

    QHash<int, QByteArray> roleNames() const override;

    QString getCoverDefault() const;
    void setCoverDefault(const QString& defaultCover);

signals:
    void coverDefaultChanged() const;

protected:
    QVariant itemRoleData(const MLItem *item, int role) const override;

    std::unique_ptr<MLListCacheLoader> createMLLoader() const override;

private:
    void onVlcMlEvent(const MLEvent &event) override;
    vlc_ml_sorting_criteria_t nameToCriteria(QByteArray name) const override;

    QString getCover(const MLConductor* conductor, int blur) const;

    QString m_coverDefault;

    struct Loader : public MLListCacheLoader::MLOp
    {
        using MLListCacheLoader::MLOp::MLOp;
        size_t count(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const override;
        std::vector<std::unique_ptr<MLItem>> load(vlc_medialibrary_t* ml, const vlc_ml_query_params_t* queryParams) const override;
        std::unique_ptr<MLItem> loadItemById(vlc_medialibrary_t* ml, MLItemId itemId) const override;
    };
};

#endif // MLCONDUCTORMODEL_HPP
