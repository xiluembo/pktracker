// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "AudioEngine.h"
#include "generator/ImportProfile.h"
#include "generator/NoteMapping.h"
#include "midi/MidiSong.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QObject>
#include <QtCore/QTimer>
#include <QtCore/QVector>

#include <optional>

// Plays a MIDI song during the import, before the track is generated: one track
// on its own, or the chosen tracks as written in the file ("original") against
// what the music mats will play ("adapted"). Everything uses the sound of the mats.
class SongPreview : public QObject {
    Q_OBJECT
    // The comparison between original and adapted; false while a track plays.
    Q_PROPERTY(bool playing READ isPlaying NOTIFY stateChanged)
    Q_PROPERTY(int playingTrack READ playingTrack NOTIFY stateChanged) // -1 = none
    Q_PROPERTY(bool adapted READ isAdapted WRITE setAdapted NOTIFY adaptedChanged)
    // Within the selected version, from its first note.
    Q_PROPERTY(double positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(double durationMs READ durationMs NOTIFY durationChanged)

public:
    explicit SongPreview(QObject* parent = nullptr);
    ~SongPreview() override;

    // Another file: stops and goes back to the start.
    void setSong(const MidiSong& song, const ImportProfile& profile);
    // Other settings for the same song. During playback, the new ones are heard
    // from the same point of the song.
    void setProfile(const ImportProfile& profile);

    bool isPlaying() const;
    int playingTrack() const;
    bool isAdapted() const;
    void setAdapted(bool adapted); // keeps the point of the song
    double positionMs() const;
    double durationMs() const;

    Q_INVOKABLE void play();
    Q_INVOKABLE void playTrack(int trackIndex);
    Q_INVOKABLE void stop(); // keeps the position: play() goes on from there
    Q_INVOKABLE void seek(double positionMs);

    // What each version plays, in time order, from the first note of the song.
    QVector<TimedSound> trackSounds(int trackIndex) const;
    QVector<TimedSound> originalSounds() const;
    QVector<TimedSound> adaptedSounds() const;

signals:
    void stateChanged();
    void adaptedChanged();
    void positionChanged();
    void durationChanged();

private:
    enum class Mode {
        Stopped,
        Comparing,
        Track,
    };

    void applyProfile(const ImportProfile& profile);
    void startPlayback(Mode mode, const QVector<TimedSound>& sounds, double fromMs, double durationMs);
    void playNextPart();
    void onPartFinished();
    double playbackMs() const;

    // "Joined" times are those of SongGrid.
    double originMs() const;
    double joinedToPosition(double joinedMs) const;
    double positionToJoined(double positionMs) const;
    double currentJoinedMs() const;

    AudioEngine m_audio;
    MidiSong m_song;
    ImportProfile m_profile;
    SongGrid m_grid;
    double m_firstNoteMs = 0.0; // joined time
    bool m_adapted = false;
    double m_stoppedAtMs = 0.0; // joined time; valid unless comparing

    Mode m_mode = Mode::Stopped;
    int m_track = -1;
    QVector<TimedSound> m_sounds; // being played
    double m_soundsDurationMs = 0.0;
    double m_partStartMs = 0.0;
    double m_partEndMs = 0.0;
    QElapsedTimer m_clock;
    QTimer m_partTimer;
    QTimer m_positionTimer;

    std::optional<ImportProfile> m_pendingProfile;
    QTimer m_profileTimer;
};
