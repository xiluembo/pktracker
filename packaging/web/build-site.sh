#!/usr/bin/env bash
# Usage: build-site.sh <wasm-build-dir> <site-dir>
# Assembles the static site: a landing page plus one directory per interface.
set -euo pipefail

build=$1
site=$2
web=$(dirname "$0")

mkdir -p "$site"
cp "$web/index.html" "$web/coi-sw.js" "$site/"
cp "$web/../icons/io.github.xiluembo.PokopiaTrackPlanner.svg" "$site/icon.svg"
touch "$site/.nojekyll"

add_app() {
    local dir="$site/$1" target=$2
    mkdir -p "$dir"
    cp "$build/$target.js" "$build/$target.wasm" "$build/qtloader.js" "$build/qtlogo.svg" "$dir/"
    # Qt's generated page, plus the icon and the cross-origin isolation script.
    sed 's|</head>|<link rel="icon" type="image/svg+xml" href="../icon.svg">\n<script src="../coi-sw.js"></script>\n</head>|' \
        "$build/$target.html" > "$dir/index.html"
    grep -q coi-sw.js "$dir/index.html"
}

add_app desktop PokopiaTrackPlanner
add_app mobile PokopiaTrackPlannerMobile
