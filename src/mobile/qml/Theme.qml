// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton
import QtQuick

// Colors and sizes shared by the whole interface.
QtObject {
    readonly property bool dark: Application.styleHints.colorScheme === Qt.ColorScheme.Dark

    readonly property color background: dark ? "#15161b" : "#f5f5f8"
    readonly property color surface: dark ? "#1f2027" : "#ffffff"
    readonly property color surfaceVariant: dark ? "#2c2e38" : "#ebecf2"
    readonly property color outline: dark ? "#3c3e4a" : "#d8d9e1"
    readonly property color text: dark ? "#e6e6ee" : "#1b1c22"
    readonly property color textMuted: dark ? "#abadba" : "#5a5c69"
    readonly property color primary: dark ? "#b4c0ff" : "#3f51b5"
    readonly property color primaryText: dark ? "#17246b" : "#ffffff"
    readonly property color primaryContainer: dark ? "#323d7a" : "#dfe3ff"
    readonly property color primaryContainerText: dark ? "#dfe3ff" : "#1a2569"
    readonly property color danger: dark ? "#ffb4ab" : "#b3261e"
    readonly property color success: dark ? "#81c784" : "#2e7d32"
    readonly property color warningContainer: dark ? "#4d3a08" : "#ffefc9"
    readonly property color warningText: dark ? "#ffdf9b" : "#533d00"
    readonly property color scrim: "#99000000"
    readonly property color snackbar: dark ? "#e6e6ee" : "#2f3038"
    readonly property color snackbarText: dark ? "#1f2027" : "#f3f3f8"

    readonly property int touch: 48        // smallest touch target
    readonly property int radius: 16
    readonly property int margin: 16
    readonly property int gap: 12
    readonly property int maxContentWidth: 560 // forms on wide windows

    readonly property int titleSize: 20
    readonly property int bodySize: 15
    readonly property int smallSize: 13
    readonly property int captionSize: 11

    readonly property int quick: 120
}
