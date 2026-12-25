// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

// The main action of a screen.
Button {
    id: control

    highlighted: true
    contentItem: Label {
        text: control.text
        font: control.font
        // The style always uses white, unreadable on the light accent of the dark theme.
        color: control.enabled ? Theme.primaryText : Theme.textMuted
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
