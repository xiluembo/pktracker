// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton
import QtQuick

// Icon shapes on a 24 x 24 grid. Drawn as vectors, so they do not depend on
// the fonts of the platform (the browser build has no symbol font).
QtObject {
    readonly property var outlined: ({
        back: "M19 12H5M11 6L5 12L11 18",
        next: "M9 6L15 12L9 18",
        up: "M6 15L12 9L18 15",
        down: "M6 9L12 15L18 9",
        close: "M6 6L18 18M18 6L6 18",
        add: "M12 5V19M5 12H19",
        check: "M5 12.5L10 17.5L19 7",
        undo: "M8 5L4 9L8 13M4 9H14A5.5 5.5 0 0 1 14 20H10",
        redo: "M16 5L20 9L16 13M20 9H10A5.5 5.5 0 0 0 10 20H14",
        rotate: "M20 12A8 8 0 1 1 17.7 6.3L20 8.5M20 3.5V8.5H15",
        copy: "M9 8H19A1 1 0 0 1 20 9V19A1 1 0 0 1 19 20H9A1 1 0 0 1 8 19V9A1 1 0 0 1 9 8M4 16V5A1 1 0 0 1 5 4H16",
        cut: "M8 15.8L17 4M16 15.8L7 4M3.8 18A2.6 2.6 0 1 0 9 18A2.6 2.6 0 1 0 3.8 18M15 18A2.6 2.6 0 1 0 20.2 18A2.6 2.6 0 1 0 15 18",
        paste: "M9 5H6A1 1 0 0 0 5 6V20A1 1 0 0 0 6 21H18A1 1 0 0 0 19 20V6A1 1 0 0 0 18 5H15M9 3H15V7H9V3M12 11V17M9 14H15",
        remove: "M4 7H20M9 7V4H15V7M6 7L7 20H17L18 7M10 11V16M14 11V16",
        select: "M5 4L19 10.5L13 12.8L10.5 19L5 4",
        area: "M4 8V5A1 1 0 0 1 5 4H8M11 4H13M16 4H19A1 1 0 0 1 20 5V8M20 11V13M20 16V19A1 1 0 0 1 19 20H16M13 20H11M8 20H5A1 1 0 0 1 4 19V16M4 13V11",
        fit: "M4 9V5A1 1 0 0 1 5 4H9M15 4H19A1 1 0 0 1 20 5V9M20 15V19A1 1 0 0 1 19 20H15M9 20H5A1 1 0 0 1 4 19V15",
        settings: "M4 7H12.5M17.5 7H20M4 17H6.5M11.5 17H20M12.5 7A2.5 2.5 0 1 0 17.5 7A2.5 2.5 0 1 0 12.5 7M6.5 17A2.5 2.5 0 1 0 11.5 17A2.5 2.5 0 1 0 6.5 17",
        open: "M3 18V6A1 1 0 0 1 4 5H9L11 8H20A1 1 0 0 1 21 9V18A1 1 0 0 1 20 19H4A1 1 0 0 1 3 18",
        save: "M12 4V15M7 10.5L12 15.5L17 10.5M4 20H20",
        share: "M8.2 10.8L15.8 6.7M8.2 13.2L15.8 17.3M3.5 12A2.5 2.5 0 1 0 8.5 12A2.5 2.5 0 1 0 3.5 12M15.5 5.5A2.5 2.5 0 1 0 20.5 5.5A2.5 2.5 0 1 0 15.5 5.5M15.5 18.5A2.5 2.5 0 1 0 20.5 18.5A2.5 2.5 0 1 0 15.5 18.5",
        music: "M9 18V5L20 3V16M4 18A2.5 2.5 0 1 0 9 18A2.5 2.5 0 1 0 4 18M15 16A2.5 2.5 0 1 0 20 16A2.5 2.5 0 1 0 15 16",
        build: "M4 12.5L6.5 15L11 9.5M4 5H20M14 12H20M14 19H20M4 19H10",
        inventory: "M5 9H19V19A1 1 0 0 1 18 20H6A1 1 0 0 1 5 19V9M4 5H20V9H4V5M10 13H14",
        locate: "M12 2.5V6M12 18V21.5M2.5 12H6M18 12H21.5M6 12A6 6 0 1 0 18 12A6 6 0 1 0 6 12M11 12A1 1 0 1 0 13 12A1 1 0 1 0 11 12",
        info: "M3.5 12A8.5 8.5 0 1 0 20.5 12A8.5 8.5 0 1 0 3.5 12M12 11V16.5M12 7.5V8",
        code: "M8 7L3 12L8 17M16 7L21 12L16 17",
        warning: "M12 4L2.5 20H21.5L12 4M12 10V14.5M12 17V17.4"
    })
    readonly property var filled: ({
        north: "M12 3L19 20L12 16L5 20L12 3",
        play: "M7.5 4.6V19.4A0.8 0.8 0 0 0 8.7 20L20 12.7A0.8 0.8 0 0 0 20 11.3L8.7 4A0.8 0.8 0 0 0 7.5 4.6",
        pause: "M6 5H10.2V19H6V5M13.8 5H18V19H13.8V5",
        stop: "M7 6H17A1 1 0 0 1 18 7V17A1 1 0 0 1 17 18H7A1 1 0 0 1 6 17V7A1 1 0 0 1 7 6",
        more: "M10.2 5A1.8 1.8 0 1 0 13.8 5A1.8 1.8 0 1 0 10.2 5M10.2 12A1.8 1.8 0 1 0 13.8 12A1.8 1.8 0 1 0 10.2 12M10.2 19A1.8 1.8 0 1 0 13.8 19A1.8 1.8 0 1 0 10.2 19"
    })
}
