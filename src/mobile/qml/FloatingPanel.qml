// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import RailtuneUi

// Raised surface for controls that float over the map.
Rectangle {
    color: Theme.surface
    radius: Theme.radius
    border.width: 1
    border.color: Theme.outline

    // The map must not react to touches on the panel.
    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds }
    DragHandler { target: null }

    Rectangle {
        z: -1
        anchors.fill: parent
        anchors.margins: -1
        anchors.topMargin: 1
        anchors.bottomMargin: -3
        radius: parent.radius + 1
        color: Qt.rgba(0, 0, 0, Theme.dark ? 0.35 : 0.09)
    }
}
