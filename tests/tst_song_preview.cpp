// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "preview/SongPreview.h"

#include <QtTest/QtTest>

#include <algorithm>

namespace {

constexpr int kPpq = 480;

// Quarter notes at 120 BPM (500 ms), slowing down to 60 BPM where asked.
struct SongBuilder {
    MidiSong song;

    SongBuilder()
    {
        song.path = QStringLiteral("test.mid");
        song.ppq = kPpq;
        song.tempoChanges = {{0, 0.0, 120.0}};
    }

    void slowDownAt(long tick)
    {
        song.tempoChanges.push_back({tick, tickToMs(song, tick), 60.0});
    }

    void addNote(int track, int channel, int midi, long tick)
    {
        MidiNote note;
        note.track = track;
        note.channel = channel;
        note.midi = midi;
        note.velocity = 90;
        note.tick = tick;
        note.durTicks = kPpq;
        note.startMs = tickToMs(song, tick);
        note.durMs = tickToMs(song, tick + kPpq) - note.startMs;
        song.totalMs = std::max(song.totalMs, note.startMs + note.durMs);
        song.notes.push_back(note);
        std::stable_sort(song.notes.begin(), song.notes.end(), [](const MidiNote& a, const MidiNote& b) {
            return a.startMs < b.startMs;
        });
    }
};

ImportProfile profileFor(const QVector<int>& tracks, TrackRole role = TrackRole::Melody)
{
    ImportProfile profile;
    for (int track : tracks) {
        TrackImportSettings settings;
        settings.trackIndex = track;
        settings.enabled = true;
        settings.role = role;
        profile.tracks.push_back(settings);
    }
    profile.gridDivisor = 2;
    profile.msPerTile = 250;
    return profile;
}

QVector<double> starts(const QVector<TimedSound>& sounds)
{
    QVector<double> result;
    for (const TimedSound& sound : sounds) {
        result.push_back(sound.startMs);
    }
    return result;
}

QVector<int> pitches(const QVector<TimedSound>& sounds)
{
    QVector<int> result;
    for (const TimedSound& sound : sounds) {
        result.push_back(sound.midi);
    }
    return result;
}

int peak(const QByteArray& pcm, double fromMs, double toMs)
{
    const auto* samples = reinterpret_cast<const qint16*>(pcm.constData());
    int result = 0;
    for (int i = int(fromMs * 22.05); i < std::min<int>(int(toMs * 22.05), pcm.size() / 2); ++i) {
        result = std::max(result, std::abs(int(samples[i])));
    }
    return result;
}

} // namespace

class TestSongPreview : public QObject {
    Q_OBJECT

private slots:
    void trackStartsAtItsFirstNote();
    void originalKeepsPitchesAndDrums();
    void adaptedPlaysWhatTheMatsCan();
    void bothVersionsStartAtTheFirstNote();
    void sectionsAreJoined();
    void switchingVersionKeepsThePlace();
    void newSettingsAreHeardWhilePlaying();
    void stopKeepsThePositionAndTheEndRewinds();
    void songWithoutSoundsDoesNotPlay();
    void mixOverlapsWithoutClipping();
};

void TestSongPreview::trackStartsAtItsFirstNote()
{
    SongBuilder builder;
    builder.addNote(0, 0, 60, 0);
    builder.addNote(1, 1, 90, 8 * kPpq);
    builder.addNote(1, 1, 91, 9 * kPpq);
    SongPreview preview;
    preview.setSong(builder.song, profileFor({0})); // also for tracks left out

    QCOMPARE(starts(preview.trackSounds(1)), QVector<double>({0.0, 500.0}));
    QCOMPARE(pitches(preview.trackSounds(1)), QVector<int>({90, 91}));

    preview.playTrack(1);
    QCOMPARE(preview.playingTrack(), 1);
    QVERIFY(!preview.isPlaying());
    preview.playTrack(0);
    QCOMPARE(preview.playingTrack(), 0);
    preview.stop();
    QCOMPARE(preview.playingTrack(), -1);
}

void TestSongPreview::originalKeepsPitchesAndDrums()
{
    SongBuilder builder;
    builder.addNote(0, 0, 100, 0);
    builder.addNote(1, 9, 36, kPpq);
    builder.addNote(1, 9, 38, 2 * kPpq);
    builder.addNote(1, 9, 42, 3 * kPpq);
    builder.addNote(2, 0, 50, 0);
    SongPreview preview;
    preview.setSong(builder.song, profileFor({0, 1}));

    const QVector<TimedSound> sounds = preview.originalSounds();
    QCOMPARE(starts(sounds), QVector<double>({0.0, 500.0, 1000.0, 1500.0}));
    QCOMPARE(sounds[0].midi, 100);
    QVERIFY(!sounds[0].percussion.has_value());
    QVERIFY(sounds[1].percussion == PercussionKind::BigDrum);
    QVERIFY(sounds[2].percussion == PercussionKind::BooBox);
    QVERIFY(sounds[3].percussion == PercussionKind::HiHat);
}

void TestSongPreview::adaptedPlaysWhatTheMatsCan()
{
    SongBuilder builder;
    builder.addNote(0, 0, 100, 0);
    builder.addNote(0, 0, 62, kPpq);
    SongPreview preview;
    ImportProfile profile = profileFor({0});
    preview.setSong(builder.song, profile);
    for (const TimedSound& sound : preview.adaptedSounds()) {
        QVERIFY(midiInPlayableRange(sound.midi));
    }
    QCOMPARE(starts(preview.adaptedSounds()), QVector<double>({0.0, 500.0}));

    profile.foldToRange = false;
    profile.transpose = 1;
    profile.msPerTile = 100;
    preview.setProfile(profile);
    // The high note is dropped, and the other stays where it was.
    QCOMPARE(pitches(preview.adaptedSounds()), QVector<int>({63}));
    QCOMPARE(starts(preview.adaptedSounds()), QVector<double>({200.0}));
}

void TestSongPreview::bothVersionsStartAtTheFirstNote()
{
    SongBuilder builder;
    builder.addNote(1, 0, 50, 0); // not chosen
    builder.addNote(0, 0, 60, 4 * kPpq);
    builder.addNote(0, 0, 62, 5 * kPpq);
    SongPreview preview;
    preview.setSong(builder.song, profileFor({0}));

    QCOMPARE(starts(preview.originalSounds()), QVector<double>({0.0, 500.0}));
    QCOMPARE(starts(preview.adaptedSounds()), QVector<double>({0.0, 500.0}));
    QCOMPARE(preview.positionMs(), 0.0);
    QCOMPARE(preview.durationMs(), 1000.0);
    preview.setAdapted(true);
    QCOMPARE(preview.positionMs(), 0.0);
    QCOMPARE(preview.durationMs(), 1000.0);
}

void TestSongPreview::sectionsAreJoined()
{
    SongBuilder builder;
    for (int beat = 0; beat < 8; ++beat) {
        builder.addNote(0, 0, 60 + beat, beat * kPpq);
    }
    ImportProfile profile = profileFor({0});
    profile.ranges = {{0.0, 1000.0}, {3000.0, 4000.0}};
    SongPreview preview;
    preview.setSong(builder.song, profile);

    QCOMPARE(pitches(preview.originalSounds()), QVector<int>({60, 61, 66, 67}));
    QCOMPARE(starts(preview.originalSounds()), QVector<double>({0.0, 500.0, 1000.0, 1500.0}));
    QCOMPARE(pitches(preview.adaptedSounds()), QVector<int>({60, 61, 66, 67}));
    QCOMPARE(starts(preview.adaptedSounds()), QVector<double>({0.0, 500.0, 1000.0, 1500.0}));
    QCOMPARE(preview.durationMs(), 2000.0);
}

void TestSongPreview::switchingVersionKeepsThePlace()
{
    // Beats 4 to 7 last twice as long in the file, but not on the track.
    SongBuilder builder;
    builder.slowDownAt(4 * kPpq);
    for (int beat = 0; beat < 8; ++beat) {
        builder.addNote(0, 0, 60, beat * kPpq);
    }
    SongPreview preview;
    preview.setSong(builder.song, profileFor({0}));
    QCOMPARE(preview.durationMs(), 6000.0);

    preview.seek(4000.0); // beat 6
    QCOMPARE(preview.positionMs(), 4000.0);
    preview.setAdapted(true);
    QCOMPARE(preview.durationMs(), 4000.0);
    QCOMPARE(preview.positionMs(), 3000.0);
    preview.setAdapted(false);
    QCOMPARE(preview.positionMs(), 4000.0);

    preview.play();
    preview.setAdapted(true);
    QVERIFY(preview.isPlaying());
    QVERIFY(preview.positionMs() >= 3000.0);
    QVERIFY(preview.positionMs() < 4000.0);
}

void TestSongPreview::newSettingsAreHeardWhilePlaying()
{
    SongBuilder builder;
    for (int beat = 0; beat < 60; ++beat) {
        builder.addNote(0, 0, 60, beat * kPpq);
    }
    ImportProfile profile = profileFor({0});
    SongPreview preview;
    preview.setSong(builder.song, profile);
    preview.setAdapted(true);
    preview.seek(10000.0); // beat 20
    preview.play();

    // Twice as slow: the same beat is now twice as far.
    profile.msPerTile = 500;
    preview.setProfile(profile);
    QTRY_COMPARE(preview.durationMs(), 60000.0);
    QVERIFY(preview.isPlaying());
    QVERIFY(preview.positionMs() >= 20000.0);
    QVERIFY(preview.positionMs() < 25000.0);

    // Not lost when stopping before it takes effect.
    profile.msPerTile = 250;
    preview.setProfile(profile);
    preview.stop();
    QCOMPARE(preview.durationMs(), 30000.0);
}

void TestSongPreview::stopKeepsThePositionAndTheEndRewinds()
{
    SongBuilder builder;
    for (int beat = 0; beat < 4; ++beat) {
        builder.addNote(0, 0, 60, beat * kPpq);
    }
    SongPreview preview;
    preview.setSong(builder.song, profileFor({0}));
    QCOMPARE(preview.durationMs(), 2000.0);

    preview.seek(1000.0);
    preview.play();
    preview.stop();
    QVERIFY(!preview.isPlaying());
    QVERIFY(preview.positionMs() >= 1000.0);

    preview.seek(1950.0);
    QSignalSpy states(&preview, &SongPreview::stateChanged);
    preview.play();
    QVERIFY(preview.isPlaying());
    QTRY_VERIFY(!preview.isPlaying());
    QCOMPARE(states.count(), 2);
    QCOMPARE(preview.positionMs(), 0.0);

    // From the very end, it starts over.
    preview.seek(2000.0);
    preview.play();
    QVERIFY(preview.positionMs() < 1000.0);
}

void TestSongPreview::songWithoutSoundsDoesNotPlay()
{
    SongPreview preview;
    preview.play();
    QVERIFY(!preview.isPlaying());
    preview.playTrack(3);
    QCOMPARE(preview.playingTrack(), -1);

    SongBuilder builder;
    builder.addNote(0, 0, 60, 0);
    preview.setSong(builder.song, profileFor({}));
    preview.play();
    QVERIFY(!preview.isPlaying());
}

void TestSongPreview::mixOverlapsWithoutClipping()
{
    AudioEngine audio;
    TimedSound note;
    note.startMs = 1000.0;
    note.midi = 60;
    const QByteArray single = audio.renderMix({note}, 5000.0);
    QCOMPARE(single.size(), qsizetype(5000 * 22.05) * 2);
    QCOMPARE(peak(single, 0.0, 999.0), 0);
    QVERIFY(peak(single, 1000.0, 1200.0) > 1000);
    QCOMPARE(peak(single, 1400.0, 5000.0), 0);

    // Across the internal blocks (about 2972 ms each).
    note.startMs = 2900.0;
    const QByteArray across = audio.renderMix({note}, 5000.0);
    QVERIFY(peak(across, 2975.0, 3000.0) > 1000);

    const QByteArray loud = audio.renderMix(QVector<TimedSound>(40, note), 5000.0);
    QVERIFY(peak(loud, 2900.0, 3200.0) > peak(across, 2900.0, 3200.0));
    QVERIFY(peak(loud, 2900.0, 3200.0) <= 32767); // -32768 would be clipping
}

QTEST_GUILESS_MAIN(TestSongPreview)
#include "tst_song_preview.moc"
