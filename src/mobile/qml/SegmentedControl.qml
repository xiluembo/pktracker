// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// One choice among a few, all visible at once.
Rectangle {
    id: control

    property var model: []
    property int currentIndex: 0
    signal activated(int index)

    implicitHeight: Theme.touch
    implicitWidth: row.implicitWidth + 8
    radius: 12
    color: Theme.surfaceVariant
    opacity: enabled ? 1 : 0.5

    RowLayout {
        id: row
        anchors.fill: parent
        spacing: 0

        Repeater {
            model: control.model
            AbstractButton {
                id: segment
                required property int index
                required property string modelData
                readonly property bool current: index === control.currentIndex

                text: modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.minimumWidth: label.implicitWidth
                focusPolicy: Qt.TabFocus
                Accessible.role: Accessible.RadioButton
                Accessible.name: text
                Accessible.checkable: true
                Accessible.checked: current
                onClicked: control.activated(index)

                contentItem: Label {
                    id: label
                    text: segment.text
                    leftPadding: 4
                    rightPadding: 4
                    font.pixelSize: Theme.smallSize
                    font.weight: segment.current ? Font.DemiBold : Font.Normal
                    color: segment.current ? Theme.primaryContainerText : Theme.textMuted
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Item {
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 4
                        radius: 9
                        color: Theme.primaryContainer
                        opacity: segment.current ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: Theme.quick } }
                    }
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 4
                        radius: 9
                        color: "transparent"
                        border.width: segment.visualFocus ? 2 : 0
                        border.color: Theme.primary
                    }
                }
            }
        }
    }
}
