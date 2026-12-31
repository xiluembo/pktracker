// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SongPreview.h"

#include "KeepScreenOn.h"

#include <algorithm>
#include <cmath>

namespace {

// Audio is mixed in parts, so that a very long file does not fill the memory.
constexpr double kPartMs = 10.0 * 60.0 * 1000.0;
// Time for the last sound to fade.
constexpr double kTailMs = 400.0;
constexpr int kPositionIntervalMs = 100;
// Settings often change in bursts (a spin box held down).
constexpr int kProfileDelayMs = 150;

constexpr int kPercussionChannel = 9;

// The closest sound for each General MIDI drum.
PercussionKind percussionForDrumKey(int midi)
{
    switch (midi) {
    case 35: case 36:                                     // kicks
    case 41: case 43: case 45: case 47: case 48: case 50: // toms
        return PercussionKind::BigDrum;
    case 37: case 38: case 39: case 40: // rimshot, snares and clap
        return PercussionKind::BooBox;
    default:
        return PercussionKind::HiHat;
    }
}

TimedSound soundForNote(const MidiNote& note, double startMs)
{
    TimedSound sound;
    sound.startMs = startMs;
    if (note.channel == kPercussionChannel) {
        sound.percussion = percussionForDrumKey(note.midi);
    } else {
        sound.midi = note.midi;
    }
    return sound;
}

bool isTrackEnabled(const ImportProfile& profile, int trackIndex)
{
    return std::any_of(profile.tracks.begin(), profile.tracks.end(), [trackIndex](const TrackImportSettings& settings) {
        return settings.trackIndex == trackIndex && settings.enabled;
    });
}

} // namespace

SongPreview::SongPreview(QObject* parent)
    : QObject(parent)
{
    m_partTimer.setSingleShot(true);
    m_partTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_partTimer, &QTimer::timeout, this, &SongPreview::onPartFinished);

    m_positionTimer.setInterval(kPositionIntervalMs);
    connect(&m_positionTimer, &QTimer::timeout, this, &SongPreview::positionChanged);

    m_profileTimer.setSingleShot(true);
    m_profileTimer.setInterval(kProfileDelayMs);
    connect(&m_profileTimer, &QTimer::timeout, this, [this]() {
        if (m_pendingProfile.has_value()) {
            applyProfile(*m_pendingProfile);
        }
    });
}

SongPreview::~SongPreview()
{
    if (m_mode != Mode::Stopped) {
        KeepScreenOn::setEnabled(false);
    }
}

void SongPreview::setSong(const MidiSong& song, const ImportProfile& profile)
{
    stop();
    m_song = song;
    m_stoppedAtMs = 0.0;
    applyProfile(profile);
}

void SongPreview::setProfile(const ImportProfile& profile)
{
    if (isPlaying()) {
        m_pendingProfile = profile;
        m_profileTimer.start();
    } else {
        applyProfile(profile);
    }
}

void SongPreview::applyProfile(const ImportProfile& profile)
{
    const double joinedMs = currentJoinedMs();
    m_profile = profile;
    m_pendingProfile.reset(); // only now: it may be the argument
    m_profileTimer.stop();
    m_grid = SongGrid(m_song, m_profile);

    m_firstNoteMs = 0.0;
    for (const MidiNote& note : m_song.notes) {
        const auto noteMs = m_grid.joinedMsForNote(note);
        if (noteMs.has_value() && isTrackEnabled(m_profile, note.track)) {
            m_firstNoteMs = *noteMs;
            break;
        }
    }
    m_stoppedAtMs = std::clamp(joinedMs, m_firstNoteMs, std::max(m_firstNoteMs, m_grid.joinedDurationMs()));

    if (isPlaying()) {
        // Some settings, such as the geometry, change nothing here.
        const QVector<TimedSound> sounds = m_adapted ? adaptedSounds() : originalSounds();
        if (sounds != m_sounds || !qFuzzyCompare(durationMs(), m_soundsDurationMs)) {
            startPlayback(Mode::Comparing, sounds, joinedToPosition(m_stoppedAtMs), durationMs());
        }
    }
    emit durationChanged();
    emit positionChanged();
}

bool SongPreview::isPlaying() const
{
    return m_mode == Mode::Comparing;
}

int SongPreview::playingTrack() const
{
    return m_mode == Mode::Track ? m_track : -1;
}

bool SongPreview::isAdapted() const
{
    return m_adapted;
}

void SongPreview::setAdapted(bool adapted)
{
    if (m_adapted == adapted) {
        return;
    }
    m_stoppedAtMs = currentJoinedMs();
    const bool wasPlaying = isPlaying();
    m_adapted = adapted;
    if (wasPlaying) {
        startPlayback(Mode::Comparing, m_adapted ? adaptedSounds() : originalSounds(),
            joinedToPosition(m_stoppedAtMs), durationMs());
    }
    emit adaptedChanged();
    emit durationChanged();
    emit positionChanged();
}

double SongPreview::positionMs() const
{
    return isPlaying() ? playbackMs() : joinedToPosition(m_stoppedAtMs);
}

double SongPreview::durationMs() const
{
    return joinedToPosition(m_grid.joinedDurationMs());
}

void SongPreview::play()
{
    if (isPlaying()) {
        return;
    }
    startPlayback(Mode::Comparing, m_adapted ? adaptedSounds() : originalSounds(), positionMs(), durationMs());
}

void SongPreview::playTrack(int trackIndex)
{
    stop();
    m_track = trackIndex;
    const QVector<TimedSound> sounds = trackSounds(trackIndex);
    startPlayback(Mode::Track, sounds, 0.0, sounds.isEmpty() ? 0.0 : sounds.last().startMs);
}

void SongPreview::stop()
{
    if (m_mode == Mode::Stopped) {
        return;
    }
    m_stoppedAtMs = currentJoinedMs();
    m_mode = Mode::Stopped;
    m_audio.stopMix();
    m_partTimer.stop();
    m_positionTimer.stop();
    m_sounds.clear();
    KeepScreenOn::setEnabled(false);
    if (m_pendingProfile.has_value()) {
        applyProfile(*m_pendingProfile);
    }
    emit stateChanged();
    emit positionChanged();
}

void SongPreview::seek(double positionMs)
{
    positionMs = std::clamp(positionMs, 0.0, durationMs());
    if (isPlaying()) {
        startPlayback(Mode::Comparing, m_sounds, positionMs, m_soundsDurationMs);
    } else {
        m_stoppedAtMs = positionToJoined(positionMs);
    }
    emit positionChanged();
}

QVector<TimedSound> SongPreview::trackSounds(int trackIndex) const
{
    QVector<TimedSound> sounds;
    double firstMs = 0.0;
    for (const MidiNote& note : m_song.notes) {
        if (note.track != trackIndex) {
            continue;
        }
        if (sounds.isEmpty()) {
            firstMs = note.startMs;
        }
        sounds.push_back(soundForNote(note, note.startMs - firstMs));
    }
    return sounds;
}

QVector<TimedSound> SongPreview::originalSounds() const
{
    QVector<TimedSound> sounds;
    for (const MidiNote& note : m_song.notes) {
        const auto joinedMs = m_grid.joinedMsForNote(note);
        if (joinedMs.has_value() && isTrackEnabled(m_profile, note.track)) {
            sounds.push_back(soundForNote(note, std::max(0.0, *joinedMs - m_firstNoteMs)));
        }
    }
    return sounds;
}

QVector<TimedSound> SongPreview::adaptedSounds() const
{
    const QuantizedSong quantized = quantizeSong(m_song, m_profile);
    const int originStep = qRound(m_grid.stepAtJoinedMs(m_firstNoteMs));
    QVector<TimedSound> sounds;
    for (auto it = quantized.steps.constBegin(); it != quantized.steps.constEnd(); ++it) {
        const double startMs = std::max(0.0,
            static_cast<double>(quantized.firstStep + it.key() - originStep) * m_profile.msPerTile);
        for (const StepNote& note : it.value()) {
            TimedSound sound;
            sound.startMs = startMs;
            if (note.percussion) {
                sound.percussion = note.kind == ItemKind::BigDrum ? PercussionKind::BigDrum : PercussionKind::BooBox;
            } else {
                sound.midi = note.midi;
            }
            sounds.push_back(sound);
        }
    }
    return sounds;
}

void SongPreview::startPlayback(Mode mode, const QVector<TimedSound>& sounds, double fromMs, double durationMs)
{
    if (sounds.isEmpty()) {
        stop();
        return;
    }
    const bool stateChanges = m_mode != mode || mode == Mode::Track;
    m_mode = mode;
    m_sounds = sounds;
    m_soundsDurationMs = durationMs;
    // Playing again at the very end starts over.
    m_partStartMs = fromMs < durationMs ? fromMs : 0.0;
    KeepScreenOn::setEnabled(true);
    playNextPart();
    m_positionTimer.start();
    if (stateChanges) {
        emit stateChanged();
    }
}

void SongPreview::playNextPart()
{
    const bool lastPart = m_soundsDurationMs - m_partStartMs <= kPartMs;
    m_partEndMs = lastPart ? m_soundsDurationMs + kTailMs : m_partStartMs + kPartMs;

    QVector<TimedSound> part;
    for (TimedSound sound : m_sounds) {
        // The margin keeps a note right at the position, despite rounding.
        if (sound.startMs >= m_partStartMs - 1.0 && sound.startMs < m_partEndMs - (lastPart ? 0.0 : 1.0)) {
            sound.startMs = std::max(0.0, sound.startMs - m_partStartMs);
            part.push_back(sound);
        }
    }
    m_audio.playMix(m_audio.renderMix(part, m_partEndMs - m_partStartMs));
    m_clock.start();
    m_partTimer.start(static_cast<int>(std::ceil(m_partEndMs - m_partStartMs)));
}

void SongPreview::onPartFinished()
{
    if (m_partEndMs < m_soundsDurationMs) {
        m_partStartMs = m_partEndMs;
        playNextPart();
        return;
    }
    const bool compared = isPlaying();
    stop();
    if (compared) {
        m_stoppedAtMs = m_firstNoteMs;
        emit positionChanged();
    }
}

double SongPreview::playbackMs() const
{
    return std::min(m_partStartMs + static_cast<double>(m_clock.elapsed()), m_soundsDurationMs);
}

double SongPreview::originMs() const
{
    return m_adapted
        ? static_cast<double>(qRound(m_grid.stepAtJoinedMs(m_firstNoteMs))) * m_profile.msPerTile
        : m_firstNoteMs;
}

double SongPreview::joinedToPosition(double joinedMs) const
{
    const double timelineMs = m_adapted ? m_grid.stepAtJoinedMs(joinedMs) * m_profile.msPerTile : joinedMs;
    return std::max(0.0, timelineMs - originMs());
}

double SongPreview::positionToJoined(double positionMs) const
{
    const double timelineMs = positionMs + originMs();
    return m_adapted ? m_grid.joinedMsAtStep(timelineMs / std::max(1, m_profile.msPerTile)) : timelineMs;
}

double SongPreview::currentJoinedMs() const
{
    return isPlaying() ? positionToJoined(playbackMs()) : m_stoppedAtMs;
}
