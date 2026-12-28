// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Takes the place of the palette in build mode: how much is in place, and what
// comes next.
RowLayout {
    id: bar

    property bool areaMode: false
    signal areaToggled()
    signal materialsRequested()

    readonly property int built: plannerSession.builtInLayer
    readonly property int total: plannerSession.itemsInLayer

    spacing: 4

    ColumnLayout {
        spacing: 5
        Layout.fillWidth: true
        Layout.leftMargin: Theme.margin - 4
        Layout.rightMargin: 4

        Label {
            objectName: "layerProgressLabel"
            text: qsTr("Layer %1: %2 of %3").arg(plannerSession.currentLayer).arg(bar.built).arg(bar.total)
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Rectangle {
            implicitHeight: 6
            radius: 3
            color: Theme.surfaceVariant
            Layout.fillWidth: true
            Rectangle {
                width: bar.total > 0 ? parent.width * bar.built / bar.total : 0
                height: parent.height
                radius: parent.radius
                color: Theme.success
                Behavior on width { NumberAnimation { duration: Theme.quick } }
            }
        }
        Label {
            text: qsTr("Whole map: %1 of %2").arg(plannerSession.builtInMap).arg(plannerSession.itemsInMap)
            font.pixelSize: Theme.smallSize
            color: Theme.textMuted
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
    IconButton {
        objectName: "areaButton"
        text: qsTr("Mark an area")
        glyph: "area"
        checkable: true
        checked: bar.areaMode
        fill: bar.areaMode ? Theme.primaryContainer : "transparent"
        foreground: bar.areaMode ? Theme.primaryContainerText : Theme.text
        onClicked: bar.areaToggled()
    }
    IconButton {
        objectName: "nextMissingButton"
        text: qsTr("Next missing item")
        glyph: "locate"
        enabled: plannerSession.builtInMap < plannerSession.itemsInMap
        onClicked: plannerSession.showNextMissingItem()
    }
    IconButton {
        objectName: "materialsButton"
        text: qsTr("Inventory and materials")
        glyph: "inventory"
        onClicked: bar.materialsRequested()
    }
    IconButton {
        objectName: "leaveBuildButton"
        text: qsTr("Leave build mode")
        glyph: "close"
        Layout.rightMargin: 4
        onClicked: plannerSession.buildMode = false
    }
}
