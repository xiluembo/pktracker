// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MidiImportController.h"

#include "PlannerSession.h"

#include <QtCore/QHash>
#include <QtCore/QVariantMap>

#include <algorithm>

namespace {

int defaultPriorityForRole(TrackRole role)
{
    switch (role) {
    case TrackRole::Melody:
        return 0;
    case TrackRole::Bass:
        return 1;
    case TrackRole::Accompaniment:
        return 2;
    case TrackRole::Percussion:
        return 3;
    }
    return 2;
}

QString formatSeconds(double ms)
{
    const int totalSeconds = static_cast<int>(ms / 1000.0);
    return QStringLiteral("%1:%2")
        .arg(totalSeconds / 60)
        .arg(totalSeconds % 60, 2, 10, QChar('0'));
}

} // namespace

MidiImportController::MidiImportController(QObject* parent)
    : QObject(parent)
{
    // Every setter that changes the profile emits profileChanged.
    connect(this, &MidiImportController::profileChanged, this, &MidiImportController::invalidateResults);
    connect(this, &MidiImportController::profileChanged, this, [this]() {
        m_preview.setProfile(m_profile);
    });
}

bool MidiImportController::hasSong() const
{
    return !m_song.path.isEmpty();
}

QString MidiImportController::songSummary() const
{
    if (!hasSong()) {
        return tr("No MIDI loaded.");
    }
    int usableTracks = 0;
    for (const MidiTrackInfo& track : m_song.tracks) {
        if (track.noteCount > 0) {
            ++usableTracks;
        }
    }
    return tr("BPM %1 · %2 · %3 notes · %4 tracks")
        .arg(m_song.initialBpm, 0, 'f', 1)
        .arg(formatSeconds(m_song.totalMs))
        .arg(m_song.notes.size())
        .arg(usableTracks);
}

QVariantList MidiImportController::tracks() const
{
    return m_tracks;
}

int MidiImportController::msPerTile() const
{
    return m_profile.msPerTile;
}

void MidiImportController::setMsPerTile(int value)
{
    value = std::clamp(value, 1, 5000);
    if (m_profile.msPerTile == value) {
        return;
    }
    m_profile.msPerTile = value;
    emit profileChanged();
}

int MidiImportController::gridDivisor() const
{
    return m_profile.gridDivisor;
}

void MidiImportController::setGridDivisor(int value)
{
    if (m_profile.gridDivisor == value) {
        return;
    }
    m_profile.gridDivisor = value;
    // Keep the playback speed matching the tempo, as the desktop wizard does.
    if (hasSong()) {
        m_profile.msPerTile = msPerTileFromBpm(suggestGridBpm(m_song), value);
    }
    emit profileChanged();
}

int MidiImportController::transpose() const
{
    return m_profile.transpose;
}

void MidiImportController::setTranspose(int value)
{
    value = std::clamp(value, -12, 12);
    if (m_profile.transpose == value) {
        return;
    }
    m_profile.transpose = value;
    emit profileChanged();
}

bool MidiImportController::foldToRange() const
{
    return m_profile.foldToRange;
}

void MidiImportController::setFoldToRange(bool value)
{
    if (m_profile.foldToRange == value) {
        return;
    }
    m_profile.foldToRange = value;
    emit profileChanged();
}

bool MidiImportController::outerVoicesOnly() const
{
    return m_profile.outerVoicesOnly;
}

void MidiImportController::setOuterVoicesOnly(bool value)
{
    if (m_profile.outerVoicesOnly == value) {
        return;
    }
    m_profile.outerVoicesOnly = value;
    emit profileChanged();
}

int MidiImportController::maxNotesPerStep() const
{
    return m_profile.maxNotesPerStep;
}

void MidiImportController::setMaxNotesPerStep(int value)
{
    value = std::clamp(value, 1, 12);
    if (m_profile.maxNotesPerStep == value) {
        return;
    }
    m_profile.maxNotesPerStep = value;
    emit profileChanged();
}

bool MidiImportController::mapKick() const
{
    return m_profile.mapKick;
}

void MidiImportController::setMapKick(bool value)
{
    if (m_profile.mapKick == value) {
        return;
    }
    m_profile.mapKick = value;
    emit profileChanged();
}

bool MidiImportController::mapSnare() const
{
    return m_profile.mapSnare;
}

void MidiImportController::setMapSnare(bool value)
{
    if (m_profile.mapSnare == value) {
        return;
    }
    m_profile.mapSnare = value;
    emit profileChanged();
}

int MidiImportController::geometry() const
{
    return static_cast<int>(m_profile.geometry);
}

void MidiImportController::setGeometry(int value)
{
    const auto geometry = static_cast<TrackGeometry>(value);
    if (m_profile.geometry == geometry) {
        return;
    }
    m_profile.geometry = geometry;
    emit profileChanged();
}

double MidiImportController::rectSquareness() const
{
    return m_profile.rectSquareness;
}

void MidiImportController::setRectSquareness(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (qFuzzyCompare(m_profile.rectSquareness, value)) {
        return;
    }
    m_profile.rectSquareness = value;
    emit profileChanged();
}

double MidiImportController::zigzagAspect() const
{
    return m_profile.zigzagAspect;
}

void MidiImportController::setZigzagAspect(double value)
{
    value = std::clamp(value, 0.25, 4.0);
    if (qFuzzyCompare(m_profile.zigzagAspect, value)) {
        return;
    }
    m_profile.zigzagAspect = value;
    emit profileChanged();
}

int MidiImportController::zigzagRowGap() const
{
    return m_profile.zigzagRowGap;
}

void MidiImportController::setZigzagRowGap(int value)
{
    value = std::clamp(value, 1, 20);
    if (m_profile.zigzagRowGap == value) {
        return;
    }
    m_profile.zigzagRowGap = value;
    emit profileChanged();
}

int MidiImportController::maxPinwheelDepth() const
{
    return m_profile.maxPinwheelDepth;
}

void MidiImportController::setMaxPinwheelDepth(int value)
{
    value = std::clamp(value, 0, 4);
    if (m_profile.maxPinwheelDepth == value) {
        return;
    }
    m_profile.maxPinwheelDepth = value;
    emit profileChanged();
}

QString MidiImportController::quantizationReport() const
{
    return m_quantizationReport;
}

QString MidiImportController::generationReport() const
{
    return m_generationReport;
}

bool MidiImportController::hasResult() const
{
    return m_result.ok;
}

bool MidiImportController::busy() const
{
    return m_busy;
}

SongPreview* MidiImportController::preview()
{
    return &m_preview;
}

void MidiImportController::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
}

void MidiImportController::invalidateResults()
{
    if (!m_hasQuantized && !m_result.ok) {
        return;
    }
    m_hasQuantized = false;
    m_result = {};
    m_generatedModel.clear();
    m_quantizationReport.clear();
    m_generationReport.clear();
    emit generationChanged();
}

TrackImportSettings* MidiImportController::findTrackSettings(int trackIndex)
{
    for (TrackImportSettings& settings : m_profile.tracks) {
        if (settings.trackIndex == trackIndex) {
            return &settings;
        }
    }
    return nullptr;
}

void MidiImportController::rebuildTrackList()
{
    m_tracks.clear();
    for (const MidiTrackInfo& track : m_song.tracks) {
        if (track.noteCount == 0) {
            continue;
        }
        const TrackImportSettings* settings = nullptr;
        for (const TrackImportSettings& candidate : m_profile.tracks) {
            if (candidate.trackIndex == track.index) {
                settings = &candidate;
                break;
            }
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("index"), track.index);
        entry.insert(QStringLiteral("name"), track.name.isEmpty() ? tr("Track %1").arg(track.index) : track.name);
        entry.insert(QStringLiteral("instrument"), track.instrumentName);
        entry.insert(QStringLiteral("notes"), track.noteCount);
        entry.insert(QStringLiteral("enabled"), settings ? settings->enabled : true);
        entry.insert(QStringLiteral("role"), settings ? static_cast<int>(settings->role) : static_cast<int>(track.suggestedRole));
        entry.insert(QStringLiteral("roleName"), trackRoleName(settings ? settings->role : track.suggestedRole));
        entry.insert(QStringLiteral("priority"), settings ? settings->priority : defaultPriorityForRole(track.suggestedRole));
        entry.insert(QStringLiteral("range"), QStringLiteral("%1–%2").arg(track.minMidi).arg(track.maxMidi));
        m_tracks.push_back(entry);
    }
    emit tracksChanged();
}

bool MidiImportController::loadMidi(const QString& path)
{
    setBusy(true);
    QString error;
    MidiSong song;
    if (!song.load(path, &error)) {
        setBusy(false);
        emit errorOccurred(error);
        return false;
    }
    m_song = std::move(song);
    m_preview.stop();
    suggestDefaults();
    m_preview.setSong(m_song, m_profile);
    rebuildTrackList();
    m_hasQuantized = false;
    m_result = {};
    m_generatedModel.clear();
    m_quantizationReport.clear();
    m_generationReport.clear();
    setBusy(false);
    emit songChanged();
    emit generationChanged();
    return true;
}

bool MidiImportController::loadMidiUrl(const QUrl& url)
{
    // content:// on Android; file:// on desktop. Pass the raw URL/path to MidiSong::load
    // (which opens it with QFile and parses it in memory).
    if (url.scheme() == QLatin1String("content") || url.scheme() == QLatin1String("assets")) {
        return loadMidi(url.toString(QUrl::FullyEncoded));
    }
    if (url.isLocalFile()) {
        return loadMidi(url.toLocalFile());
    }
    return loadMidi(url.toString());
}

void MidiImportController::suggestDefaults()
{
    m_profile = ImportProfile();
    for (const MidiTrackInfo& track : m_song.tracks) {
        if (track.noteCount == 0) {
            continue;
        }
        TrackImportSettings settings;
        settings.trackIndex = track.index;
        settings.enabled = true;
        settings.role = track.suggestedRole;
        settings.priority = defaultPriorityForRole(track.suggestedRole);
        m_profile.tracks.push_back(settings);
    }

    QVector<int> melodicTracks;
    QHash<int, TrackRole> rolesByTrack;
    QVector<int> enabledTracks;
    for (const TrackImportSettings& settings : m_profile.tracks) {
        if (!settings.enabled) {
            continue;
        }
        enabledTracks.push_back(settings.trackIndex);
        if (settings.role != TrackRole::Percussion) {
            melodicTracks.push_back(settings.trackIndex);
            rolesByTrack.insert(settings.trackIndex, settings.role);
        }
    }

    m_profile.transpose = suggestTranspose(m_song.notes, melodicTracks, rolesByTrack);
    m_profile.gridDivisor = suggestGridDivisor(m_song, enabledTracks);
    const double gridBpm = suggestGridBpm(m_song);
    m_profile.msPerTile = msPerTileFromBpm(gridBpm, m_profile.gridDivisor);
    m_profile.outerVoicesOnly = songLooksHomophonicDense(m_song, melodicTracks, m_profile.gridDivisor);
    if (m_profile.outerVoicesOnly) {
        m_profile.maxNotesPerStep = std::min(m_profile.maxNotesPerStep, 4);
    }
    emit profileChanged();
}

void MidiImportController::setTrackEnabled(int trackIndex, bool enabled)
{
    if (TrackImportSettings* settings = findTrackSettings(trackIndex)) {
        settings->enabled = enabled;
        rebuildTrackList();
        emit profileChanged();
    }
}

void MidiImportController::setTrackRole(int trackIndex, int role)
{
    if (TrackImportSettings* settings = findTrackSettings(trackIndex)) {
        settings->role = static_cast<TrackRole>(role);
        rebuildTrackList();
        emit profileChanged();
    }
}

void MidiImportController::setTrackPriority(int trackIndex, int priority)
{
    if (TrackImportSettings* settings = findTrackSettings(trackIndex)) {
        settings->priority = priority;
        rebuildTrackList();
        emit profileChanged();
    }
}

bool MidiImportController::quantize()
{
    if (!hasSong()) {
        emit errorOccurred(tr("Load a MIDI file first."));
        return false;
    }
    setBusy(true);
    m_quantized = quantizeSong(m_song, m_profile);
    m_hasQuantized = true;
    const QuantizationPreviewStats stats =
        buildQuantizationPreviewStats(m_quantized, m_profile.msPerTile, m_profile.maxNotesPerStep);
    m_quantizationReport = tr("Steps with notes: %1\nTiles: %2\nNotes: %3\nDropped: %4\nMax. polyphony: %5\nDuration: %6 s")
                               .arg(stats.stepsWithNotes)
                               .arg(stats.tileCount)
                               .arg(stats.totalNotes)
                               .arg(stats.droppedNotes)
                               .arg(stats.maxPolyphony)
                               .arg(stats.durationSeconds, 0, 'f', 1);
    setBusy(false);
    emit generationChanged();
    return true;
}

bool MidiImportController::generate()
{
    if (!hasSong()) {
        emit errorOccurred(tr("Load a MIDI file first."));
        return false;
    }
    setBusy(true);
    if (!m_hasQuantized) {
        if (!quantize()) {
            setBusy(false);
            return false;
        }
    }
    m_result = generateTrack(m_quantized, m_profile);
    m_generatedModel.clear();
    if (!m_result.ok) {
        setBusy(false);
        emit errorOccurred(m_result.error);
        emit generationChanged();
        return false;
    }

    QString error;
    if (!buildGridModelFromLayout(m_result.layout, &m_generatedModel, &error)) {
        m_result.ok = false;
        m_result.error = error;
        setBusy(false);
        emit errorOccurred(error);
        emit generationChanged();
        return false;
    }

    const GenerationStats& stats = m_result.stats;
    m_generationReport = tr("Rails: %1 · Lasers: %2 · Mats: %3\nPercussion: %4 · Pinwheels: %5\nNotes placed: %6/%7 · Events: %8 · %9 s")
                             .arg(stats.rails)
                             .arg(stats.lasers)
                             .arg(stats.mats)
                             .arg(stats.percussion)
                             .arg(stats.pinwheels)
                             .arg(stats.placedNotes)
                             .arg(stats.totalNotes)
                             .arg(stats.simulatedEvents)
                             .arg(stats.durationSeconds, 0, 'f', 1);
    if (!m_result.warnings.isEmpty()) {
        m_generationReport += QStringLiteral("\n") + m_result.warnings.join(QStringLiteral("\n"));
    }
    setBusy(false);
    emit generationChanged();
    return true;
}

TrackLayout MidiImportController::resultLayout() const
{
    return m_result.layout;
}

GridModel MidiImportController::takeGeneratedModel()
{
    GridModel model = std::move(m_generatedModel);
    m_generatedModel = GridModel();
    return model;
}

bool MidiImportController::applyToSession(PlannerSession* session)
{
    if (!session || !m_result.ok) {
        emit errorOccurred(tr("No generated track to apply."));
        return false;
    }
    GridModel model = takeGeneratedModel();
    if (model.items().isEmpty()) {
        QString error;
        if (!buildGridModelFromLayout(m_result.layout, &model, &error)) {
            emit errorOccurred(error);
            return false;
        }
    }
    return session->installGridModel(std::move(model), m_result.layout, true);
}

const GenerationResult& MidiImportController::result() const
{
    return m_result;
}
