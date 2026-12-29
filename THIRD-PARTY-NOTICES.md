# Third-party notices

Railtune is Copyright (C) 2026 Push X! <pushx.br@gmail.com> and licensed under
the GNU General Public License, version 3 or later: see [LICENSE](LICENSE).

The packages of the app also contain the software below, under its own
licenses. The same information and all the license texts are available in the
app, in the menu entry "Third-party software".

| Software | License | Present in | License text |
|---|---|---|---|
| [Qt](https://www.qt.io/) | LGPL-3.0-only | Desktop, Android | [LGPL-3.0](licenses/LGPL-3.0.txt), [GPL-3.0](LICENSE) |
| Qt, including the browser platform plugin | GPL-3.0-only | Web | [GPL-3.0](LICENSE) |
| Third-party code included in Qt | Several | All | [qt-third-party.txt](licenses/qt-third-party.txt) |
| [midifile](https://github.com/craigsapp/midifile) | BSD-2-Clause | All | [midifile.txt](licenses/midifile.txt) |
| [QR Code generator library](https://github.com/nayuki/QR-Code-generator) | MIT | Web | [qr-code-generator.txt](licenses/qr-code-generator.txt) |
| [FFmpeg](https://ffmpeg.org/) | LGPL-2.1-or-later | Desktop, Android | [LGPL-2.1](licenses/LGPL-2.1.txt) |
| [AndroidX Core](https://developer.android.com/jetpack/androidx) and its dependencies | Apache-2.0 | Android | [Apache-2.0](licenses/Apache-2.0.txt) |
| [Emscripten](https://github.com/emscripten-core/emscripten) | MIT OR NCSA | Web | [emscripten.txt](licenses/emscripten.txt) |
| [musl](https://musl.libc.org/) | MIT | Web | [emscripten.txt](licenses/emscripten.txt) |
| [LLVM libc++](https://libcxx.llvm.org/) | Apache-2.0 WITH LLVM-exception | Web, Android, Windows (LLVM-MinGW) | [libcxx.txt](licenses/libcxx.txt) |

The source code of Qt, including its copy of the third-party code, is at
<https://download.qt.io/official_releases/qt/>. The versions of Qt and
Emscripten are set in [ci.yml](.github/workflows/ci.yml), and the one of
midifile and the QR Code generator library in [CMakeLists.txt](CMakeLists.txt).

The Linux packages also carry libraries of the system they were built on. Their
copyright files are in `usr/share/doc` (AppImage) and `/app/share/doc` (Flatpak).

## Updating

After changing the version of Qt, regenerate `licenses/qt-third-party.txt` with
[generate-qt-notices.py](packaging/licenses/generate-qt-notices.py). When adding
a dependency, list it here and in `AboutInfo::components()`.

## Trademarks

Railtune is an unofficial, fan-made tool. It is not affiliated with or endorsed
by Nintendo, The Pokémon Company or any other rights holder. Pokémon and Pokopia
are trademarks of their respective owners. The license of Railtune does not cover
them.
