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
import QtQuick.Templates as T
import QtQml.Models

import VLC.MediaLibrary

import VLC.Util
import VLC.Widgets as Widgets
import VLC.MainInterface
import VLC.Style

// Classical music: the list of conductors.
// List mode shows a table, grid mode shows covers.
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

    property alias searchPattern: conductorModel.searchPattern
    property alias sortOrder: conductorModel.sortOrder
    property alias sortCriteria: conductorModel.sortCriteria

    // Double-click or Enter on a conductor
    signal showTracksView(var id, string name, int reason)

    // Accent- and case-insensitive match on the name
    isSearchable: true
    model: conductorModel

    sortModel: [
        { text: qsTr("Alphabetic"), criteria: "name" }
    ]

    list: tableComponent
    grid: gridComponent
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
        }, {
            "text": qsTr("Add to a playlist"),
            "action": contextMenu.addToAPlaylist
        }]
    }

    MLConductorModel {
        id: conductorModel
        ml: MediaLib

        coverDefault: VLCStyle.noArtAlbumCover

        onCountChanged: {
            if (conductorModel.count > 0 && !selectionModel.hasSelection) {
                root.resetFocus()
            }
        }
    }

    function _actionAtIndex(index) {
        if (selectionModel.selectedIndexes.length > 1) {
            conductorModel.addAndPlay( selectionModel.selectedIndexes )
        } else if (selectionModel.selectedIndexes.length === 1) {
            const sel = selectionModel.selectedIndexes[0]
            const item = conductorModel.getDataAt(sel)
            showTracksView(item.id, item.name, Qt.TabFocusReason)
        }
    }

    MLDragItem {
        id: conductorDragItem

        view: root.currentItem

        indexes: indexesFlat ? selectionModel.selectedIndexesFlat : selectionModel.selectedIndexes
        indexesFlat: !!selectionModel.selectedIndexesFlat
    }

    /* Grid View */
    Component {
        id: gridComponent
        Widgets.ExpandGridItemView {
            id: gridView_id

            basePictureWidth: VLCStyle.gridCover_video_width
            basePictureHeight: VLCStyle.gridCover_video_width / 2
            titleHeight: 0
            subtitleHeight: 0

            selectionModel: root.selectionModel
            model: conductorModel

            headerDelegate: root.header

            displayMarginBeginning: root.displayMarginBeginning
            displayMarginEnd: root.displayMarginEnd

            delegate: Widgets.GridItem {
                id: conductorGridDelegate

                property var model: ({})
                property int index: -1

                width: gridView_id.cellWidth
                height: gridView_id.cellHeight

                pictureWidth: gridView_id.maxPictureWidth
                pictureHeight: gridView_id.maxPictureHeight

                image: model.cover || ""
                cacheImage: true // for this view, we generate custom covers, cache it

                fallbackImage: VLCStyle.noArtAlbumCover

                dragItem: conductorDragItem

                onItemDoubleClicked: root.showTracksView(model.id, model.name, Qt.MouseFocusReason)
                onItemClicked: (modifier, select) => { gridView_id.leftClickOnItem(modifier, index, select) }

                onPlayClicked: {
                    if (model.id)
                        MediaLib.addAndPlay(model.id)
                }

                onContextMenuButtonClicked: (_, globalMousePos) => {
                    gridView_id.rightClickOnItem(index)
                    contextMenu.popup(selectionModel.selectedIndexes, globalMousePos)
                }

                pictureOverlay: Item {
                    id: overlay

                    Rectangle {
                        anchors.fill: parent

                        radius: VLCStyle.gridCover_radius

                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.3) }
                            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.7) }
                        }
                    }

                    Column {
                        anchors.centerIn: parent

                        //FIXME use the right xxxLabel class
                        T.Label {
                            width: overlay.width
                            elide: Text.ElideRight
                            font.pixelSize: VLCStyle.fontSize_large
                            font.weight: Font.DemiBold
                            text: model.name || qsTr("Unknown conductor")
                            color: "white"
                            horizontalAlignment: Text.AlignHCenter
                        }

                        Widgets.CaptionLabel {
                            width: overlay.width
                            text: qsTr("%1 Track", "%1 Tracks", model.nb_tracks).arg(model.nb_tracks)
                            opacity: .7
                            color: "white"
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                }
            }

            focus: true

            onActionAtIndex: (index) => { root._actionAtIndex(index) }

            Navigation.parentItem: root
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

                    headerDelegate: tableColumns.titleHeaderDelegate,
                    colDelegate: tableColumns.titleDelegate
                }
            }]

            property var _modelMedium: [{
                weight: 1,

                model: {
                    criteria: "name",

                    text: qsTr("Conductor"),

                    headerDelegate: tableColumns.titleHeaderDelegate,
                    colDelegate: tableColumns.titleDelegate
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
            rowHeight: VLCStyle.tableCoverRow_height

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

            MLTableColumns {
                id: tableColumns

                criteriaCover: "coverNonBlur"

                showCriterias: (tableView_id.sortModel === tableView_id._modelSmall)

                titleCover_height: VLCStyle.listAlbumCover_height
                titleCover_width: VLCStyle.listAlbumCover_width
                titleCover_radius: VLCStyle.listAlbumCover_radius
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
