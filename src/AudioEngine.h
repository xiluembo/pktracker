// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ItemTypes.h"

#include <QtCore/QByteArray>
#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QVector>
#include <QtMultimedia/QAudioFormat>

#include <optional>

class QAudioSink;
class QBuffer;

// A sound at a point in time.
struct TimedSound {
    double startMs = 0.0;
    int midi = 0; // unused with percussion
    std::optional<PercussionKind> percussion;
};

inline bool operator==(const TimedSound& a, const TimedSound& b)
{
    return a.startMs == b.startMs && a.midi == b.midi && a.percussion == b.percussion;
}

class AudioEngine : public QObject {
public:
    explicit AudioEngine(QObject* parent = nullptr);
    ~AudioEngine() override;

    void prewarm();
    void playMatPitch(ItemKind kind, Direction facing);
    void playPercussion(PercussionKind kind);

    // Mixes sounds, sorted by time, into a single recording. Unlike the calls
    // above, any number of them can overlap.
    QByteArray renderMix(const QVector<TimedSound>& sounds, double durationMs);
    // One mix at a time: a new one replaces the previous.
    void playMix(const QByteArray& pcm);
    void stopMix();

private:
    struct Voice {
        QByteArray pcm;
        QBuffer* buffer = nullptr;
        QAudioSink* sink = nullptr;
        bool busy = false;
    };

    void playPcm(const QByteArray& pcm);
    void ensureVoicePool();
    Voice* acquireVoice();
    void releaseVoice(Voice* voice);
    QByteArray allocatePcm(int sampleCount) const;
    void writeSample(QByteArray& data, int index, double value) const;
    QByteArray renderTone(double frequency, int durationMs, double volume) const;
    QByteArray renderBooBox() const;
    QByteArray renderBigDrum() const;
    QByteArray renderHiHat() const;
    const QByteArray& toneForMidi(int midi);
    const QByteArray& percussionPcm(PercussionKind kind);

    QAudioFormat m_format;
    QHash<int, QByteArray> m_toneCache;
    QHash<int, QByteArray> m_percussionCache;
    QVector<Voice*> m_voices;
    Voice m_mix;
    bool m_prewarmed = false;
    bool m_poolReady = false;
};
