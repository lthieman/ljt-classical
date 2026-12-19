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
        radio.refreshMood()
    }

    // a mood lapses by itself after about three hours: notice when it has
    Timer {
        interval: 60000
        running: root.visible
        repeat: true
        onTriggered: root.radio.refreshMood()
    }

    // the moods the radio can be told about, in the order of vlc_ml_radio_mood_t after "none"
    readonly property var moodNames: [qsTr("Calm"), qsTr("Cheerful"), qsTr("Wistful"),
        qsTr("Dramatic"), qsTr("Energetic"), qsTr("Focus")]

    readonly property var categoryNames: [qsTr("Symphonies"), qsTr("Concertos"), qsTr("Chamber music"),
        qsTr("Sonatas"), qsTr("Piano and solo pieces"), qsTr("Variations"), qsTr("Orchestral"),
        qsTr("Vocal"), qsTr("Sacred and choral"), qsTr("Opera and ballet"), qsTr("Other")]

    // A small line drawing of a radio, in the colour of the text beside it
    component RadioGlyph: Item {
        id: glyph

        property real size: VLCStyle.icon_normal
        property color glyphColor: "white"
        readonly property real line: Math.max(1, Math.round(size * 0.09))

        implicitWidth: size * 1.4
        implicitHeight: size
        Layout.preferredWidth: implicitWidth
        Layout.preferredHeight: implicitHeight

        // the aerial
        Rectangle {
            x: glyph.size * 0.85
            y: glyph.size * 0.02
            width: glyph.line
            height: glyph.size * 0.45
            color: glyph.glyphColor
            transformOrigin: Item.Bottom
            rotation: 28
        }
        // the case
        Rectangle {
            y: glyph.size * 0.3
            width: parent.width
            height: glyph.size * 0.7
            radius: glyph.size * 0.1
            color: "transparent"
            border.width: glyph.line
            border.color: glyph.glyphColor
        }
        // the speaker
        Rectangle {
            x: glyph.size * 0.17
            y: glyph.size * 0.65 - width / 2
            width: glyph.size * 0.36
            height: width
            radius: width / 2
            color: "transparent"
            border.width: glyph.line
            border.color: glyph.glyphColor
        }
        // the dial and the button
        Rectangle {
            x: glyph.size * 0.8
            y: glyph.size * 0.52
            width: glyph.size * 0.46
            height: glyph.line
            color: glyph.glyphColor
        }
        Rectangle {
            x: glyph.size * 0.92
            y: glyph.size * 0.72
            width: glyph.size * 0.22
            height: width
            radius: width / 2
            color: glyph.glyphColor
        }
    }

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
                    text: qsTr("Click a station and the music starts, one work after another. " +
                               "Give a piece a thumbs up or down, or skip it with Next, and the radio " +
                               "learns what you like. The buttons are in the player controls.")
                }

                Widgets.SubtitleLabel {
                    color: theme.accent
                    Layout.fillWidth: true
                    Layout.topMargin: VLCStyle.margin_normal
                    font.pixelSize: VLCStyle.fontSize_xlarge
                    text: qsTr("Your mood")
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: VLCStyle.margin_small

                    Repeater {
                        model: root.moodNames

                        Widgets.ButtonExt {
                            required property int index
                            required property string modelData

                            text: modelData
                            checked: root.radio.mood === index + 1
                            // choosing the mood that is on switches it off
                            onClicked: root.radio.setMood(checked ? 0 : index + 1)
                        }
                    }
                }

                Widgets.LabelExt {
                    color: theme.fg.secondary
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: root.radio.mood > 0
                          ? qsTr("The radio is learning what you like when you are in this mood. It lapses by itself after about three hours.")
                          : qsTr("Optional. Tell the radio your mood and it learns which music you enjoy in it. It lapses by itself after about three hours.")
                }

                Widgets.SubtitleLabel {
                    color: theme.accent
                    Layout.fillWidth: true
                    Layout.topMargin: VLCStyle.margin_normal
                    font.pixelSize: VLCStyle.fontSize_xlarge
                    text: qsTr("Your stations")
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: VLCStyle.column_spacing

                    Repeater {
                        model: root.radio.stations

                        Item {
                            id: card

                            required property var modelData
                            readonly property bool playing: root.radio.active && root.radio.stationName === modelData.name
                            readonly property real tileWidth: VLCStyle.gridCover_network_width
                            readonly property real tileHeight: VLCStyle.gridCover_network_height

                            width: tileWidth
                            height: tile.height + info.implicitHeight + VLCStyle.margin_xsmall

                            // The picture
                            Rectangle {
                                id: tile

                                width: card.tileWidth
                                height: card.tileHeight
                                radius: VLCStyle.gridCover_radius
                                color: theme.bg.secondary
                                border.width: card.playing || tileMouse.containsMouse ? VLCStyle.margin_xxxsmall * 2 : 0
                                border.color: card.playing ? theme.fg.primary : theme.fg.secondary

                                Widgets.LabelExt {
                                    anchors.centerIn: parent
                                    color: theme.fg.secondary
                                    font.pixelSize: tile.height * 0.4
                                    text: card.playing ? "\u25B6" : "\u266B"
                                }

                                MouseArea {
                                    id: tileMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.radio.start(card.modelData.id)
                                }
                            }

                            Column {
                                id: info

                                anchors.top: tile.bottom
                                anchors.topMargin: VLCStyle.margin_xsmall
                                width: card.tileWidth
                                spacing: VLCStyle.margin_xxxsmall

                                Widgets.LabelExt {
                                    width: parent.width
                                    color: theme.fg.primary
                                    elide: Text.ElideRight
                                    font.bold: card.playing
                                    text: card.modelData.name
                                }
                                Widgets.LabelExt {
                                    width: parent.width
                                    color: theme.fg.secondary
                                    elide: Text.ElideRight
                                    text: root.describe(card.modelData.filter)
                                }
                                Widgets.LabelExt {
                                    width: parent.width
                                    color: theme.fg.secondary
                                    elide: Text.ElideRight
                                    text: qsTr("%1 pieces · %2 played").arg(card.modelData.pieces).arg(card.modelData.played)
                                }
                            }
                        }
                    }
                }

                Widgets.ButtonExt {
                    id: manageButton

                    text: qsTr("Manage stations")
                    onClicked: root.radio.manageStations()

                    // the icon font has no radio, so the button draws its own next to the text
                    contentItem: RowLayout {
                        spacing: VLCStyle.margin_xsmall

                        Item { Layout.fillWidth: true }
                        RadioGlyph {
                            size: manageButton.iconSize
                            glyphColor: manageButton.color
                        }
                        Widgets.LabelExt {
                            text: manageButton.text
                            color: manageButton.color
                        }
                        Item { Layout.fillWidth: true }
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
                        text: qsTr("Why this piece?")
                        onClicked: root.radio.whyThisPiece()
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
