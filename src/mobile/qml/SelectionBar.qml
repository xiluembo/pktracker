// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import RailtuneUi

// What can be done with the selected items or with what was copied.
FloatingPanel {
    id: bar

    readonly property bool wanted: !plannerSession.playing && !plannerSession.buildMode
                                   && (plannerSession.hasSelection || plannerSession.hasClipboard)

    implicitWidth: row.implicitWidth + 8
    implicitHeight: Theme.touch + 4
    radius: height / 2
    visible: opacity > 0
    enabled: wanted
    opacity: wanted ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.quick } }

    Row {
        id: row
        anchors.centerIn: parent

        // First, so that it stays in place when a paste changes the selection.
        IconButton {
            text: qsTr("Paste")
            glyph: "paste"
            visible: plannerSession.hasClipboard
            onClicked: plannerSession.pasteClipboard()
        }
        IconButton {
            text: qsTr("Rotate")
            glyph: "rotate"
            visible: plannerSession.hasSelection
            onClicked: plannerSession.rotateSelected()
        }
        IconButton {
            text: qsTr("Copy")
            glyph: "copy"
            visible: plannerSession.hasSelection
            onClicked: plannerSession.copySelection()
        }
        IconButton {
            text: qsTr("Cut")
            glyph: "cut"
            visible: plannerSession.hasSelection
            onClicked: plannerSession.cutSelection()
        }
        IconButton {
            text: qsTr("Delete")
            glyph: "remove"
            foreground: Theme.danger
            visible: plannerSession.hasSelection
            onClicked: plannerSession.deleteSelected()
        }
    }
}
