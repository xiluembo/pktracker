<p align="center">
  <img src="packaging/icons/io.github.xiluembo.Railtune.svg" alt="" width="128" height="128">
</p>

<h1 align="center">Railtune</h1>

<p align="center">
  Plan music tracks for the game Pokémon Pokopia: lay out the rails, listen to the result,
  or turn a MIDI file into a track.
</p>

<p align="center">
  <a href="https://github.com/xiluembo/pktracker/actions/workflows/ci.yml"><img src="https://github.com/xiluembo/pktracker/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI status"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue" alt="License: GPL-3.0-or-later"></a>
</p>

<p align="center">
  <strong><a href="https://xiluembo.github.io/pktracker/">Open Railtune in the browser</a></strong>
</p>

![Desktop interface with a looping track, lasers, music mats and percussion](docs/images/desktop.png)

In the game, a handcar runs along a railway and crosses laser sensors, which play the music mats and
percussion around them. Railtune lets you design that machine on a grid and hear it before you build it.

> Railtune is an unofficial, fan-made tool. It is not affiliated with or endorsed by Nintendo, The
> Pokémon Company or any other rights holder.

## Contents

- [Features](#features)
- [Getting Railtune](#getting-railtune)
- [Your first track](#your-first-track)
- [How a track works](#how-a-track-works)
- [Importing MIDI](#importing-midi)
- [Building the track in the game](#building-the-track-in-the-game)
- [Controls](#controls)
- [Sharing a map](#sharing-a-map)
- [Layout files](#layout-files)
- [Building from source](#building-from-source)
- [Development](#development)
- [License](#license)

## Features

- **Grid editor** with rails, a handcar, laser sensors, pinwheels, eight music mats, the Big drum and
  the Boo-in-the-box, on as many layers as you need.
- **Playback** with sound, following the handcar along the track.
- **MIDI import** that chooses the notes, places every item and checks the result in a simulation.
- **Helpful checks**: T-junctions, a handcar with nowhere to go, and lasers hit head-on, which may fire
  in a different order in the game.
- **Item counts** in the palette, so you know what to gather, and an overlay that shows how many lasers
  play each sound item.
- **Build mode** to follow while you place the items in the game: it marks what is done, shows the progress
  and numbers the rows and columns.
- **Inventory and materials**: record what you have, and see what it takes to craft or 3D print the rest.
- **Undo and redo**, copy and paste, and multiple selection.
- **Sharing by link or QR code** in the web version: the link itself carries the map.
- **PNG export** of the map, one image per layer (desktop interface).
- **Two interfaces**, one for desktop and one for touch screens, which share the same layout files.
- **English and Brazilian Portuguese**, chosen from the language of the system.

## Getting Railtune

The [web version](https://xiluembo.github.io/pktracker/) needs no installation and offers both interfaces.
It is updated with every change to `main`.

There are no published releases yet. Every successful [CI run on `main`][ci-main] has packages under
**Artifacts**, which you can download while signed in to GitHub. Each one is a ZIP file:

| System | Artifact | Notes |
|---|---|---|
| Windows (64-bit) | `windows-msvc-installer` | Includes both interfaces. `windows-llvm-mingw-installer` is the same app built with another compiler. |
| macOS (Intel and Apple Silicon) | `macos-dmg` | Not notarized, so macOS asks for confirmation in **System Settings → Privacy & Security**. |
| Linux (x86_64) | `linux-appimage` | One AppImage per interface. Make it executable before running it. |
| Linux (x86_64) | `linux-flatpak` | Includes both interfaces. |
| Android | `android-arm64-v8a-apk` | For most phones. `armeabi-v7a` is for older ones and `x86_64` for emulators. |

[ci-main]: https://github.com/xiluembo/pktracker/actions/workflows/ci.yml?query=branch%3Amain+is%3Asuccess

To run an AppImage:

```bash
chmod +x Railtune-Desktop-x86_64.AppImage
./Railtune-Desktop-x86_64.AppImage
```

To install the Flatpak and run it:

```bash
flatpak install --user Railtune-x86_64.flatpak
```

```bash
flatpak run io.github.xiluembo.Railtune
```

For its mobile interface, use `flatpak run --command=RailtuneMobile io.github.xiluembo.Railtune`.

## Your first track

These steps use the desktop interface.

1. Choose **Railway track** in the palette and click a row of cells to place the rails.
2. Choose **Handcar** and click the first rail.
3. Choose **Laser sensor** and click a cell right next to a rail. Press <kbd>R</kbd> until its arrow
   points at the rail.
4. Choose a **Music mat** and click the cell behind the laser. Press <kbd>R</kbd> to change its note.
5. Set **Initial direction** to the side the handcar should leave to, and press **Play**.

If the track cannot be played yet, Railtune tells you what is missing.

## How a track works

These are the rules that Railtune simulates.

**Rails** connect to the four neighboring cells, also one layer up or down. The handcar goes straight
whenever it can. It stops at the end of an open track and keeps going on a closed loop. Playback does
not allow a rail with exactly three connections (a T-junction).

**Laser sensors** have a beam that covers the two cells in front of them. When the handcar enters the
beam, the laser plays the sound items around it: beside it, and above and below, on its own layer and on
the two adjacent ones. The cell in front of the laser is never played. A laser fires again only after the
handcar has left its beam.

**Pinwheels** extend a laser. A pinwheel next to a laser that fires also sets off every other laser whose
beam reaches that pinwheel, so a single step can play more notes.

**Percussion** items also take up the layer above them, and the Big drum is two cells long.

**Music mats** play a note that depends on the way they face, relative to the map's north:

| Mat | North | West | South | East |
|---|---|---|---|---|
| Low Do | C3 | C#3 | C4 | C#4 |
| Re | D3 | D#3 | D4 | D#4 |
| Mi | E3 | F3 | E4 | F4 |
| Fa | F3 | F#3 | F4 | F#4 |
| Sol | G3 | G#3 | G4 | G#4 |
| La | A3 | A#3 | A4 | A#4 |
| Ti | B3 | C4 | B4 | C5 |
| High Do | C4 | C#4 | C5 | C#5 |

Changing **Map north** turns the mats along with it, so they keep their notes.

## Importing MIDI

Use **File → Import MIDI…** on desktop, or **Import MIDI…** in the menu of the mobile interface. The
result replaces the current map, but only when you apply it. The steps are:

1. **File**: open a `.mid` or `.midi` file.
2. **Tracks**: choose which ones to use and the role of each: melody, accompaniment, bass or percussion.
   On desktop you can also set their priority; the lowest numbers are the last to lose notes.
3. **Sections** (desktop only): use only parts of the song, or let **Unique bars only** leave out the
   repeated ones.
4. **Settings**: Railtune suggests values that suit the song. The main ones are below.
5. **Preview**: check the statistics and the notes that were left out, go back to adjust, or apply.

| Setting | What it does |
|---|---|
| Rhythmic grid | Steps per beat. A finer grid follows fast notes better but makes a longer track. |
| Time per tile | Playback speed. It does not change which notes are used. |
| Transposition | Moves the song by semitones to fit the mats better. |
| Fold octaves | Moves notes outside C3–C#5, the range of the mats, by octaves. |
| Melody and bass only | Keeps the highest and the lowest note of each step. |
| Maximum notes per step | Drops the notes beyond this limit. |
| Percussion | Turns the kick into a Big drum and the snare into a Boo-in-the-box. |
| Geometry | A straight line, a rectangular loop or a zigzag. |
| Pinwheel nesting | How far pinwheels can be chained when a laser runs out of room. 0 forbids them. |

If too many notes are dropped, try fewer tracks, **Melody and bass only**, or more pinwheel nesting.

## Building the track in the game

With the map ready, choose **Edit → Build Mode** on desktop, or **Build mode** in the menu of the mobile
interface. The map cannot be edited while it is on, so nothing moves by accident.

- Click or tap an item after placing it in the game, or drag over several at once. Do it again to take the
  marks away.
- The rulers count columns and rows from the first item of the map, the same way on every layer. A thicker
  line follows every fifth one. A green bar on a number shows how much of that column or row is in place,
  and the whole number turns green when it is complete.
- The progress of the layer and of the whole map is always in sight.
- **Next missing item** shows what to place next, near the last items you marked, and moves on to the next
  layer when one is complete.

### Inventory and materials

**Inventory and Materials**, in the build bar, lists every kind of item on the map. Fill in how many of each
you have in the game, not counting the ones already placed. Marking an item as placed takes it from there, and
taking the mark away, or undoing it, returns it.

For what is still missing, the list below adds up the materials for the whole map, on every layer. Choose
**Craft** or **3D print**:

| Item | Crafting, at a workbench | 3D printing, for each one |
|---|---|---|
| Railway track | 1 Iron ingot, 1 Stone (makes 10) | 1 Pokémetal |
| Handcar | 2 Copper ingots | 2 Pokémetal |
| Laser sensor | 1 Pokémetal, 1 Iron ingot | 2 Rare Pokémetal |
| Pinwheel | 1 Sturdy stick, 1 Vine rope, 1 Wastepaper | 4 Pokémetal |
| Music mat, any note | 1 Pokémetal, 1 Glowing stone | 10 Pokémetal |
| Big drum | 1 Pokémetal, 1 Iron ingot | 10 Pokémetal |
| Boo-in-the-box | No recipe: found in the game | 5 Rare Pokémetal |

These come from guides made by players, such as [Serebii](https://www.serebii.net/pokemonpokopia/crafting.shtml)
and [Game8](https://game8.co/games/Pokemon-Pokopia/archives/582475), so check in the game before gathering a lot.

### Saving your progress

The marks and the inventory are saved in the layout file: **save it before you close Railtune**, and open it again to go on
where you stopped. Moving or rotating an item in the editor takes its mark away, as it has to be placed
again.

## Controls

### Desktop interface

Choose **Select / Preview** in the palette to select and move items instead of placing them.

| Action | Control |
|---|---|
| Place the chosen item | Click |
| Select and hear an item | Click with **Select / Preview** |
| Select an area | Drag from an empty cell |
| Add or remove an item from the selection | <kbd>Ctrl</kbd> + click |
| Select up to a cell | <kbd>Shift</kbd> + click |
| Move the selection | Drag an item |
| Rotate | <kbd>R</kbd> |
| Delete | <kbd>Delete</kbd> |
| Cut, copy, paste | <kbd>Ctrl</kbd> + <kbd>X</kbd>, <kbd>C</kbd>, <kbd>V</kbd> |
| Undo, redo | <kbd>Ctrl</kbd> + <kbd>Z</kbd>, and the system's redo shortcut |
| Open, save | <kbd>Ctrl</kbd> + <kbd>O</kbd>, <kbd>S</kbd> |
| Import MIDI | <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>I</kbd> |
| Turn build mode on or off | <kbd>Ctrl</kbd> + <kbd>B</kbd> |
| Mark items in build mode | Click, or drag over an area |
| Mark up to a cell in build mode | <kbd>Shift</kbd> + click |
| Go to the next missing item in build mode | <kbd>N</kbd> |
| Export the map as PNG | <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>E</kbd> |

On macOS, use <kbd>⌘</kbd> instead of <kbd>Ctrl</kbd>. To paste in a specific place, click an empty cell
with **Select / Preview** first.

### Mobile interface

<img src="docs/images/mobile.png" alt="Mobile interface showing the same track" width="280">

| Action | Gesture |
|---|---|
| Place or select an item | Tap |
| Move an item | Drag it with **Select** |
| Move the map | Drag an empty part of it |
| Zoom | Pinch |
| Select an area | Touch and hold, then drag; or use **Area** |
| Mark items in build mode | Tap, or select an area |

Speed, initial direction, map north and trigger counts are in **Settings**.

## Sharing a map

In the web version, choose **File → Share...** on desktop, or **Share…** in the menu of the mobile interface,
to get a link and a QR code. They open a copy of the map in the browser, in the interface that suits the
device. Your marks and your inventory are left out unless you ask for them, for example to go on building
with your phone in hand.

The whole map is in the link, after the `#`, and is not sent to any server. It is compressed, so an imported
song of thousands of items usually takes 1000 to 3000 characters and still fits in a QR code. Very large maps
may only fit in a link, or need to be sent as a file.

The format is described in [LayoutCodec.h](src/LayoutCodec.h) and [ShareLink.cpp](src/ShareLink.cpp).

## Layout files

Railtune saves layouts as `.pktrack.json` files, plain JSON that both interfaces can open. The desktop
app also opens the file given as its first argument. This complete example plays a single E4:

```json
{
  "format": "pktracks-layout",
  "formatVersion": 1,
  "msPerTile": 200,
  "initialDirection": "East",
  "mapNorth": "North",
  "items": [
    { "kind": "railway_track", "rotationQuarters": 0, "anchor": { "col": 0, "row": 0 } },
    { "kind": "railway_track", "rotationQuarters": 0, "anchor": { "col": 1, "row": 0 } },
    { "kind": "railway_track", "rotationQuarters": 0, "anchor": { "col": 2, "row": 0 } },
    { "kind": "laser_sensor", "rotationQuarters": 2, "anchor": { "col": 1, "row": -1 } },
    { "kind": "music_mi", "rotationQuarters": 2, "anchor": { "col": 1, "row": -2 } },
    { "kind": "handcar", "rotationQuarters": 0, "anchor": { "col": 0, "row": 0 } }
  ]
}
```

| Field | Meaning |
|---|---|
| `format`, `formatVersion` | Always `"pktracks-layout"` and `1`. |
| `msPerTile` | Playback speed, from 1 to 5000 milliseconds per rail. |
| `initialDirection`, `mapNorth` | `North`, `East`, `South` or `West`. |
| `kind` | `music_low_do`, `music_re`, `music_mi`, `music_fa`, `music_sol`, `music_la`, `music_ti`, `music_high_do`, `boo_in_the_box`, `big_drum`, `railway_track`, `handcar`, `laser_sensor` or `pinwheel`. |
| `rotationQuarters` | Clockwise quarter turns on the screen: 0 is up, 1 right, 2 down, 3 left. |
| `anchor` | Column and row. Rows grow downwards, and negative values are valid. |
| `layer` | Optional; 0, the bottom layer, when omitted. |
| `built` | Optional; `true` for an item marked as placed in build mode. |
| `ownedItems` | Optional; how many of each `kind` the player has, **including** the ones already placed: `{ "railway_track": 40 }`. |

A layout can have one handcar, and it must be on a rail.

## Building from source

You need:

- CMake 3.21 or later and a C++17 compiler;
- Qt 6 with Qt Multimedia and Qt Linguist Tools. The mobile interface also needs Qt Quick and
  **Qt 6.9 or later**. CI uses the version set as `QT_VERSION` in [ci.yml](.github/workflows/ci.yml);
- an internet connection the first time, because CMake downloads
  [midifile](https://github.com/craigsapp/midifile).

On Linux, the system packages that Qt needs are in the `linux` job of the same file.

### Desktop

```bash
git clone https://github.com/xiluembo/pktracker.git
```

```bash
cd pktracker
```

Replace the path with the one of your Qt installation:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
```

```bash
cmake --build build --config Release --parallel
```

On Linux, run `./build/Railtune`. On Windows and macOS, this command creates a folder with the app and
the Qt libraries it needs:

```bash
cmake --install build --config Release --prefix stage
```

Add `-DPKTRACKS_MOBILE_UI=ON` to the first `cmake` command to also build `RailtuneMobile`, the mobile
interface in a phone-sized window. It is the quickest way to work on it without a device.

### Android and WebAssembly

Both use the `qt-cmake` of the Qt kit for that platform, plus a Qt installation of the same version for
your computer. The exact versions of the NDK and of Emscripten are in [ci.yml](.github/workflows/ci.yml).

For Android, with `ANDROID_HOME` and `ANDROID_NDK_ROOT` set:

```bash
/path/to/Qt/6.12.1/android_arm64_v8a/bin/qt-cmake -S . -B build-android -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DANDROID_SDK_ROOT="$ANDROID_HOME" \
  -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT"
```

```bash
cmake --build build-android --target apk --parallel
```

For the web, use the **multi-threaded** kit, the only one with Qt Multimedia, in a shell with the
Emscripten environment loaded:

```bash
/path/to/Qt/6.12.1/wasm_multithread/bin/qt-cmake -S . -B build-web -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=/path/to/Qt/6.12.1/gcc_64
```

```bash
cmake --build build-web --parallel
```

```bash
packaging/web/build-site.sh build-web site
```

```bash
python3 -m http.server --directory site
```

Then open <http://localhost:8000>. The site must be served from `localhost` or over HTTPS: the browser
does not allow the threads it needs otherwise.

## Development

### Code layout

| Path | Contents |
|---|---|
| `src/` | Grid model, layout files, simulation, map drawing, audio and the desktop interface |
| `src/midi/` | MIDI reading and analysis |
| `src/generator/` | Choice of notes and placement of the generated track |
| `src/wizard/` | MIDI import on desktop (Qt Widgets) |
| `src/mobile/` | Mobile interface (Qt Quick) |
| `src/share/` | QR codes and the share dialog of the desktop interface |
| `src/web/` | File access and page address in the browser |
| `tests/` | Tests (Qt Test) |
| `translations/` | Brazilian Portuguese translation |
| `android/`, `packaging/` | Android project, icons, installers and the website |

`PlannerSession` holds the editing and playback logic for both interfaces. `LayoutSimulator` moves the
handcar and fires the lasers for both playback and the check of imported tracks, so changes to the game
rules belong there.

### Tests

Build with `-DPKTRACKS_MOBILE_UI=ON` to include the tests of the mobile interface, then run:

```bash
ctest --test-dir build -C Release --output-on-failure
```

On a machine without a display, set `QT_QPA_PLATFORM=offscreen`. The log of each test is in
`build/test-logs`.

### Translations

The source language is English. After changing any text of the interface, update the translation file and
fill in the new entries with Qt Linguist:

```bash
cmake --build build --target update_translations
```

### Contributing

[Issues](https://github.com/xiluembo/pktracker/issues) and pull requests are welcome. For a pull request:

- write commit messages, the title and the description in English;
- add tests for changes in behavior, and make sure the existing ones pass;
- start new source files with the same copyright and SPDX lines as the others;
- when adding a dependency, follow [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#updating).

CI builds and tests every pull request on Windows, Linux and macOS, and also builds the Android and web
versions.

## License

Copyright © 2026 Push X!

Railtune is free software under the [GNU General Public License](LICENSE), version 3 or later, and comes
with no warranty. The software it includes is listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Pokémon and Pokopia are trademarks of their respective owners. The license of Railtune does not cover
them.
