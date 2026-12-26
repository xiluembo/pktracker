// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MidiImportController.h"

#include <MidiFile.h>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtTest/QtTest>

class TestMidiImportController : public QObject {
    Q_OBJECT

private slots:
    void profileChangeDiscardsOldResults();
    void gridChangeUpdatesPlaybackSpeed();
    void previewFollowsTheSongAndTheSettings();
};

void TestMidiImportController::profileChangeDiscardsOldResults()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("chords.mid"));

    // Three-note chords, so that lowering the note cap changes the result.
    smf::MidiFile midi;
    midi.setTicksPerQuarterNote(480);
    midi.addTempo(0, 0, 120.0);
    for (int beat = 0; beat < 8; ++beat) {
        for (int key : {60, 64, 67}) {
            midi.addNoteOn(0, beat * 480, 0, key, 90);
            midi.addNoteOff(0, beat * 480 + 480, 0, key);
        }
    }
    midi.sortTracks();
    QVERIFY(midi.write(QFile::encodeName(path).toStdString()));

    MidiImportController controller;
    QVERIFY(controller.loadMidi(path));
    controller.setOuterVoicesOnly(false);
    QVERIFY(controller.generate());
    QCOMPARE(controller.result().stats.totalNotes, 24);

    QSignalSpy changed(&controller, &MidiImportController::generationChanged);
    controller.setMaxNotesPerStep(1);
    QCOMPARE(changed.count(), 1);
    QVERIFY(!controller.hasResult());
    QVERIFY(controller.quantizationReport().isEmpty());
    QVERIFY(controller.generationReport().isEmpty());

    QVERIFY(controller.generate());
    QCOMPARE(controller.result().stats.totalNotes, 8);
}

void TestMidiImportController::gridChangeUpdatesPlaybackSpeed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("beats.mid"));

    smf::MidiFile midi;
    midi.setTicksPerQuarterNote(480);
    midi.addTempo(0, 0, 120.0);
    for (int beat = 0; beat < 8; ++beat) {
        midi.addNoteOn(0, beat * 480, 0, 60, 90);
        midi.addNoteOff(0, beat * 480 + 480, 0, 60);
    }
    midi.sortTracks();
    QVERIFY(midi.write(QFile::encodeName(path).toStdString()));

    MidiImportController controller;
    QVERIFY(controller.loadMidi(path));
    controller.setGridDivisor(4);
    QCOMPARE(controller.msPerTile(), 125);
    controller.setGridDivisor(8);
    QCOMPARE(controller.msPerTile(), 63);
    controller.setGridDivisor(2);
    QCOMPARE(controller.msPerTile(), 250);
}

void TestMidiImportController::previewFollowsTheSongAndTheSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("two.mid"));

    smf::MidiFile midi;
    midi.setTicksPerQuarterNote(480);
    midi.addTrack(1);
    midi.addTempo(0, 0, 120.0);
    for (int track = 0; track < 2; ++track) {
        for (int beat = 0; beat < 8; ++beat) {
            midi.addNoteOn(track, beat * 480, track, 60 + 7 * track, 90);
            midi.addNoteOff(track, beat * 480 + 480, track, 60 + 7 * track);
        }
    }
    midi.sortTracks();
    QVERIFY(midi.write(QFile::encodeName(path).toStdString()));

    MidiImportController controller;
    SongPreview* preview = controller.preview();
    QVERIFY(controller.loadMidi(path));
    QCOMPARE(preview->originalSounds().size(), 16);

    controller.setTrackEnabled(1, false);
    QCOMPARE(preview->originalSounds().size(), 8);

    controller.setTranspose(0);
    const int before = preview->adaptedSounds().constFirst().midi;
    controller.setTranspose(2);
    QCOMPARE(preview->adaptedSounds().constFirst().midi, before + 2);

    // Another file does not go on playing the old one.
    preview->playTrack(0);
    QCOMPARE(preview->playingTrack(), 0);
    QVERIFY(controller.loadMidi(path));
    QCOMPARE(preview->playingTrack(), -1);
}

QTEST_GUILESS_MAIN(TestMidiImportController)
#include "tst_midi_import_controller.moc"
