// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridModel.h"
#include "LayoutSerializer.h"
#include "generator/ImportProfile.h"
#include "generator/NoteMapping.h"
#include "generator/TrackGenerator.h"
#include "midi/MidiSong.h"
#include "preview/SongPreview.h"

#include <QtCore/QObject>
#include <QtCore/QUrl>
#include <QtCore/QVariantList>

class PlannerSession;

class MidiImportController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasSong READ hasSong NOTIFY songChanged)
    Q_PROPERTY(QString songSummary READ songSummary NOTIFY songChanged)
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY tracksChanged)
    Q_PROPERTY(int msPerTile READ msPerTile WRITE setMsPerTile NOTIFY profileChanged)
    Q_PROPERTY(int gridDivisor READ gridDivisor WRITE setGridDivisor NOTIFY profileChanged)
    Q_PROPERTY(int transpose READ transpose WRITE setTranspose NOTIFY profileChanged)
    Q_PROPERTY(bool foldToRange READ foldToRange WRITE setFoldToRange NOTIFY profileChanged)
    Q_PROPERTY(bool outerVoicesOnly READ outerVoicesOnly WRITE setOuterVoicesOnly NOTIFY profileChanged)
    Q_PROPERTY(int maxNotesPerStep READ maxNotesPerStep WRITE setMaxNotesPerStep NOTIFY profileChanged)
    Q_PROPERTY(bool mapKick READ mapKick WRITE setMapKick NOTIFY profileChanged)
    Q_PROPERTY(bool mapSnare READ mapSnare WRITE setMapSnare NOTIFY profileChanged)
    Q_PROPERTY(int geometry READ geometry WRITE setGeometry NOTIFY profileChanged)
    Q_PROPERTY(double rectSquareness READ rectSquareness WRITE setRectSquareness NOTIFY profileChanged)
    Q_PROPERTY(double zigzagAspect READ zigzagAspect WRITE setZigzagAspect NOTIFY profileChanged)
    Q_PROPERTY(int zigzagRowGap READ zigzagRowGap WRITE setZigzagRowGap NOTIFY profileChanged)
    Q_PROPERTY(int maxPinwheelDepth READ maxPinwheelDepth WRITE setMaxPinwheelDepth NOTIFY profileChanged)
    Q_PROPERTY(QString quantizationReport READ quantizationReport NOTIFY generationChanged)
    Q_PROPERTY(QString generationReport READ generationReport NOTIFY generationChanged)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY generationChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(SongPreview* preview READ preview CONSTANT)

public:
    explicit MidiImportController(QObject* parent = nullptr);

    bool hasSong() const;
    QString songSummary() const;
    QVariantList tracks() const;
    int msPerTile() const;
    void setMsPerTile(int value);
    int gridDivisor() const;
    void setGridDivisor(int value);
    int transpose() const;
    void setTranspose(int value);
    bool foldToRange() const;
    void setFoldToRange(bool value);
    bool outerVoicesOnly() const;
    void setOuterVoicesOnly(bool value);
    int maxNotesPerStep() const;
    void setMaxNotesPerStep(int value);
    bool mapKick() const;
    void setMapKick(bool value);
    bool mapSnare() const;
    void setMapSnare(bool value);
    int geometry() const;
    void setGeometry(int value);
    double rectSquareness() const;
    void setRectSquareness(double value);
    double zigzagAspect() const;
    void setZigzagAspect(double value);
    int zigzagRowGap() const;
    void setZigzagRowGap(int value);
    int maxPinwheelDepth() const;
    void setMaxPinwheelDepth(int value);
    QString quantizationReport() const;
    QString generationReport() const;
    bool hasResult() const;
    bool busy() const;
    SongPreview* preview();

    Q_INVOKABLE bool loadMidi(const QString& path);
    Q_INVOKABLE bool loadMidiUrl(const QUrl& url);
    Q_INVOKABLE void setTrackEnabled(int trackIndex, bool enabled);
    Q_INVOKABLE void setTrackRole(int trackIndex, int role);
    Q_INVOKABLE void setTrackPriority(int trackIndex, int priority);
    Q_INVOKABLE void suggestDefaults();
    Q_INVOKABLE bool quantize();
    Q_INVOKABLE bool generate();
    Q_INVOKABLE bool applyToSession(PlannerSession* session);
    TrackLayout resultLayout() const;
    GridModel takeGeneratedModel();
    const GenerationResult& result() const;

signals:
    void songChanged();
    void tracksChanged();
    void profileChanged();
    void generationChanged();
    void busyChanged();
    void errorOccurred(const QString& message);

private:
    void setBusy(bool busy);
    // Discards the quantization and the generated track of an older profile.
    void invalidateResults();
    TrackImportSettings* findTrackSettings(int trackIndex);
    void rebuildTrackList();

    MidiSong m_song;
    ImportProfile m_profile;
    QuantizedSong m_quantized;
    bool m_hasQuantized = false;
    GenerationResult m_result;
    GridModel m_generatedModel;
    QString m_quantizationReport;
    QString m_generationReport;
    QVariantList m_tracks;
    bool m_busy = false;
    SongPreview m_preview;
};
