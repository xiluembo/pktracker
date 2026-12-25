#!/usr/bin/env python3
# Copyright (C) 2026 Push X! <pushx.br@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later
"""Regenerates licenses/qt-third-party.txt. Run it when QT_VERSION changes.

Usage: generate-qt-notices.py <qtattributionsscanner> <qt-source-dir>...

The scanner ships with Qt (libexec/). The source directories are the extracted
qtbase, qtdeclarative and qtmultimedia packages from
https://download.qt.io/official_releases/qt/.
"""
import json
import pathlib
import subprocess
import sys

# Modules the apps link to or load as plugins. Wayland client code is documented
# under the compositor module.
MODULES = {
    "qtcore", "qtdbus", "qtgui", "qtmultimedia", "qtnetwork", "qtqml", "qtquick",
    "qtquickcontrols", "qtsql", "qtsvg", "qtwaylandcompositor", "qtwidgets",
}
OUTPUT = pathlib.Path(__file__).resolve().parents[2] / "licenses" / "qt-third-party.txt"


def read(path):
    text = pathlib.Path(path).read_text(encoding="utf-8", errors="replace")
    return "\n".join(line.rstrip() for line in text.replace("\f", "").splitlines()).strip("\n")


def scan(scanner, source):
    result = subprocess.run([scanner, "--output-format", "json", source],
                            check=True, stdout=subprocess.PIPE)
    return json.loads(result.stdout)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    scanner, sources = sys.argv[1], sys.argv[2:]
    parts = [part for source in sources for part in scan(scanner, source)
             if "libs" in part["QtParts"] and part["QDocModule"] in MODULES]
    parts.sort(key=lambda part: part["Name"].lower())

    # Components sharing the exact same license text are listed together.
    texts = {}
    entries = []
    for part in parts:
        title = " ".join(filter(None, [part["Name"], part.get("Version")]))
        copyright_text = part.get("Copyright") or (
            read(part["CopyrightFile"]) if part.get("CopyrightFile") else "")
        lines = [title, "License: " + part["LicenseId"]]
        if part.get("Homepage"):
            lines.append(part["Homepage"])
        lines += [line.strip() for line in copyright_text.splitlines() if line.strip()]
        entries.append("\n".join(lines))
        for path in part.get("LicenseFiles") or [part["LicenseFile"]]:
            texts.setdefault(read(path), []).append(title)

    rule = "=" * 72
    output = [
        "Third-party code included in Qt",
        "",
        "The Qt libraries used by Railtune contain the components below. Some of them",
        "are only present on certain platforms. The license texts follow the list.",
        "",
        rule,
        "",
        "\n\n".join(entries),
    ]
    for text, names in texts.items():
        output += ["", rule, "License text for:", *("- " + name for name in names), rule, "", text]
    OUTPUT.write_text("\n".join(output) + "\n", encoding="utf-8", newline="\n")
    print(f"{OUTPUT}: {len(parts)} components, {len(texts)} license texts")


if __name__ == "__main__":
    main()
