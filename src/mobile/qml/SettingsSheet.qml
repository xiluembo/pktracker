// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import RailtuneUi

Drawer {
    id: sheet

    readonly property var directions: [qsTr("North"), qsTr("East"), qsTr("South"), qsTr("West")]

    edge: Qt.BottomEdge
    width: Math.min(parent.width, Theme.maxContentWidth)
    x: (parent.width - width) / 2
    height: Math.min(parent.height * 0.9, implicitHeight)
    dragMargin: 0
    focus: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    Material.background: Theme.surface

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        implicitHeight: form.implicitHeight + form.y + Theme.margin

        ColumnLayout {
            id: form
            x: Theme.margin
            width: scroll.availableWidth - 2 * Theme.margin
            spacing: Theme.margin

            Rectangle {
                implicitWidth: 36
                implicitHeight: 4
                radius: 2
                color: Theme.outline
                Layout.alignment: Qt.AlignHCenter
            }
            RowLayout {
                Label {
                    text: qsTr("Settings")
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                    Accessible.role: Accessible.Heading
                }
                IconButton {
                    text: qsTr("Close")
                    glyph: "close"
                    onClicked: sheet.close()
                }
            }

            SettingRow {
                label: qsTr("Speed (ms/tile)")
                description: qsTr("About %1 tiles per second.").arg(Number(1000 / plannerSession.msPerTile).toLocaleString(Qt.locale(), "f", 1))
                SpinBox {
                    from: 1
                    to: 5000
                    stepSize: 10
                    editable: true
                    value: plannerSession.msPerTile
                    onValueModified: plannerSession.msPerTile = value
                    Layout.preferredWidth: 160
                    Accessible.name: qsTr("Speed (ms/tile)")
                }
            }
            SettingRow {
                label: qsTr("Initial direction")
                description: qsTr("Where the handcar heads when playback starts.")
                stacked: true
                SegmentedControl {
                    model: sheet.directions
                    currentIndex: plannerSession.initialDirection
                    enabled: !plannerSession.playing
                    onActivated: (index) => plannerSession.initialDirection = index
                    Layout.fillWidth: true
                }
            }
            SettingRow {
                label: qsTr("Map north")
                description: qsTr("Music mats turn along, so they keep their notes.")
                stacked: true
                SegmentedControl {
                    model: sheet.directions
                    currentIndex: plannerSession.mapNorth
                    enabled: !plannerSession.playing && !plannerSession.buildMode
                    onActivated: (index) => plannerSession.mapNorth = index
                    Layout.fillWidth: true
                }
            }
            SettingRow {
                label: qsTr("Trigger counts")
                description: qsTr("Shows on each sound item how many lasers play it.")
                Switch {
                    checked: plannerSession.triggerOverlayVisible
                    onToggled: plannerSession.triggerOverlayVisible = checked
                    Accessible.name: qsTr("Trigger counts")
                }
            }
        }
    }
}
