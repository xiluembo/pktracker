// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import RailtuneUi

Dialog {
    id: dialog

    property string message
    property string acceptText
    property string rejectText
    property bool destructive: false

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 312 // fits the narrowest phones; depending on the parent causes a binding loop
    modal: true
    focus: true
    Overlay.modal: Rectangle { color: Theme.scrim }

    // The default header cuts long titles short.
    header: Label {
        text: dialog.title
        wrapMode: Text.WordWrap
        padding: 24
        bottomPadding: 0
        font.pixelSize: Theme.titleSize
        font.weight: Font.DemiBold
    }

    contentItem: Label {
        text: dialog.message
        wrapMode: Text.WordWrap
        color: Theme.textMuted
        font.pixelSize: Theme.bodySize
    }

    footer: DialogButtonBox {
        Button {
            visible: dialog.rejectText !== ""
            flat: true
            text: dialog.rejectText
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        Button {
            flat: true
            text: dialog.acceptText
            Material.foreground: dialog.destructive ? Theme.danger : Theme.primary
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
}
