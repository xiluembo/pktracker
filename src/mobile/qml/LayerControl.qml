// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

// Moves between layers; the number opens the menu that adds one.
FloatingPanel {
    implicitWidth: Theme.touch
    implicitHeight: column.implicitHeight

    Column {
        id: column
        width: parent.width

        IconButton {
            text: qsTr("Next layer")
            glyph: "up"
            enabled: plannerSession.currentLayer < plannerSession.maxLayer
            onClicked: plannerSession.currentLayer = plannerSession.currentLayer + 1
        }
        AbstractButton {
            id: number
            width: Theme.touch
            height: Theme.touch
            text: qsTr("Layer %1 of %2. Add a layer").arg(plannerSession.currentLayer).arg(plannerSession.maxLayer)
            Accessible.name: text
            focusPolicy: Qt.TabFocus
            onClicked: menu.open()
            contentItem: Item {
                Column {
                    anchors.centerIn: parent
                    Label {
                        text: qsTr("Layer")
                        font.pixelSize: 10
                        color: Theme.textMuted
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    Label {
                        text: qsTr("%1/%2", "current layer / last layer").arg(plannerSession.currentLayer).arg(plannerSession.maxLayer)
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.DemiBold
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }
            }
            background: Rectangle {
                anchors.fill: parent
                anchors.margins: 3
                radius: 10
                color: Theme.surfaceVariant
                border.width: number.visualFocus ? 2 : 0
                border.color: Theme.primary
            }

            Menu {
                id: menu
                x: -width - 8
                AppMenuItem {
                    text: qsTr("Add layer above")
                    glyph: "up"
                    enabled: !plannerSession.playing && !plannerSession.buildMode
                    onTriggered: plannerSession.addTopLayer()
                }
                AppMenuItem {
                    text: qsTr("Add layer below")
                    glyph: "down"
                    enabled: !plannerSession.playing && !plannerSession.buildMode
                    onTriggered: plannerSession.addBottomLayer()
                }
            }
        }
        IconButton {
            text: qsTr("Previous layer")
            glyph: "down"
            enabled: plannerSession.currentLayer > 0
            onClicked: plannerSession.currentLayer = plannerSession.currentLayer - 1
        }
    }
}
