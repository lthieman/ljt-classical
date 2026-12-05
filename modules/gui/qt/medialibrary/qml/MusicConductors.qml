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

import VLC.MediaLibrary

import VLC.Util
import VLC.Widgets as Widgets
import VLC.MainInterface
import VLC.Style

// Classical music: the list of conductors.
// Grid and list mode show the same table for now.
MainViewLoader {
    id: root

    readonly property var currentIndex: currentItem?.currentIndex ?? - 1

    property Component header: null

    readonly property int contentLeftMargin: currentItem?.contentLeftMargin ?? 0
    readonly property int contentRightMargin: currentItem?.contentRightMargin ?? 0

    property int displayMarginBeginning: 0
    property int displayMarginEnd: 0

    property bool enableBeginningFade: true
    property bool enableEndFade: true

    property alias sortOrder: conductorModel.sortOrder
    property alias sortCriteria: conductorModel.sortCriteria

    // Double-click or Enter on a conductor
    signal showTracksView(var id, string name, int reason)

    // Searching conductors isn't supported by the media library yet
    isSearchable: false
    model: conductorModel

    sortModel: [
        { text: qsTr("Alphabetic"), criteria: "name" }
    ]

    list: tableComponent
    grid: tableComponent
    emptyLabel: emptyLabelComponent

    // Playing plays all the conductor's tracks, one recording after the other
    MLContextMenu {
        id: contextMenu

        model: conductorModel

        actions: [{
            "text": qsTr("Play"),
            "action": contextMenu.addAndPlay
        }, {
            "text": qsTr("Enqueue"),
            "action": contextMenu.enqueue
        }]
    }

    MLConductorModel {
        id: conductorModel
        ml: MediaLib

        onCountChanged: {
            if (conductorModel.count > 0 && !selectionModel.hasSelection) {
                root.resetFocus()
            }
        }
    }

    Component {
        id: tableComponent

        Widgets.TableViewExt {
            id: tableView_id

            property var _modelSmall: [{
                weight: 1,

                model: {
                    criteria: "name",

                    subCriterias: [ "nb_tracks" ],

                    text: qsTr("Conductor"),

                    headerDelegate: tableColumns.titleTextHeaderDelegate,
                    colDelegate: tableColumns.titleTextDelegate
                }
            }]

            property var _modelMedium: [{
                weight: 1,

                model: {
                    criteria: "name",

                    text: qsTr("Conductor"),

                    headerDelegate: tableColumns.titleTextHeaderDelegate,
                    colDelegate: tableColumns.titleTextDelegate
                }
            }, {
                size: 1,

                model: {
                    criteria: "nb_tracks",

                    text: qsTr("Tracks"),

                    isSortable: false
                }
            }]

            model: conductorModel

            sortModel: (_availableRowWidth < VLCStyle.colWidth(4)) ? _modelSmall
                                                                   : _modelMedium

            selectionModel: root.selectionModel
            focus: true
            Navigation.parentItem: root
            rowHeight: VLCStyle.tableRow_height

            displayMarginBeginning: root.displayMarginBeginning
            displayMarginEnd: root.displayMarginEnd

            fadingEdge.enableBeginningFade: root.enableBeginningFade
            fadingEdge.enableEndFade: root.enableEndFade

            preferredHeader: root.header

            rowContextMenu: contextMenu

            onRightClick: (_, _, globalMousePos) => {
                contextMenu.popup(selectionModel.selectedIndexes, globalMousePos)
            }

            onActionForSelection: (selection) => {
                if (selection.length !== 1)
                    return
                const conductor = conductorModel.getDataAt(selection[0])
                root.showTracksView(conductor.id, conductor.name, Qt.TabFocusReason)
            }

            onItemDoubleClicked: (index, model) => {
                root.showTracksView(model.id, model.name, Qt.MouseFocusReason)
            }

            // Text only: the cover column's play button would treat the
            // conductor id as a media id
            Widgets.TableColumns {
                id: tableColumns

                showCriterias: (tableView_id.sortModel === tableView_id._modelSmall)
            }
        }
    }

    Component {
        id: emptyLabelComponent

        Widgets.EmptyLabelButton {
            text: qsTr("No conductors found\nThe CONDUCTOR tag is read from your files")
            Navigation.parentItem: root
            cover: VLCStyle.noArtAlbumCover
        }
    }
}
