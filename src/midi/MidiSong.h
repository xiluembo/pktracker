// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtCore/QHash>
#include <QtCore/QString>
#include <QtCore/QVector>

// Reads and analyzes MIDI files for the import wizard.
// Absolute times in milliseconds are computed from the file's full tempo map,
// so tempo changes are preserved.

enum class TrackRole {
    Melody,
    Accompaniment,
    Bass,
    Percussion,
};

QString trackRoleName(TrackRole role);

struct MidiNote {
    int track = 0;
    int channel = 0;
    int midi = 0;
    int velocity = 0;
    long tick = 0;
    long durTicks = 0;
    double startMs = 0.0;
    double durMs = 0.0;
};

struct MidiTrackInfo {
    int index = 0;
    QString name;
    QString instrumentName;
    QVector<int> channels;
    QVector<int> programs;
    int noteCount = 0;
    int minMidi = 0;
    int maxMidi = 0;
    double avgMidi = 0.0;
    double firstNoteMs = 0.0;
    double lastNoteMs = 0.0;
    double notesPerSecond = 0.0;
    int maxChordSize = 0;
    bool isPercussion = false;
    TrackRole suggestedRole = TrackRole::Accompaniment;
};

struct MidiMarker {
    double ms = 0.0;
    QString text;
};

struct MidiTempoChange {
    long tick = 0;
    double ms = 0.0;
    double bpm = 120.0;
};

class MidiSong {
public:
    bool load(const QString& path, QString* error);

    QString path;
    int ppq = 480;
    double initialBpm = 120.0;
    double totalMs = 0.0;
    // Time signature of the file (defaults to 4/4 when absent).
    int timeSignatureNumerator = 4;
    int timeSignatureDenominator = 4;
    QVector<MidiNote> notes; // sorted by startMs
    QVector<MidiTrackInfo> tracks;
    QVector<MidiMarker> markers;
    QVector<MidiTempoChange> tempoChanges;
};

// Position in ms of a tick, following the file's tempo map (120 BPM before the
// first tempo event, as the MIDI standard defines).
double tickToMs(const MidiSong& song, long tick);
// Inverse of tickToMs, rounded to the nearest tick.
long msToTick(const MidiSong& song, double ms);

// Ticks per bar: ppq * numerator * 4 / denominator (4/4 → 4*ppq, 3/4 → 3*ppq).
long barTicksForSong(const MidiSong& song);

// Bar length used to deduplicate the song form: 2/4 uses a 4/4 hypermeasure
// (choro/march phrases match reduce_tico's KEEP); otherwise the actual bar.
long sectionBarTicksForSong(const MidiSong& song);

// Bar grid shift (pickup / humanization): picks an offset in beats that
// maximizes the onsets close to the beats. 0 = starts at tick 0.
long suggestBarGridOffsetTicks(
    const MidiSong& song, const QVector<int>& enabledTracks = {});

// Assigns suggestedRole: percussion (channel 10), bass (avg < 48 or a
// Left/Bass name), melody = highest tessitura (tie: Melody/Piano/Right/Lead).
void assignSuggestedRoles(QVector<MidiTrackInfo>& tracks);

// BPM used for the grid: if the tempo changes after the first one are
// concentrated at the end of the piece (last 10%), uses the final tempo
// (MIDI files that only "fix" the tempo in the coda). Otherwise, the tempo of
// the longest segment.
double suggestGridBpm(const MidiSong& song);

// Best transposition in [-12, 12]. Scores each note already folded into C3..C#5
// and favors a melody near C5 (72), the upper third, with fewer folds.
// With roles: Melody=4, Bass=2, Accompaniment=1 (percussion weighs 0).
int suggestTranspose(
    const QVector<MidiNote>& notes,
    const QVector<int>& enabledTracks,
    const QHash<int, TrackRole>& rolesByTrack = {});

// ms/tile from the BPM and the grid divisor (subdivisions per quarter note).
int msPerTileFromBpm(double bpm, int gridDivisor);

// Suggests the rhythmic grid divisor (subdivisions per quarter note) among the
// wizard's options: 2=eighth, 3=triplet, 4=sixteenth, 8=thirty-second.
// Picks the coarsest one that still aligns the onsets of the enabled tracks well.
int suggestGridDivisor(const MidiSong& song, const QVector<int>& enabledTracks);

// Indices of the bars to keep (uses the file's time signature). Omits reprises
// and their tails; local echoes and short bridges stay. The fingerprint tolerates
// up to ~10% of differing cells if the reprise is ≥8 bars behind
// (ornaments / varied bass).
QVector<int> suggestUniqueBars(
    const MidiSong& song,
    const QVector<int>& enabledTracks,
    int gridDivisor = 4);

// Intervals in ms matching suggestUniqueBars, ready to be concatenated.
QVector<QPair<double, double>> suggestUniqueBarRangesMs(
    const MidiSong& song,
    const QVector<int>& enabledTracks,
    int gridDivisor = 4);

// Heuristic: many steps with >2 melodic notes → worth thinning the texture.
bool songLooksHomophonicDense(
    const MidiSong& song, const QVector<int>& melodicTracks, int gridDivisor = 4);
