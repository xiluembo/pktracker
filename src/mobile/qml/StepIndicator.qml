// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Named steps of a wizard. Earlier steps can be tapped to go back.
RowLayout {
    id: control

    property var steps: []
    property int currentIndex: 0
    signal chosen(int index)

    spacing: 4

    Repeater {
        model: control.steps
        AbstractButton {
            id: step
            required property int index
            required property string modelData
            readonly property bool done: index < control.currentIndex
            readonly property bool current: index === control.currentIndex

            text: modelData
            enabled: done
            implicitHeight: 52
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            focusPolicy: Qt.TabFocus
            Accessible.name: qsTr("Step %1 of %2: %3").arg(index + 1).arg(control.steps.length).arg(modelData)
            onClicked: control.chosen(index)

            contentItem: Item {
                Rectangle {
                    y: 8
                    width: parent.width
                    height: 4
                    radius: 2
                    color: step.done || step.current ? Theme.primary : Theme.outline
                    Behavior on color { ColorAnimation { duration: 200 } }
                }
                Row {
                    y: 20
                    spacing: 4
                    anchors.horizontalCenter: parent.horizontalCenter
                    AppIcon {
                        visible: step.done
                        name: "check"
                        size: 14
                        color: Theme.primary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Label {
                        text: step.modelData
                        font.pixelSize: Theme.smallSize
                        font.weight: step.current ? Font.DemiBold : Font.Normal
                        color: step.current ? Theme.text : Theme.textMuted
                    }
                }
            }
            background: Rectangle {
                radius: 8
                color: "transparent"
                border.width: step.visualFocus ? 2 : 0
                border.color: Theme.primary
            }
        }
    }
}
