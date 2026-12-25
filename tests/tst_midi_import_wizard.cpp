// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "wizard/MidiImportWizard.h"

#include <MidiFile.h>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtTest/QtTest>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QSpinBox>

namespace {

constexpr int kFilePage = 0;
constexpr int kSettingsPage = 3;

} // namespace

class TestMidiImportWizard : public QObject {
    Q_OBJECT

private slots:
    void revisitingSettingsKeepsGridAndSpeed();
};

void TestMidiImportWizard::revisitingSettingsKeepsGridAndSpeed()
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

    MidiImportWizard wizard;
    wizard.page(kFilePage)->findChild<QLineEdit*>()->setText(path);
    QVERIFY(wizard.page(kFilePage)->validatePage());

    QWizardPage* settings = wizard.page(kSettingsPage);
    QComboBox* grid = nullptr;
    for (QComboBox* combo : settings->findChildren<QComboBox*>()) {
        if (combo->findData(8) >= 0) {
            grid = combo;
        }
    }
    QSpinBox* speed = nullptr;
    for (QSpinBox* spin : settings->findChildren<QSpinBox*>()) {
        if (!spin->suffix().isEmpty()) {
            speed = spin;
        }
    }
    QVERIFY(grid);
    QVERIFY(speed);

    settings->initializePage();
    const int suggestedGrid = grid->currentData().toInt();
    QVERIFY(suggestedGrid != 8);
    grid->setCurrentIndex(grid->findData(8));
    speed->setValue(90);
    QVERIFY(settings->validatePage());

    settings->initializePage();
    QCOMPARE(grid->currentData().toInt(), 8);
    QCOMPARE(speed->value(), 90);
    QVERIFY(settings->validatePage());
    QCOMPARE(wizard.profile.gridDivisor, 8);
    QCOMPARE(wizard.profile.msPerTile, 90);

    // Loading a file again starts over from the suggestion.
    wizard.page(kFilePage)->findChild<QLineEdit*>()->setText(QString());
    wizard.page(kFilePage)->findChild<QLineEdit*>()->setText(path);
    QVERIFY(wizard.page(kFilePage)->validatePage());
    settings->initializePage();
    QCOMPARE(grid->currentData().toInt(), suggestedGrid);
}

QTEST_MAIN(TestMidiImportWizard)
#include "tst_midi_import_wizard.moc"
