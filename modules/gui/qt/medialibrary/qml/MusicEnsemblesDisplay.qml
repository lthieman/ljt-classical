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
import QtQuick
import QtQml.Models
import VLC.MainInterface
import VLC.MediaLibrary

import VLC.Util
import VLC.Widgets as Widgets
import VLC.Style

// Classical music: "Ensembles" tab of the Music view.
Widgets.PageLoader {
    id: root

    pageModel: [{
        name: "all",
        default: true,
        component: ensemblesComponent
    }, {
        name: "tracks",
        component: tracksComponent
    }]

    property int displayMarginBeginning: 0
    property int displayMarginEnd: 0

    property bool enableBeginningFade: true
    property bool enableEndFade: true

    Component {
        id: ensemblesComponent

        Widgets.PageExt {
            id: ensemblesPage

            title: qsTr("Ensembles")

            contentItem: MusicEnsembles {
                focus: true

                displayMarginBeginning: root.displayMarginBeginning
                displayMarginEnd: root.displayMarginEnd

                enableBeginningFade: root.enableBeginningFade
                enableEndFade: root.enableEndFade

                searchPattern: ensemblesPage.search.pattern
                sortOrder: ensemblesPage.sort.order
                sortCriteria: ensemblesPage.sort.criteria

                onShowTracksView: (id, name, reason) => {
                    History.push([...root.pagePrefix, "tracks"], { parentId: id, ensembleName: name }, reason)
                }
            }
        }
    }

    Component {
        id: tracksComponent

        Widgets.PageExt {
            id: tracksPage

            property string ensembleName: ""
            property alias parentId: tracksView.parentId

            title: qsTr("%1 - %2").arg(qsTr("Ensembles")).arg(ensembleName)

            // VLC's track list, showing this ensemble's tracks: one recording
            // (album) after the other
            contentItem: MusicTrackListDisplay {
                id: tracksView

                focus: true

                displayMarginBeginning: root.displayMarginBeginning
                displayMarginEnd: root.displayMarginEnd

                fadingEdge.enableBeginningFade: root.enableBeginningFade
                fadingEdge.enableEndFade: root.enableEndFade

                // No letter sections: the order is by recording
                section.property: ""

                sortModel: [{
                    weight: 1,

                    model: tracksView._lineTitle
                }, {
                    weight: 1,

                    model: tracksView._lineAlbum
                }, {
                    size: 1,

                    model: tracksView._lineDuration
                }]
            }
        }
    }
}
