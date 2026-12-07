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

// Classical music: the works of one composer (set parentId).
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

    property alias parentId: workModel.parentId
    property alias sortOrder: workModel.sortOrder
    property alias sortCriteria: workModel.sortCriteria

    // Double-click or Enter on a work
    signal showTracksView(var id, string title, int reason)

    // Searching works isn't supported by the media library yet
    isSearchable: false
    model: workModel

    sortModel: [
        { text: qsTr("Alphabetic"), criteria: "title" },
        { text: qsTr("Catalogue number"), criteria: "catalogue" },
        { text: qsTr("Category"), criteria: "category" }
    ]

    // A work with a single track has nothing to list: play it right away
    function openWork(work, reason) {
        if (work.nb_tracks === 1)
            MediaLib.addAndPlay(work.id)
        else
            showTracksView(work.id, work.title, reason)
    }

    list: tableComponent
    grid: tableComponent
    emptyLabel: emptyLabelComponent

    // Playing a work plays its first recording; the tracks page lists them all
    MLContextMenu {
        id: contextMenu

        model: workModel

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

    // Right click on a category heading: all the works of the category
    NativeMenu {
        id: categoryMenu

        actions: [{
            "text": qsTr("Play"),
            "action": (dataList, options) => workModel.playCategory(options.category, false)
        }, {
            "text": qsTr("Enqueue"),
            "action": (dataList, options) => workModel.playCategory(options.category, true)
        }, {
            "text": qsTr("Add to a playlist"),
            "action": (dataList, options) => workModel.addCategoryToAPlaylist(options.category)
        }]

        onRequestData: (requestID, indexes) => setData(requestID, [])
    }

    MLWorkModel {
        id: workModel
        ml: MediaLib

        onCountChanged: {
            if (workModel.count > 0 && !selectionModel.hasSelection) {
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
                    criteria: "title",

                    subCriterias: [ "nb_tracks" ],

                    text: qsTr("Work"),

                    headerDelegate: tableColumns.titleTextHeaderDelegate,
                    colDelegate: tableColumns.titleTextDelegate
                }
            }]

            property var _modelMedium: [{
                weight: 1,

                model: {
                    criteria: "title",

                    text: qsTr("Work"),

                    headerDelegate: tableColumns.titleTextHeaderDelegate,
                    colDelegate: tableColumns.titleTextDelegate
                }
            }, {
                size: 1,

                model: {
                    criteria: "catalogue",

                    text: qsTr("Catalogue"),

                    isSortable: true
                }
            }, {
                size: 1,

                model: {
                    criteria: "nb_tracks",

                    text: qsTr("Tracks"),

                    isSortable: false
                }
            }]

            model: workModel

            // Symphonies, concertos, sonatas... get a heading when sorted by category
            opaqueSectionLabel: true
            section.property: root.sortCriteria === "category" ? "category_name" : ""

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

            onSectionRightClick: (section, globalMousePos) => {
                categoryMenu.popup([], globalMousePos, { category: section })
            }

            onRightClick: (_, _, globalMousePos) => {
                contextMenu.popup(selectionModel.selectedIndexes, globalMousePos)
            }

            onActionForSelection: (selection) => {
                if (selection.length !== 1)
                    return
                const work = workModel.getDataAt(selection[0])
                root.openWork(work, Qt.TabFocusReason)
            }

            onItemDoubleClicked: (index, model) => {
                root.openWork(model, Qt.MouseFocusReason)
            }

            // Text only: the cover column's play button would treat the
            // composer id as a media id
            Widgets.TableColumns {
                id: tableColumns

                showCriterias: (tableView_id.sortModel === tableView_id._modelSmall)
            }
        }
    }

    Component {
        id: emptyLabelComponent

        Widgets.EmptyLabelButton {
            text: qsTr("No works found for this composer")
            Navigation.parentItem: root
            cover: VLCStyle.noArtAlbumCover
        }
    }
}
