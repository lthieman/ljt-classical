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

// Classical music: "Composers" tab of the Music view.
Widgets.PageLoader {
    id: root

    pageModel: [{
        name: "all",
        default: true,
        component: composersComponent
    }, {
        name: "works",
        component: worksComponent
    }, {
        name: "tracks",
        component: tracksComponent
    }]

    property int displayMarginBeginning: 0
    property int displayMarginEnd: 0

    property bool enableBeginningFade: true
    property bool enableEndFade: true

    Component {
        id: composersComponent

        Widgets.PageExt {
            id: composersPage

            title: qsTr("Composers")

            contentItem: MusicComposers {
                focus: true

                displayMarginBeginning: root.displayMarginBeginning
                displayMarginEnd: root.displayMarginEnd

                enableBeginningFade: root.enableBeginningFade
                enableEndFade: root.enableEndFade

                searchPattern: composersPage.search.pattern
                sortOrder: composersPage.sort.order
                sortCriteria: composersPage.sort.criteria

                onShowWorksView: (id, name, reason) => {
                    History.push([...root.pagePrefix, "works"], { parentId: id, composerName: name }, reason)
                }
            }
        }
    }

    Component {
        id: worksComponent

        Widgets.PageExt {
            id: worksPage

            property string composerName: ""
            property alias parentId: worksView.parentId

            title: qsTr("Composers - %1").arg(composerName)

            // A composer's works open grouped by category (symphonies, concertos, ...)
            defaultSortCriteria: "category"
            defaultSortOrder: Qt.AscendingOrder

            contentItem: MusicComposerWorks {
                id: worksView

                focus: true

                displayMarginBeginning: root.displayMarginBeginning
                displayMarginEnd: root.displayMarginEnd

                enableBeginningFade: root.enableBeginningFade
                enableEndFade: root.enableEndFade

                sortOrder: worksPage.sort.order
                sortCriteria: worksPage.sort.criteria

                onShowTracksView: (id, title, reason) => {
                    History.push([...root.pagePrefix, "tracks"],
                                 { parentId: id, workTitle: title, composerName: worksPage.composerName },
                                 reason)
                }
            }
        }
    }

    Component {
        id: tracksComponent

        Widgets.PageExt {
            id: tracksPage

            property string composerName: ""
            property string workTitle: ""
            property alias parentId: tracksView.parentId

            title: qsTr("%1 - %2").arg(workTitle).arg(composerName)

            // VLC's track list, showing the work's tracks: one recording
            // (album) after the other, in movement order
            contentItem: MusicTrackListDisplay {
                id: tracksView

                focus: true

                displayMarginBeginning: root.displayMarginBeginning
                displayMarginEnd: root.displayMarginEnd

                fadingEdge.enableBeginningFade: root.enableBeginningFade
                fadingEdge.enableEndFade: root.enableEndFade

                // No letter sections: the order is by recording and movement
                section.property: ""

                sortModel: [{
                    weight: 1,

                    model: {
                        criteria: "movement",
                        text: qsTr("Movement"),
                        isSortable: false
                    }
                }, {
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
