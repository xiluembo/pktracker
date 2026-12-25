#!/usr/bin/env bash
# Copyright (C) 2026 Push X! <pushx.br@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage: build-site.sh <wasm-build-dir> <site-dir>
# Assembles the static site: a landing page plus one directory per interface.
set -euo pipefail

build=$1
site=$2
web=$(dirname "$0")

mkdir -p "$site"
cp "$web/index.html" "$web/coi-sw.js" "$site/"
cp "$web/../icons/io.github.xiluembo.Railtune.svg" "$site/icon.svg"
touch "$site/.nojekyll"

add_app() {
    local dir="$site/$1" target=$2
    mkdir -p "$dir"
    cp "$build/$target.js" "$build/$target.wasm" "$build/qtloader.js" "$dir/"
    # Qt's generated page, plus the icon and the cross-origin isolation script,
    # with the app's logo and name instead of Qt's on the loading screen.
    sed -e 's|<img src="qtlogo.svg" width="320" height="200"|<img src="../icon.svg" alt="" width="160" height="160"|' \
        -e "s|<strong>Qt for WebAssembly: $target</strong>|<strong>Railtune</strong>|" \
        -e 's|</head>|<link rel="icon" type="image/svg+xml" href="../icon.svg">\n<script src="../coi-sw.js"></script>\n</head>|' \
        "$build/$target.html" > "$dir/index.html"
    grep -q coi-sw.js "$dir/index.html"
    grep -q '<img src="../icon.svg"' "$dir/index.html"
    grep -q '<strong>Railtune</strong>' "$dir/index.html"
}

add_app desktop Railtune
add_app mobile RailtuneMobile
