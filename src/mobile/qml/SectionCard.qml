// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Titled group of settings.
Rectangle {
    id: card

    property string title
    default property alias content: column.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 2 * Theme.margin
    radius: Theme.radius
    color: Theme.surface
    border.width: 1
    border.color: Theme.outline

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.margin
        spacing: Theme.gap

        Label {
            visible: card.title !== ""
            text: card.title
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            color: Theme.primary
            Accessible.role: Accessible.Heading
        }
    }
}
