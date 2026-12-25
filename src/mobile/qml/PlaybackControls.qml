// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

Column {
    spacing: Theme.gap

    FloatingPanel {
        anchors.horizontalCenter: parent.horizontalCenter
        implicitWidth: Theme.touch
        implicitHeight: Theme.touch
        radius: width / 2
        visible: plannerSession.playing || plannerSession.paused

        IconButton {
            text: qsTr("Stop")
            glyph: "stop"
            onClicked: plannerSession.stop()
        }
    }

    // Always enabled: when the track cannot be played, a tap tells why.
    FloatingPanel {
        implicitWidth: 60
        implicitHeight: 60
        radius: 20
        color: Theme.primary
        border.width: 0

        IconButton {
            anchors.fill: parent
            radius: parent.radius
            iconSize: 30
            text: plannerSession.playing ? qsTr("Pause") : qsTr("Play")
            glyph: plannerSession.playing ? "pause" : "play"
            foreground: Theme.primaryText
            ToolTip.visible: false // it would cover the stop button
            onClicked: plannerSession.playing ? plannerSession.pause() : plannerSession.play()
        }
    }
}
