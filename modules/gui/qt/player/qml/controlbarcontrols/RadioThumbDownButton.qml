/*****************************************************************************
 * LJT-Classical radio mode: control bar button (Radio: not for me, play this less)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * ( at your option ) any later version.
 *****************************************************************************/
import QtQuick

import VLC.MainInterface
import VLC.Widgets as Widgets
import VLC.Style
import VLC.Util

Widgets.IconToolButton {
    id: radioBtn

    // Only meaningful while a radio session is playing
    readonly property var _radio: MainCtx.mediaLibraryAvailable ? MainCtx.mediaLibrary.radio : null

    // A plain symbol: the icon font has no glyph for it
    font.family: Qt.application.font.family
    text: "\u2298"
    description: qsTr("Radio: not for me, play this less")
    enabled: !!_radio && _radio.active && true
    checked: false

    onClicked: _radio.thumbDown()

    AccessibleCompat.id: "radioThumbDownButton"
}
