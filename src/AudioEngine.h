// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ItemTypes.h"

#include <QtCore/QByteArray>
#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QVector>
#include <QtMultimedia/QAudioFormat>

class QAudioSink;
class QBuffer;

class AudioEngine : public QObject {
public:
    explicit AudioEngine(QObject* parent = nullptr);
    ~AudioEngine() override;

    void prewarm();
    void playMatPitch(ItemKind kind, Direction facing);
    void playPercussion(PercussionKind kind);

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
    const QByteArray& toneForMidi(int midi);
    const QByteArray& percussionPcm(PercussionKind kind);

    QAudioFormat m_format;
    QHash<int, QByteArray> m_toneCache;
    QHash<int, QByteArray> m_percussionCache;
    QVector<Voice*> m_voices;
    bool m_prewarmed = false;
    bool m_poolReady = false;
};
