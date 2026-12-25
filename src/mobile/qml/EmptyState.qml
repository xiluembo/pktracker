// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// First steps, shown while the map is empty.
FloatingPanel {
    id: card

    signal midiRequested()
    signal openRequested()

    implicitHeight: column.implicitHeight + 2 * Theme.margin

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.margin
        spacing: 8

        Row {
            spacing: 4
            Layout.alignment: Qt.AlignHCenter
            Repeater {
                model: [0, 2, 10, 11, 12]
                ItemIcon {
                    required property int modelData
                    width: 32
                    height: 32
                    kind: modelData
                    darkMode: Theme.dark
                }
            }
        }
        Label {
            text: qsTr("Build your first track")
            font.pixelSize: 18
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            Layout.topMargin: 4
        }
        Label {
            text: qsTr("Pick an item below and tap the map to place it, or start from a file.")
            font.pixelSize: 14
            color: Theme.textMuted
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        PrimaryButton {
            text: qsTr("Import a MIDI song")
            Layout.fillWidth: true
            Layout.topMargin: 4
            onClicked: card.midiRequested()
        }
        Button {
            text: qsTr("Open a saved layout")
            flat: true
            highlighted: true
            Layout.fillWidth: true
            onClicked: card.openRequested()
        }
    }
}
