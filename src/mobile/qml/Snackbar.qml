// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

// Short message that goes away by itself.
Rectangle {
    id: control

    function show(message) {
        label.text = message
        visible = true
        opacity = 1
        timer.restart()
    }

    visible: false
    opacity: 0
    implicitHeight: label.implicitHeight
    radius: 12
    color: Theme.snackbar
    Accessible.role: Accessible.AlertMessage
    Accessible.name: label.text

    Behavior on opacity { NumberAnimation { duration: Theme.quick } }
    onOpacityChanged: if (opacity === 0) visible = false

    Label {
        id: label
        width: parent.width
        padding: 14
        wrapMode: Text.WordWrap
        font.pixelSize: 14
        color: Theme.snackbarText
    }
    TapHandler { onTapped: control.opacity = 0 }
    Timer {
        id: timer
        interval: 5000
        onTriggered: control.opacity = 0
    }
}
