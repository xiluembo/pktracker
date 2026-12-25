// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import RailtuneUi

// Title bar of the pages that open on top of the editor.
ToolBar {
    id: bar

    property string title
    signal backRequested()

    Material.background: Theme.surface
    Material.elevation: 0

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: Theme.margin
        spacing: 4

        IconButton {
            text: qsTr("Back")
            glyph: "back"
            onClicked: bar.backRequested()
        }
        Label {
            text: bar.title
            font.pixelSize: Theme.titleSize
            font.weight: Font.DemiBold
            color: Theme.text
            elide: Text.ElideRight
            Layout.fillWidth: true
            Accessible.role: Accessible.Heading
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.outline
    }
}
