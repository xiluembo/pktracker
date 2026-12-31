// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MidiImportWizard.h"
#ifdef Q_OS_WASM
#  include "web/WebFiles.h"
#  include <QtCore/QPointer>
#endif

#include "BusyProgress.h"
#include "GridCanvas.h"
#include "LayoutSerializer.h"
#include "QuantizationPreviewWidget.h"
#include "SongPreviewBar.h"
#include "generator/NoteMapping.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtCore/QHash>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStyle>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

int defaultPriorityForRole(TrackRole role)
{
    switch (role) {
    case TrackRole::Melody:
        return 0;
    case TrackRole::Percussion:
        return 1;
    case TrackRole::Bass:
        return 2;
    case TrackRole::Accompaniment:
        return 3;
    }
    return 3;
}

QString formatSeconds(double ms)
{
    const int totalSeconds = static_cast<int>(ms / 1000.0);
    return QString("%1:%2").arg(totalSeconds / 60).arg(totalSeconds % 60, 2, 10, QChar('0'));
}

} // namespace

MidiImportWizard::MidiImportWizard(QWidget* parent)
    : QWizard(parent)
{
    setWindowTitle(tr("Railtune MIDI Import Wizard"));
    setWizardStyle(QWizard::ModernStyle);
    resize(980, 720);

    addPage(new FilePage(this));
    addPage(new TracksPage(this));
    addPage(new RangePage(this));
    addPage(new SettingsPage(this));
    addPage(new QuantizationPreviewPage(this));
    addPage(new PreviewPage(this));

    setButtonText(QWizard::FinishButton, tr("Apply to Planner"));
    setButtonText(QWizard::NextButton, tr("Next >"));
    setButtonText(QWizard::BackButton, tr("< Back"));
    setButtonText(QWizard::CancelButton, tr("Cancel"));

    connect(this, &QWizard::currentIdChanged, this, [this]() {
        preview.stop();
    });
}

void MidiImportWizard::accept()
{
    if (!result.ok) {
        QMessageBox::warning(this, tr("Incomplete generation"),
            result.error.isEmpty() ? tr("Generate a valid track before finishing.") : result.error);
        return;
    }
    QWizard::accept();
}

// ---------------------------------------------------------------- FilePage

FilePage::FilePage(MidiImportWizard* wizard)
    : m_wizard(wizard)
{
    setTitle(tr("MIDI file"));
    setSubTitle(tr("Choose the MIDI file to adapt into a track."));

    auto* layout = new QVBoxLayout(this);
    auto* row = new QHBoxLayout();
    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setPlaceholderText(tr("Path to the .mid file"));
    auto* browseButton = new QPushButton(tr("Browse..."), this);
    row->addWidget(m_pathEdit, 1);
    row->addWidget(browseButton);
    layout->addLayout(row);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setWordWrap(true);
    m_summaryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_summaryLabel, 1);

    connect(browseButton, &QPushButton::clicked, this, [this]() {
        browse();
    });
    connect(m_pathEdit, &QLineEdit::textChanged, this, [this]() {
        m_loaded = false;
        emit completeChanged();
    });
}

void FilePage::browse()
{
#ifdef Q_OS_WASM
    WebFiles::open(tr("MIDI (*.mid *.midi);;All files (*)"), [edit = QPointer<QLineEdit>(m_pathEdit)](const QString& path) {
        if (edit) {
            edit->setText(path);
        }
    });
#else
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open MIDI"), QString(), tr("MIDI (*.mid *.midi);;All files (*)"));
    if (!path.isEmpty()) {
        m_pathEdit->setText(path);
    }
#endif
}

bool FilePage::isComplete() const
{
    return !m_pathEdit->text().trimmed().isEmpty();
}

bool FilePage::validatePage()
{
    const QString path = m_pathEdit->text().trimmed();
    if (m_loaded && m_wizard->song.path == path) {
        return true;
    }

    QString error;
    if (!m_wizard->song.load(path, &error)) {
        QMessageBox::warning(this, tr("Read error"), error);
        return false;
    }
    m_loaded = true;

    // Default profile from the analysis.
    m_wizard->profile = ImportProfile();
    m_wizard->gridSuggestedFor.clear();
    for (const MidiTrackInfo& track : m_wizard->song.tracks) {
        if (track.noteCount == 0) {
            continue;
        }
        TrackImportSettings settings;
        settings.trackIndex = track.index;
        settings.enabled = true;
        settings.role = track.suggestedRole;
        settings.priority = defaultPriorityForRole(track.suggestedRole);
        m_wizard->profile.tracks.push_back(settings);
    }
    QVector<int> melodicTracks;
    QHash<int, TrackRole> rolesByTrack;
    for (const TrackImportSettings& settings : m_wizard->profile.tracks) {
        if (settings.enabled && settings.role != TrackRole::Percussion) {
            melodicTracks.push_back(settings.trackIndex);
            rolesByTrack.insert(settings.trackIndex, settings.role);
        }
    }
    m_wizard->profile.transpose = suggestTranspose(
        m_wizard->song.notes, melodicTracks, rolesByTrack);
    QVector<int> enabledTracks;
    for (const TrackImportSettings& settings : m_wizard->profile.tracks) {
        if (settings.enabled) {
            enabledTracks.push_back(settings.trackIndex);
        }
    }
    m_wizard->profile.gridDivisor = suggestGridDivisor(m_wizard->song, enabledTracks);
    const double gridBpm = suggestGridBpm(m_wizard->song);
    m_wizard->profile.msPerTile = msPerTileFromBpm(gridBpm, m_wizard->profile.gridDivisor);
    m_wizard->profile.outerVoicesOnly = songLooksHomophonicDense(
        m_wizard->song, melodicTracks, m_wizard->profile.gridDivisor);
    if (m_wizard->profile.outerVoicesOnly) {
        m_wizard->profile.maxNotesPerStep = std::min(m_wizard->profile.maxNotesPerStep, 4);
    }

    m_wizard->preview.setSong(m_wizard->song, m_wizard->profile);

    int usableTracks = 0;
    for (const MidiTrackInfo& track : m_wizard->song.tracks) {
        if (track.noteCount > 0) {
            ++usableTracks;
        }
    }
    m_summaryLabel->setText(tr("PPQ: %1\nInitial BPM: %2\nGrid BPM: %3\nTime signature: %4/%5\nDuration: %6\nNotes: %7\nTracks with notes: %8\nTempo changes: %9\nMarkers: %10")
            .arg(m_wizard->song.ppq)
            .arg(m_wizard->song.initialBpm, 0, 'f', 1)
            .arg(gridBpm, 0, 'f', 1)
            .arg(m_wizard->song.timeSignatureNumerator)
            .arg(m_wizard->song.timeSignatureDenominator)
            .arg(formatSeconds(m_wizard->song.totalMs))
            .arg(m_wizard->song.notes.size())
            .arg(usableTracks)
            .arg(m_wizard->song.tempoChanges.size())
            .arg(m_wizard->song.markers.size()));
    return true;
}

// --------------------------------------------------------------- TracksPage

TracksPage::TracksPage(MidiImportWizard* wizard)
    : m_wizard(wizard)
{
    setTitle(tr("Tracks and instruments"));
    setSubTitle(tr("Select the tracks and set the musical role and priority of each one. Lower priority numbers are dropped last when space runs out. Listen to them to find the melody."));

    auto* layout = new QVBoxLayout(this);
    m_table = new QTableWidget(this);
    m_table->setColumnCount(9);
    m_table->setHorizontalHeaderLabels(
        {tr("Use"), tr("Track"), tr("Name"), tr("Role"), tr("Priority"), tr("Notes"), tr("Range"), tr("Chords"), tr("Listen")});
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    layout->addWidget(m_table);

    connect(&m_wizard->preview, &SongPreview::stateChanged, this, &TracksPage::updateListenButtons);
}

void TracksPage::updateListenButtons()
{
    for (int row = 0; row < m_table->rowCount(); ++row) {
        auto* button = qobject_cast<QToolButton*>(m_table->cellWidget(row, 8));
        if (!button) {
            continue;
        }
        const bool playing = m_wizard->preview.playingTrack() == m_table->item(row, 1)->data(Qt::UserRole).toInt();
        button->setIcon(style()->standardIcon(playing ? QStyle::SP_MediaStop : QStyle::SP_MediaPlay));
        button->setToolTip(playing ? tr("Stop") : tr("Listen to this track alone"));
        button->setAccessibleName(button->toolTip());
    }
}

void TracksPage::initializePage()
{
    QVector<const MidiTrackInfo*> tracks;
    for (const MidiTrackInfo& track : m_wizard->song.tracks) {
        if (track.noteCount > 0) {
            tracks.push_back(&track);
        }
    }

    m_table->setRowCount(tracks.size());
    for (int row = 0; row < tracks.size(); ++row) {
        const MidiTrackInfo& track = *tracks[row];
        const TrackImportSettings* settings = nullptr;
        for (const TrackImportSettings& candidate : m_wizard->profile.tracks) {
            if (candidate.trackIndex == track.index) {
                settings = &candidate;
                break;
            }
        }

        auto* enabledCheck = new QCheckBox(m_table);
        enabledCheck->setChecked(settings ? settings->enabled : true);
        auto* checkContainer = new QWidget(m_table);
        auto* checkLayout = new QHBoxLayout(checkContainer);
        checkLayout->setContentsMargins(0, 0, 0, 0);
        checkLayout->setAlignment(Qt::AlignCenter);
        checkLayout->addWidget(enabledCheck);
        m_table->setCellWidget(row, 0, checkContainer);

        auto* indexItem = new QTableWidgetItem(QString::number(track.index));
        indexItem->setFlags(Qt::ItemIsEnabled);
        indexItem->setData(Qt::UserRole, track.index);
        m_table->setItem(row, 1, indexItem);

        QString name = track.name;
        if (!track.instrumentName.isEmpty()) {
            name += name.isEmpty() ? track.instrumentName : " / " + track.instrumentName;
        }
        if (track.isPercussion) {
            name += name.isEmpty() ? tr("(channel 10)") : " " + tr("(channel 10)");
        }
        auto* nameItem = new QTableWidgetItem(name);
        nameItem->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(row, 2, nameItem);

        auto* roleCombo = new QComboBox(m_table);
        roleCombo->addItem(trackRoleName(TrackRole::Melody), static_cast<int>(TrackRole::Melody));
        roleCombo->addItem(trackRoleName(TrackRole::Accompaniment), static_cast<int>(TrackRole::Accompaniment));
        roleCombo->addItem(trackRoleName(TrackRole::Bass), static_cast<int>(TrackRole::Bass));
        roleCombo->addItem(trackRoleName(TrackRole::Percussion), static_cast<int>(TrackRole::Percussion));
        const TrackRole role = settings ? settings->role : track.suggestedRole;
        roleCombo->setCurrentIndex(roleCombo->findData(static_cast<int>(role)));
        m_table->setCellWidget(row, 3, roleCombo);

        auto* prioritySpin = new QSpinBox(m_table);
        prioritySpin->setRange(0, 99);
        prioritySpin->setValue(settings ? settings->priority : defaultPriorityForRole(role));
        m_table->setCellWidget(row, 4, prioritySpin);

        auto* notesItem = new QTableWidgetItem(
            QString("%1 (%2/s)").arg(track.noteCount).arg(track.notesPerSecond, 0, 'f', 1));
        notesItem->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(row, 5, notesItem);

        auto* rangeItem = new QTableWidgetItem(
            QString("%1..%2").arg(pitchName(track.minMidi), pitchName(track.maxMidi)));
        rangeItem->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(row, 6, rangeItem);

        auto* chordItem = new QTableWidgetItem(QString::number(track.maxChordSize));
        chordItem->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(row, 7, chordItem);

        auto* listenButton = new QToolButton(m_table);
        listenButton->setAutoRaise(true);
        connect(listenButton, &QToolButton::clicked, this, [this, trackIndex = track.index]() {
            SongPreview& preview = m_wizard->preview;
            preview.playingTrack() == trackIndex ? preview.stop() : preview.playTrack(trackIndex);
        });
        m_table->setCellWidget(row, 8, listenButton);
    }
    updateListenButtons();
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
}

bool TracksPage::validatePage()
{
    QVector<TrackImportSettings> settings;
    bool anyEnabled = false;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        TrackImportSettings entry;
        entry.trackIndex = m_table->item(row, 1)->data(Qt::UserRole).toInt();
        auto* checkContainer = m_table->cellWidget(row, 0);
        auto* enabledCheck = checkContainer->findChild<QCheckBox*>();
        entry.enabled = enabledCheck && enabledCheck->isChecked();
        auto* roleCombo = qobject_cast<QComboBox*>(m_table->cellWidget(row, 3));
        entry.role = static_cast<TrackRole>(roleCombo->currentData().toInt());
        auto* prioritySpin = qobject_cast<QSpinBox*>(m_table->cellWidget(row, 4));
        entry.priority = prioritySpin->value();
        anyEnabled = anyEnabled || entry.enabled;
        settings.push_back(entry);
    }
    if (!anyEnabled) {
        QMessageBox::warning(this, tr("No tracks"), tr("Enable at least one track."));
        return false;
    }
    m_wizard->profile.tracks = settings;
    m_wizard->hasQuantized = false;
    return true;
}

// ---------------------------------------------------------------- RangePage

RangePage::RangePage(MidiImportWizard* wizard)
    : m_wizard(wizard)
{
    setTitle(tr("Song sections"));
    setSubTitle(tr("Choose one or more sections (in seconds) to be concatenated into the track. The MIDI markers can help you find them."));

    auto* layout = new QHBoxLayout(this);

    auto* leftLayout = new QVBoxLayout();
    m_rangesTable = new QTableWidget(this);
    m_rangesTable->setColumnCount(2);
    m_rangesTable->setHorizontalHeaderLabels({tr("Start (s)"), tr("End (s)")});
    m_rangesTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_rangesTable->verticalHeader()->setVisible(false);
    leftLayout->addWidget(m_rangesTable, 1);

    auto* buttonsRow = new QHBoxLayout();
    auto* addButton = new QPushButton(tr("Add section"), this);
    auto* removeButton = new QPushButton(tr("Remove selected"), this);
    auto* uniqueButton = new QPushButton(tr("Unique bars only"), this);
    uniqueButton->setToolTip(
        tr("Omits bars (using the file's time signature) that repeat an earlier passage (≥90% identical, reprise ≥8 bars behind). Short echoes and bridges stay; reprise tails are removed."));
    buttonsRow->addWidget(addButton);
    buttonsRow->addWidget(removeButton);
    buttonsRow->addWidget(uniqueButton);
    buttonsRow->addStretch(1);
    leftLayout->addLayout(buttonsRow);
    m_uniqueHintLabel = new QLabel(this);
    m_uniqueHintLabel->setStyleSheet("color: palette(mid);");
    m_uniqueHintLabel->setWordWrap(true);
    leftLayout->addWidget(m_uniqueHintLabel);
    layout->addLayout(leftLayout, 3);

    auto* rightLayout = new QVBoxLayout();
    rightLayout->addWidget(new QLabel(tr("MIDI markers:"), this));
    m_markersList = new QListWidget(this);
    rightLayout->addWidget(m_markersList, 1);
    layout->addLayout(rightLayout, 2);

    connect(addButton, &QPushButton::clicked, this, [this]() {
        addRange(0.0, m_wizard->song.totalMs / 1000.0);
    });
    connect(removeButton, &QPushButton::clicked, this, [this]() {
        const int row = m_rangesTable->currentRow();
        if (row >= 0) {
            m_rangesTable->removeRow(row);
        }
    });
    connect(uniqueButton, &QPushButton::clicked, this, [this]() {
        applyUniqueBars();
    });
}

void RangePage::applyUniqueBars()
{
    QVector<int> enabled;
    for (const TrackImportSettings& settings : m_wizard->profile.tracks) {
        if (settings.enabled && settings.role != TrackRole::Percussion) {
            enabled.push_back(settings.trackIndex);
        }
    }
    if (enabled.isEmpty()) {
        for (const TrackImportSettings& settings : m_wizard->profile.tracks) {
            if (settings.enabled) {
                enabled.push_back(settings.trackIndex);
            }
        }
    }
    const int divisor = std::max(1, m_wizard->profile.gridDivisor);
    const auto suggested = suggestUniqueBarRangesMs(m_wizard->song, enabled, divisor);
    if (suggested.isEmpty()) {
        QMessageBox::information(this, tr("Unique bars"),
            tr("Could not detect any bars to filter."));
        return;
    }
    m_rangesTable->setRowCount(0);
    double keptMs = 0.0;
    for (const auto& range : suggested) {
        addRange(range.first / 1000.0, range.second / 1000.0);
        keptMs += range.second - range.first;
    }
    const double total = std::max(1.0, m_wizard->song.totalMs);
    m_uniqueHintLabel->setText(
        tr("%n section(s) without repeated bars (~%1% of the original duration).", nullptr, suggested.size())
            .arg(qRound(100.0 * keptMs / total)));
}

void RangePage::addRange(double startSeconds, double endSeconds)
{
    const int row = m_rangesTable->rowCount();
    m_rangesTable->insertRow(row);
    for (int column = 0; column < 2; ++column) {
        auto* spin = new QDoubleSpinBox(m_rangesTable);
        spin->setDecimals(3);
        spin->setRange(0.0, m_wizard->song.totalMs / 1000.0 + 1.0);
        spin->setValue(column == 0 ? startSeconds : endSeconds);
        m_rangesTable->setCellWidget(row, column, spin);
    }
}

void RangePage::initializePage()
{
    m_rangesTable->setRowCount(0);
    if (m_uniqueHintLabel) {
        m_uniqueHintLabel->clear();
    }
    if (m_wizard->profile.ranges.isEmpty()) {
        addRange(0.0, m_wizard->song.totalMs / 1000.0);
    } else {
        for (const TimeRangeMs& range : m_wizard->profile.ranges) {
            addRange(range.startMs / 1000.0, range.endMs / 1000.0);
        }
    }

    m_markersList->clear();
    for (const MidiMarker& marker : m_wizard->song.markers) {
        m_markersList->addItem(QString("%1  %2").arg(formatSeconds(marker.ms), marker.text));
    }
    if (m_wizard->song.markers.isEmpty()) {
        m_markersList->addItem(tr("(no markers in the file)"));
    }
}

bool RangePage::validatePage()
{
    QVector<TimeRangeMs> ranges;
    for (int row = 0; row < m_rangesTable->rowCount(); ++row) {
        auto* startSpin = qobject_cast<QDoubleSpinBox*>(m_rangesTable->cellWidget(row, 0));
        auto* endSpin = qobject_cast<QDoubleSpinBox*>(m_rangesTable->cellWidget(row, 1));
        const double startMs = startSpin->value() * 1000.0;
        const double endMs = endSpin->value() * 1000.0;
        if (endMs <= startMs) {
            QMessageBox::warning(this, tr("Invalid section"),
                tr("The section on row %1 ends before it starts.").arg(row + 1));
            return false;
        }
        ranges.push_back({startMs, endMs});
    }
    if (ranges.isEmpty()) {
        QMessageBox::warning(this, tr("No sections"), tr("Add at least one section."));
        return false;
    }
    // A single range covering everything is the same as the whole song.
    if (ranges.size() == 1 && ranges[0].startMs <= 0.0 && ranges[0].endMs >= m_wizard->song.totalMs) {
        ranges.clear();
    }
    m_wizard->profile.ranges = ranges;
    m_wizard->hasQuantized = false;
    return true;
}

// -------------------------------------------------------------- SettingsPage

SettingsPage::SettingsPage(MidiImportWizard* wizard)
    : m_wizard(wizard)
{
    setTitle(tr("Track settings"));
    setSubTitle(tr("Adjust rhythm, transposition, percussion and circuit geometry."));

    auto* layout = new QFormLayout(this);

    auto* gridRow = new QHBoxLayout();
    m_gridCombo = new QComboBox(this);
    m_gridCombo->addItem(tr("Sixteenth note (1/16)"), 4);
    m_gridCombo->addItem(tr("Eighth note (1/8)"), 2);
    m_gridCombo->addItem(tr("Eighth-note triplet (1/12)"), 3);
    m_gridCombo->addItem(tr("Thirty-second note (1/32)"), 8);
    m_gridHintLabel = new QLabel(this);
    m_gridHintLabel->setStyleSheet("color: palette(mid);");
    gridRow->addWidget(m_gridCombo);
    gridRow->addWidget(m_gridHintLabel, 1);
    layout->addRow(tr("Rhythmic grid:"), gridRow);

    m_msPerTileSpin = new QSpinBox(this);
    m_msPerTileSpin->setRange(1, 5000);
    m_msPerTileSpin->setSuffix(tr(" ms"));
    m_msPerTileSpin->setToolTip(
        tr("Playback speed (ms per rail). The musical grid comes from the MIDI ticks + divisor; changing this neither merges nor spreads notes. Suggestion: 60000/BPM/divisor (grid BPM)."));
    layout->addRow(tr("Time per tile (playback):"), m_msPerTileSpin);

    auto* transposeRow = new QHBoxLayout();
    m_transposeSpin = new QSpinBox(this);
    m_transposeSpin->setRange(-48, 48);
    m_suggestTransposeButton = new QPushButton(tr("Suggest"), this);
    m_suggestTransposeButton->setToolTip(
        tr("Maximizes the notes in range, weighing Melody>Bass>Accompaniment and favoring the melody in the upper third (61..73)."));
    transposeRow->addWidget(m_transposeSpin);
    transposeRow->addWidget(m_suggestTransposeButton);
    transposeRow->addStretch(1);
    layout->addRow(tr("Transposition (semitones):"), transposeRow);

    m_foldCheck = new QCheckBox(tr("Fold octaves to fit C3..C#5"), this);
    m_foldCheck->setChecked(true);
    m_foldCheck->setToolTip(
        tr("Shifts the whole phrase by octaves when that makes every note fit; whatever is still outside is folded into the octave that best preserves the melody contour."));
    layout->addRow(QString(), m_foldCheck);

    m_outerVoicesCheck = new QCheckBox(tr("Melody and bass only (highest + lowest per step)"), this);
    m_outerVoicesCheck->setToolTip(
        tr("Drops inner voices from the raw MIDI (before folding): each step keeps the top of the Melody and the bottom of the Bass (piano RH/LH). Octave doublings (±12/±24) are collapsed. The bass folds towards C3."));
    layout->addRow(QString(), m_outerVoicesCheck);

    m_maxNotesSpin = new QSpinBox(this);
    m_maxNotesSpin->setRange(1, 12);
    layout->addRow(tr("Maximum notes per step:"), m_maxNotesSpin);

    m_kickCheck = new QCheckBox(tr("Kick (GM 35/36) becomes Big drum"), this);
    m_snareCheck = new QCheckBox(tr("Snare (GM 38/40) becomes Boo-in-the-box"), this);
    layout->addRow(tr("Percussion:"), m_kickCheck);
    layout->addRow(QString(), m_snareCheck);

    m_geometryCombo = new QComboBox(this);
    m_geometryCombo->addItem(tr("Linear"), static_cast<int>(TrackGeometry::Linear));
    m_geometryCombo->addItem(tr("Rectangular loop"), static_cast<int>(TrackGeometry::Rectangular));
    m_geometryCombo->addItem(tr("Zigzag"), static_cast<int>(TrackGeometry::Zigzag));
    layout->addRow(tr("Geometry:"), m_geometryCombo);

    auto* squarenessRow = new QHBoxLayout();
    m_squarenessSlider = new QSlider(Qt::Horizontal, this);
    m_squarenessSlider->setRange(0, 100);
    m_squarenessSlider->setValue(100);
    m_squarenessLabel = new QLabel(tr("square"), this);
    squarenessRow->addWidget(m_squarenessSlider, 1);
    squarenessRow->addWidget(m_squarenessLabel);
    layout->addRow(tr("Rectangle shape:"), squarenessRow);

    m_aspectSpin = new QDoubleSpinBox(this);
    m_aspectSpin->setRange(0.3, 4.0);
    m_aspectSpin->setSingleStep(0.1);
    m_aspectSpin->setValue(1.0);
    layout->addRow(tr("Zigzag aspect ratio (W/H):"), m_aspectSpin);

    m_rowGapSpin = new QSpinBox(this);
    m_rowGapSpin->setRange(5, 12);
    m_rowGapSpin->setValue(7);
    layout->addRow(tr("Zigzag row spacing:"), m_rowGapSpin);

    m_pinwheelDepthSpin = new QSpinBox(this);
    m_pinwheelDepthSpin->setRange(0, 4);
    m_pinwheelDepthSpin->setValue(1);
    m_pinwheelDepthSpin->setToolTip(
        tr("The free spots around the lasers, on both sides of the track, are used first; pinwheels are only added once they run out. 0 forbids pinwheels."));
    layout->addRow(tr("Maximum pinwheel nesting:"), m_pinwheelDepthSpin);

    layout->addRow(tr("Listen:"), new SongPreviewBar(&m_wizard->preview, this));

    connect(m_gridCombo, &QComboBox::currentIndexChanged, this, [this]() {
        const int divisor = m_gridCombo->currentData().toInt();
        const double gridBpm = suggestGridBpm(m_wizard->song);
        m_msPerTileSpin->setValue(msPerTileFromBpm(gridBpm, divisor));
        if (m_gridHintLabel) {
            m_gridHintLabel->setText(
                tr("playback · BPM %1").arg(gridBpm, 0, 'f', 1));
        }
    });
    connect(m_suggestTransposeButton, &QPushButton::clicked, this, [this]() {
        QVector<int> melodicTracks;
        QHash<int, TrackRole> rolesByTrack;
        for (const TrackImportSettings& settings : m_wizard->profile.tracks) {
            if (settings.enabled && settings.role != TrackRole::Percussion) {
                melodicTracks.push_back(settings.trackIndex);
                rolesByTrack.insert(settings.trackIndex, settings.role);
            }
        }
        m_transposeSpin->setValue(
            suggestTranspose(m_wizard->song.notes, melodicTracks, rolesByTrack));
    });
    connect(m_geometryCombo, &QComboBox::currentIndexChanged, this, [this]() {
        updateGeometryControls();
    });
    connect(m_squarenessSlider, &QSlider::valueChanged, this, [this](int value) {
        m_squarenessLabel->setText(value >= 66 ? tr("square") : value >= 33 ? tr("intermediate") : tr("flat"));
    });

    // The settings that change the sound.
    connect(m_gridCombo, &QComboBox::currentIndexChanged, this, &SettingsPage::updatePreview);
    for (QSpinBox* spin : {m_msPerTileSpin, m_transposeSpin, m_maxNotesSpin}) {
        connect(spin, &QSpinBox::valueChanged, this, &SettingsPage::updatePreview);
    }
    for (QCheckBox* check : {m_foldCheck, m_outerVoicesCheck, m_kickCheck, m_snareCheck}) {
        connect(check, &QCheckBox::toggled, this, &SettingsPage::updatePreview);
    }
}

void SettingsPage::updatePreview()
{
    m_wizard->preview.setProfile(currentProfile());
}

void SettingsPage::updateGeometryControls()
{
    const auto geometry = static_cast<TrackGeometry>(m_geometryCombo->currentData().toInt());
    m_squarenessSlider->setEnabled(geometry == TrackGeometry::Rectangular);
    m_aspectSpin->setEnabled(geometry == TrackGeometry::Zigzag);
    m_rowGapSpin->setEnabled(geometry == TrackGeometry::Zigzag);
}

QVector<int> SettingsPage::enabledTrackIndexes() const
{
    QVector<int> enabledTracks;
    for (const TrackImportSettings& settings : m_wizard->profile.tracks) {
        if (settings.enabled) {
            enabledTracks.push_back(settings.trackIndex);
        }
    }
    return enabledTracks;
}

void SettingsPage::applySuggestedGrid()
{
    const int divisor = suggestGridDivisor(m_wizard->song, enabledTrackIndexes());
    const double gridBpm = suggestGridBpm(m_wizard->song);
    m_wizard->profile.gridDivisor = divisor;
    m_wizard->profile.msPerTile = msPerTileFromBpm(gridBpm, divisor);

    {
        const QSignalBlocker blocker(m_gridCombo);
        const int index = m_gridCombo->findData(divisor);
        if (index >= 0) {
            m_gridCombo->setCurrentIndex(index);
        }
    }
    m_msPerTileSpin->setValue(m_wizard->profile.msPerTile);
    m_gridHintLabel->setText(
        tr("suggested · BPM %1 · %2 ms/tile")
            .arg(gridBpm, 0, 'f', 1)
            .arg(m_wizard->profile.msPerTile));
}

void SettingsPage::initializePage()
{
    const ImportProfile& profile = m_wizard->profile;
    m_transposeSpin->setValue(profile.transpose);
    m_foldCheck->setChecked(profile.foldToRange);
    m_outerVoicesCheck->setChecked(profile.outerVoicesOnly);
    m_maxNotesSpin->setValue(profile.maxNotesPerStep);
    m_kickCheck->setChecked(profile.mapKick);
    m_snareCheck->setChecked(profile.mapSnare);
    m_geometryCombo->setCurrentIndex(
        m_geometryCombo->findData(static_cast<int>(profile.geometry)));
    m_squarenessSlider->setValue(static_cast<int>(profile.rectSquareness * 100));
    m_aspectSpin->setValue(profile.zigzagAspect);
    m_rowGapSpin->setValue(profile.zigzagRowGap);
    m_pinwheelDepthSpin->setValue(profile.maxPinwheelDepth);
    updateGeometryControls();

    // Auto-suggest the grid from the currently enabled tracks, but keep the
    // user's choice while those tracks stay the same.
    if (m_wizard->gridSuggestedFor != enabledTrackIndexes()) {
        applySuggestedGrid();
        m_wizard->gridSuggestedFor = enabledTrackIndexes();
    } else {
        {
            const QSignalBlocker blocker(m_gridCombo);
            m_gridCombo->setCurrentIndex(m_gridCombo->findData(profile.gridDivisor));
        }
        m_msPerTileSpin->setValue(profile.msPerTile);
    }
    updatePreview();
}

ImportProfile SettingsPage::currentProfile() const
{
    ImportProfile profile = m_wizard->profile;
    profile.gridDivisor = m_gridCombo->currentData().toInt();
    profile.msPerTile = m_msPerTileSpin->value();
    profile.transpose = m_transposeSpin->value();
    profile.foldToRange = m_foldCheck->isChecked();
    profile.outerVoicesOnly = m_outerVoicesCheck->isChecked();
    profile.maxNotesPerStep = m_maxNotesSpin->value();
    profile.mapKick = m_kickCheck->isChecked();
    profile.mapSnare = m_snareCheck->isChecked();
    profile.geometry = static_cast<TrackGeometry>(m_geometryCombo->currentData().toInt());
    profile.rectSquareness = m_squarenessSlider->value() / 100.0;
    profile.zigzagAspect = m_aspectSpin->value();
    profile.zigzagRowGap = m_rowGapSpin->value();
    profile.maxPinwheelDepth = m_pinwheelDepthSpin->value();
    return profile;
}

bool SettingsPage::validatePage()
{
    m_wizard->profile = currentProfile();
    m_wizard->hasQuantized = false;
    return true;
}

// ---------------------------------------------------- QuantizationPreviewPage

QuantizationPreviewPage::QuantizationPreviewPage(MidiImportWizard* wizard)
    : m_wizard(wizard)
{
    setTitle(tr("Rhythm preview"));
    setSubTitle(tr("Check the quantization (density per step and dropped notes) before generating the track. Go back to the settings to adjust grid, tempo or polyphony."));

    auto* layout = new QVBoxLayout(this);
    m_busyBar = new QProgressBar(this);
    m_busyBar->setRange(0, 0);
    m_busyBar->setTextVisible(true);
    m_busyBar->setFormat(tr("Quantizing the MIDI…"));
    m_busyBar->hide();
    layout->addWidget(m_busyBar);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setWordWrap(true);
    m_summaryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_summaryLabel);

    layout->addWidget(new SongPreviewBar(&m_wizard->preview, this));

    m_heatmap = new QuantizationPreviewWidget(this);
    layout->addWidget(m_heatmap, 2);

    m_reportEdit = new QPlainTextEdit(this);
    m_reportEdit->setReadOnly(true);
    layout->addWidget(m_reportEdit, 1);
}

void QuantizationPreviewPage::initializePage()
{
    m_ready = false;
    emit completeChanged();
    m_summaryLabel->setText(tr("Quantizing the MIDI and building the rhythm preview…"));
    m_reportEdit->clear();
    m_busyBar->show();
    QTimer::singleShot(0, this, [this]() {
        refreshPreview();
    });
}

bool QuantizationPreviewPage::isComplete() const
{
    return m_ready;
}

void QuantizationPreviewPage::refreshPreview()
{
    const MidiSong song = m_wizard->song;
    const ImportProfile profile = m_wizard->profile;

    struct Outcome {
        QuantizedSong quantized;
        QuantizationPreviewStats stats;
    };

    const Outcome outcome = runWithBusyProgress<Outcome>(
        wizard(),
        tr("Rhythm preview"),
        tr("Quantizing notes and building the density map…"),
        [song, profile]() {
            Outcome result;
            result.quantized = quantizeSong(song, profile);
            result.stats = buildQuantizationPreviewStats(
                result.quantized, profile.msPerTile, profile.maxNotesPerStep);
            return result;
        });

    m_wizard->quantized = outcome.quantized;
    m_wizard->hasQuantized = true;
    const QuantizationPreviewStats& stats = outcome.stats;
    m_ready = stats.totalNotes > 0;
    m_busyBar->hide();

    if (!m_ready) {
        m_summaryLabel->setText(tr("No notes left after quantization. Go back and enable tracks/sections or adjust the grid."));
        m_heatmap->setPreview(stats, m_wizard->profile.maxNotesPerStep);
        m_reportEdit->setPlainText(QString());
        emit completeChanged();
        return;
    }

    m_summaryLabel->setText(tr("Steps with notes: %1 | Tiles: %2 | Notes: %3 | Dropped: %4\nMax. polyphony: %5 | Polyphonic steps: %6% | Average top: MIDI %7 | Octave doublings: %8\nOrnaments removed: %9 | Pedal/tremolo merged: %10 | Steps above the cap (%11): %12 | Duration: %13s @ %14 ms/tile")
            .arg(stats.stepsWithNotes)
            .arg(stats.tileCount)
            .arg(stats.totalNotes)
            .arg(stats.droppedNotes)
            .arg(stats.maxPolyphony)
            .arg(stats.polyStepPercent, 0, 'f', 0)
            .arg(stats.avgTopMidi, 0, 'f', 1)
            .arg(stats.octaveDoubleSteps)
            .arg(stats.ornamentDrops)
            .arg(stats.pedalMergeDrops)
            .arg(m_wizard->profile.maxNotesPerStep)
            .arg(stats.stepsOverCap)
            .arg(stats.durationSeconds, 0, 'f', 1)
            .arg(m_wizard->profile.msPerTile));

    m_heatmap->setPreview(stats, m_wizard->profile.maxNotesPerStep);

    QStringList report;
    if (stats.droppedNotes == 0) {
        report << tr("No notes dropped during quantization.");
    } else {
        report << tr("Dropped during quantization (%1):").arg(stats.droppedNotes);
        for (auto it = stats.dropsByReason.constBegin(); it != stats.dropsByReason.constEnd(); ++it) {
            report << QString("  %1x %2").arg(it.value()).arg(dropReasonText(it.key()));
        }
    }
    m_reportEdit->setPlainText(report.join('\n'));
    emit completeChanged();
}

// -------------------------------------------------------------- PreviewPage

PreviewPage::PreviewPage(MidiImportWizard* wizard)
    : m_wizard(wizard)
{
    setTitle(tr("Preview and save"));
    setSubTitle(tr("Check the generated track, the statistics and the dropped notes. Go back to adjust settings and generate again whenever you like."));

    auto* layout = new QVBoxLayout(this);

    auto* buttonsRow = new QHBoxLayout();
    m_regenerateButton = new QPushButton(tr("Generate again"), this);
    m_exportButton = new QPushButton(tr("Save .pktrack.json..."), this);
    buttonsRow->addWidget(m_regenerateButton);
    buttonsRow->addStretch(1);
    buttonsRow->addWidget(m_exportButton);
    layout->addLayout(buttonsRow);

    m_busyBar = new QProgressBar(this);
    m_busyBar->setRange(0, 0);
    m_busyBar->setTextVisible(true);
    m_busyBar->setFormat(tr("Generating the track…"));
    m_busyBar->hide();
    layout->addWidget(m_busyBar);

    m_statsLabel = new QLabel(this);
    m_statsLabel->setWordWrap(true);
    m_statsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_statsLabel);

    m_scrollArea = new QScrollArea(this);
    m_canvas = new GridCanvas(&m_previewModel, this);
    m_scrollArea->setWidget(m_canvas);
    m_scrollArea->setWidgetResizable(false);
    layout->addWidget(m_scrollArea, 3);

    m_reportEdit = new QPlainTextEdit(this);
    m_reportEdit->setReadOnly(true);
    layout->addWidget(m_reportEdit, 1);

    connect(m_regenerateButton, &QPushButton::clicked, this, [this]() {
        regenerate();
    });
    connect(m_exportButton, &QPushButton::clicked, this, [this]() {
        exportLayout();
    });
}

void PreviewPage::initializePage()
{
    m_generated = false;
    emit completeChanged();
    m_statsLabel->setText(tr("Generating the track from the rhythm preview…"));
    m_busyBar->show();
    QTimer::singleShot(0, this, [this]() {
        regenerate();
    });
}

bool PreviewPage::isComplete() const
{
    return m_generated;
}

void PreviewPage::regenerate()
{
    m_generated = false;
    emit completeChanged();
    m_regenerateButton->setEnabled(false);
    m_exportButton->setEnabled(false);
    m_busyBar->show();

    const ImportProfile profile = m_wizard->profile;
    QuantizedSong quantized = m_wizard->hasQuantized ? m_wizard->quantized : QuantizedSong();
    const MidiSong song = m_wizard->song;
    const bool alreadyQuantized = m_wizard->hasQuantized;

    struct Outcome {
        QuantizedSong quantized;
        GenerationResult result;
        GridModel model;
        QString buildError;
    };

    const Outcome outcome = runWithBusyProgress<Outcome>(
        wizard(),
        tr("Track generation"),
        tr("Placing rails, lasers and mats…"),
        [song, profile, quantized, alreadyQuantized]() mutable {
            Outcome out;
            out.quantized = alreadyQuantized ? quantized : quantizeSong(song, profile);
            out.result = generateTrack(out.quantized, profile);
            if (out.result.ok) {
                if (!buildGridModelFromLayout(out.result.layout, &out.model, &out.buildError)) {
                    if (out.buildError.isEmpty()) {
                        out.buildError = PreviewPage::tr("Could not build the track model.");
                    }
                }
            }
            return out;
        });

    m_wizard->quantized = outcome.quantized;
    m_wizard->hasQuantized = true;
    m_wizard->result = outcome.result;
    const GenerationResult& result = m_wizard->result;
    m_regenerateButton->setEnabled(true);

    m_generated = result.ok;
    m_exportButton->setEnabled(result.ok);

    if (!result.ok) {
        m_busyBar->hide();
        m_statsLabel->setText(tr("Generation failed: %1").arg(result.error));
        m_previewModel.clear();
        m_wizard->generatedModel.clear();
        m_canvas->refreshGeometry();
        m_reportEdit->setPlainText(QString());
        emit completeChanged();
        return;
    }

    const GenerationStats& stats = result.stats;
    m_statsLabel->setText(tr("Path: %1 tiles (%2x%3) | Rails: %4 | Lasers: %5 | Mats: %6 | Percussion: %7 | Pinwheels: %8\nNotes placed: %9/%10 | Dropped: %11 | Simulated triggers: %12 | Duration: %13s @ %14 ms/tile")
            .arg(stats.pathTiles)
            .arg(stats.width)
            .arg(stats.height)
            .arg(stats.rails)
            .arg(stats.lasers)
            .arg(stats.mats)
            .arg(stats.percussion)
            .arg(stats.pinwheels)
            .arg(stats.placedNotes)
            .arg(stats.totalNotes)
            .arg(result.dropped.size())
            .arg(stats.simulatedEvents)
            .arg(stats.durationSeconds, 0, 'f', 1)
            .arg(m_wizard->profile.msPerTile));

    if (outcome.buildError.isEmpty()) {
        m_previewModel = std::move(outcome.model);
        m_wizard->generatedModel = m_previewModel;
    } else {
        m_previewModel.clear();
        m_wizard->generatedModel.clear();
    }
    m_canvas->setCurrentLayer(0);
    m_canvas->setInitialDirection(result.layout.initialDirection);
    m_canvas->setHeadOnLaserIds(m_previewModel.headOnLaserIds(result.layout.initialDirection));
    m_canvas->refreshGeometry();

    QStringList report;
    for (const QString& warning : result.warnings) {
        report << tr("WARNING: %1").arg(warning);
    }
    if (!result.dropped.isEmpty()) {
        report << tr("Dropped notes (%1):").arg(result.dropped.size());
        QMap<DropReason, int> byReason;
        for (const DroppedNote& note : result.dropped) {
            ++byReason[note.reason];
        }
        for (auto it = byReason.constBegin(); it != byReason.constEnd(); ++it) {
            report << QString("  %1x %2").arg(it.value()).arg(dropReasonText(it.key()));
        }
        const int detailLimit = 50;
        int listed = 0;
        for (const DroppedNote& note : result.dropped) {
            if (listed >= detailLimit) {
                report << tr("  ... and %1 more").arg(result.dropped.size() - detailLimit);
                break;
            }
            report << QString("  step %1: %2 (%3)").arg(note.step).arg(pitchName(note.midi), dropReasonText(note.reason));
            ++listed;
        }
    }
    if (report.isEmpty()) {
        report << tr("No warnings: every note was placed and the simulation matches.");
    }
    m_reportEdit->setPlainText(report.join('\n'));
    m_busyBar->hide();

    emit completeChanged();
}

QString PreviewPage::saveToFile()
{
    QString suggested;
    if (!m_wizard->song.path.isEmpty()) {
        const QFileInfo info(m_wizard->song.path);
        suggested = info.absolutePath() + "/" + info.completeBaseName() + ".pktrack.json";
    }
#ifdef Q_OS_WASM
    const QString path = WebFiles::temporaryPath(
        suggested.isEmpty() ? QStringLiteral("track.pktrack.json") : suggested);
#else
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save track"), suggested, tr("Music track layout (*.pktrack.json);;JSON (*.json)"));
#endif
    if (path.isEmpty()) {
        return QString();
    }
    QString error;
    if (!saveLayoutFile(m_wizard->result.layout, path, &error)) {
        QMessageBox::warning(this, tr("Save failed"), error);
        return QString();
    }
#ifdef Q_OS_WASM
    WebFiles::download(path);
#endif
    return path;
}

void PreviewPage::exportLayout()
{
    const QString path = saveToFile();
    if (!path.isEmpty()) {
#ifdef Q_OS_WASM
        // The path is inside the in-memory filesystem and means nothing to the user.
        const QString shown = QFileInfo(path).fileName();
#else
        const QString shown = path;
#endif
        QMessageBox::information(this, tr("Track saved"), tr("Layout saved to:\n%1").arg(shown));
    }
}
