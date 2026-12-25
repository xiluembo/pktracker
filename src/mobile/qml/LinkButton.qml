// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

// Row of a card that opens something else.
AbstractButton {
    id: control

    property string description

    implicitHeight: Math.max(Theme.touch, column.implicitHeight + 16)
    // The highlight sticks out, so that the text lines up with the card.
    leftInset: -8
    rightInset: -8
    focusPolicy: Qt.TabFocus
    Accessible.name: text
    Accessible.description: description

    contentItem: Item {
        Column {
            id: column
            anchors.left: parent.left
            anchors.right: arrow.left
            anchors.rightMargin: Theme.gap
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Label {
                width: parent.width
                text: control.text
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }
            Label {
                width: parent.width
                visible: text !== ""
                text: control.description
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.Wrap
            }
        }
        AppIcon {
            id: arrow
            name: "next"
            size: 20
            color: Theme.textMuted
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    background: Rectangle {
        radius: 8
        color: Theme.text
        opacity: control.pressed ? 0.16 : control.hovered || control.visualFocus ? 0.07 : 0
    }
}
