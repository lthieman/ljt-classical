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

    Component.onCompleted: radio.refreshStations()

    function setCurrentItemFocus(reason) {
        stationRepeater.itemAt(0)?.forceActiveFocus(reason)
    }

    contentItem: FocusScope {
        focus: true

        property real leftPadding: VLCStyle.margin_large
        property real rightPadding: VLCStyle.margin_large

        Flickable {
            anchors.fill: parent
            contentWidth: width
            contentHeight: column.implicitHeight + VLCStyle.margin_large
            clip: true

            ColumnLayout {
                id: column

                x: parent.parent.leftPadding
                width: parent.width - parent.parent.leftPadding - parent.parent.rightPadding
                spacing: VLCStyle.margin_normal

                Widgets.LabelExt {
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
                    visible: root.radio.active
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.pixelSize: VLCStyle.fontSize_large
                    text: qsTr("On the radio: %1").arg(root.radio.stationName)
                }

                Widgets.LabelExt {
                    visible: root.radio.active && root.radio.pieceTitle !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: root.radio.pieceTitle
                }

                RowLayout {
                    visible: root.radio.active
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
                    visible: root.radio.message !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: root.radio.message
                }
            }
        }
    }
}
