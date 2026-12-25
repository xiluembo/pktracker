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

QTEST_GUILESS_MAIN(TestMidiImportController)
#include "tst_midi_import_controller.moc"
