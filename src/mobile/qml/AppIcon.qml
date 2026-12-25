// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Shapes
import RailtuneUi

Item {
    id: control

    property string name
    property color color: Theme.text
    property real size: 24
    readonly property bool solid: Icons.filled[name] !== undefined

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 24
        height: 24
        anchors.centerIn: parent
        scale: control.size / 24
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: control.solid ? "transparent" : control.color
            strokeWidth: control.solid ? -1 : 1.9
            fillColor: control.solid ? control.color : "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: Icons.filled[control.name] ?? Icons.outlined[control.name] ?? "" }
        }
    }
}
