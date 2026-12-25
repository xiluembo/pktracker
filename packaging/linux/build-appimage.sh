#!/usr/bin/env bash
# Copyright (C) 2026 Push X! <pushx.br@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage: build-appimage.sh <install-prefix> <linuxdeploy-dir> <output-dir>
# Builds one AppImage for the desktop UI and another for the mobile UI.
set -euo pipefail

prefix=$(realpath "$1")
tools=$(realpath "$2")
mkdir -p "$3"
out=$(realpath "$3")
root=$(realpath "$(dirname "$0")/../..")
id=io.github.xiluembo.Railtune

export QMAKE="${QMAKE:-$(command -v qmake)}"
export LD_LIBRARY_PATH="$("$QMAKE" -query QT_INSTALL_LIBS)${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export EXTRA_PLATFORM_PLUGINS="libqwayland.so;libqoffscreen.so"
export APPIMAGE_EXTRACT_AND_RUN=1
export PATH="$tools:$PATH"

build() {
    local suffix=$1 label=$2 main=$3
    shift 3
    local appdir="$out/AppDir$suffix"
    local args=()
    for bin in "$main" "$@"; do
        args+=(--executable "$prefix/bin/$bin")
    done
    (
        cd "$out"
        LDAI_OUTPUT="Railtune-$label-x86_64.AppImage" \
        "$tools/linuxdeploy-x86_64.AppImage" \
            --appdir "$appdir" \
            "${args[@]}" \
            --desktop-file "$root/packaging/linux/$id$suffix.desktop" \
            --icon-file "$root/packaging/icons/hicolor/256x256/apps/$id.png" \
            --plugin qt \
            --output appimage
    )
}

build "" Desktop Railtune
QML_SOURCES_PATHS="$root/src/mobile/qml" build .Mobile Mobile RailtuneMobile
