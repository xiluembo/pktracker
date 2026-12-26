// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ItemTypes.h"
#include "generator/ImportProfile.h"

#include <QtCore/QMap>
#include <QtCore/QPair>
#include <QtCore/QString>
#include <QtCore/QVector>

#include <optional>

struct StepNote {
    int midi = 0;              // already transposed/folded (48..73) when melodic
    ItemKind kind = ItemKind::MusicLowDo;
    int rotationQuarters = 0;  // screen rotation for mapNorth = North
    bool percussion = false;
    int priority = 0;
    int sourceTrack = 0;
};

enum class DropReason {
    UnmappedPercussion,
    Ornament,
    OctaveDouble,
    InnerVoice,
    OutOfRange,
    BassAboveMelody,
    NoMat,
    AboveNoteCap,
    PedalMerged,
    RectangleCorner,
    NoFreeSide,
    SideCapacity,
    SideConflict,
};

// Translated description of a drop reason, for the UI.
QString dropReasonText(DropReason reason);

struct DroppedNote {
    int step = 0;
    int midi = 0;
    DropReason reason = DropReason::NoMat;
};

struct QuantizedSong {
    QMap<int, QVector<StepNote>> steps; // step 0 is the first one with notes
    int firstStep = 0; // position of step 0 on the SongGrid (silence cut from the start)
    int lastStep = 0;
    int totalNotes = 0;
    QVector<DroppedNote> dropped;
};

// Rhythmic grid over the selected sections, played one right after the other.
// "Joined" times are positions in that sequence, at the tempo of the file.
class SongGrid {
public:
    SongGrid() = default;
    SongGrid(const MidiSong& song, const ImportProfile& profile);

    int ticksPerStep() const;
    double joinedDurationMs() const;
    // Empty when the note is outside the selected sections.
    std::optional<int> stepForNote(const MidiNote& note) const;
    std::optional<double> joinedMsForNote(const MidiNote& note) const;

    // Conversions between both timelines, following the tempo changes.
    double stepAtJoinedMs(double joinedMs) const;
    double joinedMsAtStep(double step) const;

private:
    struct Section {
        TimeRangeMs range;
        long startTick = 0;
        int firstStep = 0;
        double joinedStartMs = 0.0;
    };
    const Section* sectionForNote(const MidiNote& note) const;

    MidiSong m_song;
    int m_ticksPerStep = 1;
    int m_totalSteps = 0;
    double m_joinedMs = 0.0;
    QVector<Section> m_sections; // in song order
};

int foldMidiToPlayableRange(int midi);
bool midiInPlayableRange(int midi);

// Places already transposed pitches back into C3..C#5 (48..73) keeping the
// contour: one common octave shift per phrase and, for whatever still doesn't
// fit, the playable octave closest to the original interval. phraseGapMs is the
// minimum silence that separates phrases (and resets the register).
QVector<int> mapPitchesToPlayableRange(
    const QVector<int>& transposedMidi,
    const QVector<double>& startMs,
    const QVector<double>& durMs,
    double phraseGapMs,
    double registerCenter = 60.5);

// (kind, rotationQuarters) of the mat that plays the note, with mapNorth = North.
std::optional<QPair<ItemKind, int>> matForMidi(int midi);

QuantizedSong quantizeSong(const MidiSong& song, const ImportProfile& profile);

// Rhythmic preview statistics (no UI), used by the wizard and the tests.
struct QuantizationPreviewStats {
    int stepsWithNotes = 0;
    int tileCount = 0;
    int totalNotes = 0;
    int droppedNotes = 0;
    int maxPolyphony = 0;
    int stepsOverCap = 0;
    double durationSeconds = 0.0;
    // Melody fidelity / perception.
    double polyStepPercent = 0.0;   // % of steps with ≥2 notes
    double avgTopMidi = 0.0;        // average of the top voice
    int octaveDoubleSteps = 0;      // steps with an interval ≥12 between top and bottom
    int ornamentDrops = 0;
    int pedalMergeDrops = 0;
    QMap<DropReason, int> dropsByReason;
    QVector<int> notesPerStep; // index = step; 0 on silent steps
};

QuantizationPreviewStats buildQuantizationPreviewStats(
    const QuantizedSong& song, int msPerTile, int maxNotesPerStep);
