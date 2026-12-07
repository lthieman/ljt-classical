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

// Classical music: the list of composers.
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

    property alias searchPattern: composerModel.searchPattern
    property alias sortOrder: composerModel.sortOrder
    property alias sortCriteria: composerModel.sortCriteria

    // Double-click or Enter on a composer
    signal showWorksView(var id, string name, int reason)

    // Accent- and case-insensitive match on the name
    isSearchable: true
    model: composerModel

    sortModel: [
        { text: qsTr("Alphabetic"), criteria: "name" }
    ]

    list: tableComponent
    grid: gridComponent
    emptyLabel: emptyLabelComponent

    // Playing plays all the composer's tracks, work by work
    MLContextMenu {
        id: contextMenu

        model: composerModel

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

    MLComposerModel {
        id: composerModel
        ml: MediaLib

        coverDefault: VLCStyle.noArtAlbumCover

        onCountChanged: {
            if (composerModel.count > 0 && !selectionModel.hasSelection) {
                root.resetFocus()
            }
        }
    }

    function _actionAtIndex(index) {
        if (selectionModel.selectedIndexes.length > 1) {
            composerModel.addAndPlay( selectionModel.selectedIndexes )
        } else if (selectionModel.selectedIndexes.length === 1) {
            const sel = selectionModel.selectedIndexes[0]
            const item = composerModel.getDataAt(sel)
            showWorksView(item.id, item.name, Qt.TabFocusReason)
        }
    }

    MLDragItem {
        id: composerDragItem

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
            model: composerModel

            headerDelegate: root.header

            displayMarginBeginning: root.displayMarginBeginning
            displayMarginEnd: root.displayMarginEnd

            delegate: Widgets.GridItem {
                id: composerGridDelegate

                property var model: ({})
                property int index: -1

                width: gridView_id.cellWidth
                height: gridView_id.cellHeight

                pictureWidth: gridView_id.maxPictureWidth
                pictureHeight: gridView_id.maxPictureHeight

                image: model.cover || ""
                cacheImage: true // for this view, we generate custom covers, cache it

                fallbackImage: VLCStyle.noArtAlbumCover

                dragItem: composerDragItem

                onItemDoubleClicked: root.showWorksView(model.id, model.name, Qt.MouseFocusReason)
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
                            text: model.display_name || qsTr("Unknown composer")
                            color: "white"
                            horizontalAlignment: Text.AlignHCenter
                        }

                        Widgets.CaptionLabel {
                            width: overlay.width
                            text: qsTr("%1 Work", "%1 Works", model.nb_works).arg(model.nb_works)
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
                    criteria: "display_name",

                    subCriterias: [ "nb_works" ],

                    text: qsTr("Composer"),

                    headerDelegate: tableColumns.titleHeaderDelegate,
                    colDelegate: tableColumns.titleDelegate
                }
            }]

            property var _modelMedium: [{
                weight: 1,

                model: {
                    criteria: "display_name",

                    text: qsTr("Composer"),

                    headerDelegate: tableColumns.titleHeaderDelegate,
                    colDelegate: tableColumns.titleDelegate
                }
            }, {
                size: 1,

                model: {
                    criteria: "nb_works",

                    text: qsTr("Works"),

                    isSortable: false
                }
            }]

            model: composerModel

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
                const composer = composerModel.getDataAt(selection[0])
                root.showWorksView(composer.id, composer.name, Qt.TabFocusReason)
            }

            onItemDoubleClicked: (index, model) => {
                root.showWorksView(model.id, model.name, Qt.MouseFocusReason)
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
            text: qsTr("No composers found\nPlease try adding sources")
            Navigation.parentItem: root
            cover: VLCStyle.noArtAlbumCover
        }
    }
}
