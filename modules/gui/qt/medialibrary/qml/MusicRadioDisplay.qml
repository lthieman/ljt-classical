/*****************************************************************************
 * LJT-Classical radio mode: the station picker and what is playing
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * ( at your option ) any later version.
 *****************************************************************************/
import QtQuick
import QtQuick.Layouts

import VLC.MainInterface
import VLC.MediaLibrary

import VLC.Style
import VLC.Widgets as Widgets

Widgets.PageExt {
    id: root

    title: qsTr("Radio")

    hasGridListMode: false
    isSearchable: false

    readonly property var radio: MainCtx.mediaLibrary.radio

    Component.onCompleted: {
        radio.refreshStations()
        radio.refreshChoices()
    }

    readonly property var categoryNames: [qsTr("Symphonies"), qsTr("Concertos"), qsTr("Chamber music"),
        qsTr("Sonatas"), qsTr("Piano and solo pieces"), qsTr("Variations"), qsTr("Orchestral"),
        qsTr("Vocal"), qsTr("Sacred and choral"), qsTr("Opera and ballet"), qsTr("Other")]

    // What a station plays, in words
    function describe(filterJson) {
        if (!filterJson)
            return qsTr("The whole library")
        let f = {}
        try { f = JSON.parse(filterJson) } catch (e) { return "" }
        const parts = []
        if (f.genre) parts.push(f.genre)
        if (f.composer) parts.push(f.composer)
        if (f.category !== undefined) parts.push(categoryNames[f.category] ?? "")
        return parts.length ? parts.join(" · ") : qsTr("The whole library")
    }

    function setCurrentItemFocus(reason) {
        stationRepeater.itemAt(0)?.forceActiveFocus(reason)
    }

    contentItem: FocusScope {
        id: content

        focus: true

        readonly property ColorContext colorContext: ColorContext {
            id: theme
            colorSet: ColorContext.View
        }

        // same side margins as the other pages
        property real leftPadding: VLCStyle.dynamicAppMargins(width) + VLCStyle.layout_left_margin
        property real rightPadding: VLCStyle.dynamicAppMargins(width) + VLCStyle.layout_right_margin

        Flickable {
            id: flick

            anchors.fill: parent
            contentWidth: width
            contentHeight: column.implicitHeight + VLCStyle.margin_large
            clip: true

            ColumnLayout {
                id: column

                x: content.leftPadding
                width: flick.width - content.leftPadding - content.rightPadding
                spacing: VLCStyle.margin_normal

                Widgets.LabelExt {
                    color: theme.fg.primary
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("Pick a station and the music starts, one work after another. " +
                               "Give a piece a thumbs up or down, or skip it with Next, and the radio " +
                               "learns what you like. The buttons are in the player controls.")
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: VLCStyle.margin_small

                    Repeater {
                        id: stationRepeater

                        model: root.radio.stations

                        Widgets.ButtonExt {
                            required property var modelData

                            text: modelData.name
                            checked: root.radio.active && root.radio.stationName === modelData.name
                            onClicked: root.radio.start(modelData.id)
                        }
                    }
                }

                Widgets.LabelExt {
                    color: theme.fg.primary
                    Layout.fillWidth: true
                    Layout.topMargin: VLCStyle.margin_normal
                    font.pixelSize: VLCStyle.fontSize_large
                    text: qsTr("Your stations")
                }

                Repeater {
                    model: root.radio.stations

                    RowLayout {
                        required property var modelData

                        Layout.fillWidth: true
                        spacing: VLCStyle.margin_small

                        Widgets.LabelExt {
                            color: theme.fg.primary
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: modelData.name + "  —  " + root.describe(modelData.filter)
                        }
                        Widgets.ButtonExt {
                            visible: !modelData.builtin
                            text: qsTr("Remove")
                            onClicked: root.radio.deleteStation(modelData.id)
                        }
                    }
                }

                Widgets.LabelExt {
                    color: theme.fg.primary
                    Layout.fillWidth: true
                    Layout.topMargin: VLCStyle.margin_normal
                    font.pixelSize: VLCStyle.fontSize_large
                    text: qsTr("Add a station")
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: VLCStyle.margin_small

                    Widgets.TextFieldExt {
                        id: newName
                        width: VLCStyle.dp(220, VLCStyle.scale)
                        placeholderText: qsTr("Name")
                    }
                    Widgets.ComboBoxExt {
                        id: newGenre
                        implicitWidth: VLCStyle.dp(160, VLCStyle.scale)
                        model: [qsTr("Any genre")].concat(root.radio.genres)
                    }
                    Widgets.ComboBoxExt {
                        id: newComposer
                        implicitWidth: VLCStyle.dp(200, VLCStyle.scale)
                        model: [qsTr("Any composer")].concat(root.radio.composers)
                    }
                    Widgets.ComboBoxExt {
                        id: newCategory
                        implicitWidth: VLCStyle.dp(180, VLCStyle.scale)
                        model: [qsTr("Any kind of work")].concat(root.categoryNames)
                    }
                    Widgets.ButtonExt {
                        text: qsTr("Add")
                        enabled: newName.text.trim().length > 0
                        onClicked: {
                            root.radio.createStation(newName.text,
                                                     newGenre.currentIndex > 0 ? newGenre.currentText : "",
                                                     newComposer.currentIndex > 0 ? newComposer.currentText : "",
                                                     newCategory.currentIndex - 1)
                            newName.text = ""
                        }
                    }
                }

                Widgets.LabelExt {
                    color: theme.fg.primary
                    visible: root.radio.active
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.pixelSize: VLCStyle.fontSize_large
                    text: qsTr("On the radio: %1").arg(root.radio.stationName)
                }

                Widgets.LabelExt {
                    color: theme.fg.primary
                    visible: root.radio.active && root.radio.pieceTitle !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: root.radio.pieceTitle
                }

                Flow {
                    visible: root.radio.active
                    Layout.fillWidth: true
                    spacing: VLCStyle.margin_small

                    Widgets.ButtonExt {
                        text: qsTr("Not for me")
                        onClicked: root.radio.thumbDown()
                    }
                    Widgets.ButtonExt {
                        text: qsTr("Another recording")
                        enabled: root.radio.canChangeVersion
                        onClicked: root.radio.anotherVersion()
                    }
                    Widgets.ButtonExt {
                        text: qsTr("Like")
                        checked: root.radio.liked
                        onClicked: root.radio.thumbUp()
                    }
                    Widgets.ButtonExt {
                        text: qsTr("Stop radio")
                        onClicked: root.radio.stop()
                    }
                }

                Widgets.LabelExt {
                    color: theme.fg.primary
                    visible: root.radio.message !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: root.radio.message
                }
            }
        }
    }
}
