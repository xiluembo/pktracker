// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "midi/MidiSong.h"

#include <QtCore/QVector>

enum class TrackGeometry {
    Linear,
    Rectangular,
    Zigzag,
    CyclicZigzag, // zigzag whose end returns to its start
};

struct TrackImportSettings {
    int trackIndex = 0;
    bool enabled = false;
    int priority = 0; // lower = more important
    TrackRole role = TrackRole::Accompaniment;
};

struct TimeRangeMs {
    double startMs = 0.0;
    double endMs = 0.0;
};

struct ImportProfile {
    QVector<TrackImportSettings> tracks;
    QVector<TimeRangeMs> ranges; // empty = whole song

    // Playback speed (ms per rail). Quantization uses ticks/ppq + gridDivisor;
    // changing msPerTile must neither merge nor spread notes.
    int msPerTile = 125;
    int gridDivisor = 4; // subdivisions per quarter note: 2, 3, 4 or 8
    int transpose = 0;
    bool foldToRange = true; // folds octaves to fit C3..C#5 (48..73)
    // If true, each step keeps only the highest and the lowest MIDI note (before
    // folding). The low one folds towards C3; the high one towards the upper third.
    // Prevents octaves of the same note (e.g. 4 hands) from collapsing into unison.
    // The high/low choice weighs velocity and duration (skyline).
    // With Melody/Bass roles, prefers the top of the melody and the bottom of the
    // bass (piano RH/LH) over the global max/min of the step.
    bool outerVoicesOnly = false;
    // Collapses ±12/±24 doublings in the same step (power chord / 4 hands).
    bool collapseOctaveDoubles = true;
    // Drops grace notes / ornaments (duration < half a step).
    bool dropOrnaments = true;
    // Merges pedal/tremolo: same pitch on consecutive steps → 1 attack per beat.
    bool mergePedalRepeats = true;
    int maxNotesPerStep = 6;

    bool mapKick = true;  // GM 35/36 -> Big drum
    bool mapSnare = true; // GM 38/40 -> Boo-in-the-box

    TrackGeometry geometry = TrackGeometry::Linear;
    double rectSquareness = 1.0; // 1 = squarest, 0 = flattest
    double zigzagAspect = 1.0;   // target width/height ratio (both zigzags)
    int zigzagRowGap = 7;        // both zigzags

    // Maximum pinwheel chaining depth per side.
    // 0 forbids pinwheels; the 3 laser levels are always preferred first.
    int maxPinwheelDepth = 1;
};
