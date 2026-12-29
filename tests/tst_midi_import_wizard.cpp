// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "wizard/MidiImportWizard.h"

#include <MidiFile.h>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtTest/QtTest>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QToolButton>

namespace {

constexpr int kFilePage = 0;
constexpr int kTracksPage = 1;
constexpr int kSettingsPage = 3;

// Eight quarter notes at 120 BPM.
bool writeBeats(const QString& path)
{
    smf::MidiFile midi;
    midi.setTicksPerQuarterNote(480);
    midi.addTempo(0, 0, 120.0);
    for (int beat = 0; beat < 8; ++beat) {
        midi.addNoteOn(0, beat * 480, 0, 60, 90);
        midi.addNoteOff(0, beat * 480 + 480, 0, 60);
    }
    midi.sortTracks();
    return midi.write(QFile::encodeName(path).toStdString());
}

} // namespace

class TestMidiImportWizard : public QObject {
    Q_OBJECT

private slots:
    void revisitingSettingsKeepsGridAndSpeed();
    void listenButtonPlaysOneTrack();
    void settingsAreHeardBeforeLeavingThePage();
};

void TestMidiImportWizard::revisitingSettingsKeepsGridAndSpeed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("beats.mid"));

    QVERIFY(writeBeats(path));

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

void TestMidiImportWizard::listenButtonPlaysOneTrack()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("beats.mid"));
    QVERIFY(writeBeats(path));

    MidiImportWizard wizard;
    wizard.page(kFilePage)->findChild<QLineEdit*>()->setText(path);
    wizard.show();
    wizard.next();
    QCOMPARE(wizard.currentId(), kTracksPage);

    auto* table = wizard.currentPage()->findChild<QTableWidget*>();
    auto* button = qobject_cast<QToolButton*>(table->cellWidget(0, table->columnCount() - 1));
    QVERIFY(button);
    const int track = table->item(0, 1)->data(Qt::UserRole).toInt();
    button->click();
    QCOMPARE(wizard.preview.playingTrack(), track);
    button->click();
    QCOMPARE(wizard.preview.playingTrack(), -1);

    // Leaving the page stops the sound.
    button->click();
    wizard.next();
    QCOMPARE(wizard.preview.playingTrack(), -1);
}

void TestMidiImportWizard::settingsAreHeardBeforeLeavingThePage()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("beats.mid"));
    QVERIFY(writeBeats(path));

    MidiImportWizard wizard;
    wizard.page(kFilePage)->findChild<QLineEdit*>()->setText(path);
    QVERIFY(wizard.page(kFilePage)->validatePage());
    QWizardPage* settings = wizard.page(kSettingsPage);
    settings->initializePage();

    auto* adapted = settings->findChild<QRadioButton*>(QStringLiteral("previewAdaptedButton"));
    auto* play = settings->findChild<QToolButton*>(QStringLiteral("previewPlayButton"));
    QVERIFY(adapted);
    QVERIFY(play);
    adapted->click();
    QVERIFY(wizard.preview.isAdapted());
    play->click();
    QVERIFY(wizard.preview.isPlaying());
    play->click();
    QVERIFY(!wizard.preview.isPlaying());

    const double duration = wizard.preview.durationMs();
    for (QSpinBox* spin : settings->findChildren<QSpinBox*>()) {
        if (!spin->suffix().isEmpty()) {
            spin->setValue(2 * spin->value());
        }
    }
    QCOMPARE(wizard.preview.durationMs(), 2.0 * duration);
}

QTEST_MAIN(TestMidiImportWizard)
#include "tst_midi_import_wizard.moc"
