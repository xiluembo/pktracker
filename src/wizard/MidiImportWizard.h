// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridModel.h"
#include "generator/ImportProfile.h"
#include "generator/NoteMapping.h"
#include "generator/TrackGenerator.h"
#include "midi/MidiSong.h"
#include "preview/SongPreview.h"

#include <QtCore/QCoreApplication>
#include <QtWidgets/QWizard>
#include <QtWidgets/QWizardPage>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QTableWidget;
class GridCanvas;
class QuantizationPreviewWidget;

class MidiImportWizard : public QWizard {
    Q_DECLARE_TR_FUNCTIONS(MidiImportWizard)

public:
    explicit MidiImportWizard(QWidget* parent = nullptr);

    void accept() override;

    MidiSong song;
    ImportProfile profile;
    QuantizedSong quantized;
    bool hasQuantized = false;
    // Enabled tracks the rhythmic grid was last suggested for (empty = never).
    QVector<int> gridSuggestedFor;
    GenerationResult result;
    GridModel generatedModel;
    SongPreview preview;
};

class FilePage : public QWizardPage {
    Q_DECLARE_TR_FUNCTIONS(FilePage)

public:
    explicit FilePage(MidiImportWizard* wizard);

    bool isComplete() const override;
    bool validatePage() override;

private:
    void browse();

    MidiImportWizard* m_wizard = nullptr;
    QLineEdit* m_pathEdit = nullptr;
    QLabel* m_summaryLabel = nullptr;
    bool m_loaded = false;
};

class TracksPage : public QWizardPage {
    Q_DECLARE_TR_FUNCTIONS(TracksPage)

public:
    explicit TracksPage(MidiImportWizard* wizard);

    void initializePage() override;
    bool validatePage() override;

private:
    void updateListenButtons();

    MidiImportWizard* m_wizard = nullptr;
    QTableWidget* m_table = nullptr;
};

class RangePage : public QWizardPage {
    Q_DECLARE_TR_FUNCTIONS(RangePage)

public:
    explicit RangePage(MidiImportWizard* wizard);

    void initializePage() override;
    bool validatePage() override;

private:
    void addRange(double startSeconds, double endSeconds);
    void applyUniqueBars();

    MidiImportWizard* m_wizard = nullptr;
    QTableWidget* m_rangesTable = nullptr;
    QListWidget* m_markersList = nullptr;
    QLabel* m_uniqueHintLabel = nullptr;
};

class SettingsPage : public QWizardPage {
    Q_DECLARE_TR_FUNCTIONS(SettingsPage)

public:
    explicit SettingsPage(MidiImportWizard* wizard);

    void initializePage() override;
    bool validatePage() override;

private:
    void updateGeometryControls();
    void applySuggestedGrid();
    ImportProfile currentProfile() const;
    void updatePreview();
    QVector<int> enabledTrackIndexes() const;

    MidiImportWizard* m_wizard = nullptr;
    QSpinBox* m_msPerTileSpin = nullptr;
    QComboBox* m_gridCombo = nullptr;
    QLabel* m_gridHintLabel = nullptr;
    QSpinBox* m_transposeSpin = nullptr;
    QPushButton* m_suggestTransposeButton = nullptr;
    QCheckBox* m_foldCheck = nullptr;
    QCheckBox* m_outerVoicesCheck = nullptr;
    QSpinBox* m_maxNotesSpin = nullptr;
    QCheckBox* m_kickCheck = nullptr;
    QCheckBox* m_snareCheck = nullptr;
    QComboBox* m_geometryCombo = nullptr;
    QSlider* m_squarenessSlider = nullptr;
    QLabel* m_squarenessLabel = nullptr;
    QDoubleSpinBox* m_aspectSpin = nullptr;
    QSpinBox* m_rowGapSpin = nullptr;
    QSpinBox* m_pinwheelDepthSpin = nullptr;
};

class QuantizationPreviewPage : public QWizardPage {
    Q_DECLARE_TR_FUNCTIONS(QuantizationPreviewPage)

public:
    explicit QuantizationPreviewPage(MidiImportWizard* wizard);

    void initializePage() override;
    bool isComplete() const override;

private:
    void refreshPreview();

    MidiImportWizard* m_wizard = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QuantizationPreviewWidget* m_heatmap = nullptr;
    QPlainTextEdit* m_reportEdit = nullptr;
    QProgressBar* m_busyBar = nullptr;
    bool m_ready = false;
};

class PreviewPage : public QWizardPage {
    Q_DECLARE_TR_FUNCTIONS(PreviewPage)

public:
    explicit PreviewPage(MidiImportWizard* wizard);

    void initializePage() override;
    bool isComplete() const override;

private:
    void regenerate();
    void exportLayout();
    QString saveToFile();

    MidiImportWizard* m_wizard = nullptr;
    GridModel m_previewModel;
    GridCanvas* m_canvas = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    QLabel* m_statsLabel = nullptr;
    QPlainTextEdit* m_reportEdit = nullptr;
    QPushButton* m_regenerateButton = nullptr;
    QPushButton* m_exportButton = nullptr;
    QProgressBar* m_busyBar = nullptr;
    bool m_generated = false;
};
