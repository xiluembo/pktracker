// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AudioEngine.h"

#include "AppConstants.h"

#include <QtCore/QBuffer>
#include <QtCore/QIODevice>
#include <QtMultimedia/QAudioSink>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

#ifdef Q_OS_WASM
#  include <emscripten.h>

// The browser build bypasses QAudioSink. Qt's WebAssembly sink never reports
// that it finished (no IdleState), so voices were never released and every new
// note cut off the previous one. Here a single AudioContext mixes any number of
// one-shot sources.

// Creates the context, or resumes it: browsers only allow audio after a user
// gesture, so the next ones retry until it runs.
EM_JS(void, pktracks_audio_unlock, (), {
    if (!Module.pktracksAudio) {
        const context = new AudioContext();
        Module.pktracksAudio = context;
        const resume = () => { if (context.state !== "running") context.resume(); };
        // Touch screens only count the end of a touch as a user gesture.
        for (const type of ["pointerdown", "pointerup", "touchend", "keydown"]) {
            window.addEventListener(type, resume, true);
        }
    }
    if (Module.pktracksAudio.state !== "running") {
        Module.pktracksAudio.resume();
    }
});

// Plays 16-bit mono PCM; the browser resamples it to the output rate.
EM_JS(void, pktracks_audio_play, (const char* pcm, int frames, int sampleRate, bool isMix), {
    const context = Module.pktracksAudio;
    const buffer = context.createBuffer(1, frames, sampleRate);
    const output = buffer.getChannelData(0);
    const first = pcm >> 1;
    for (let i = 0; i < frames; ++i) {
        output[i] = HEAP16[first + i] / 32768;
    }
    const source = context.createBufferSource();
    source.buffer = buffer;
    source.connect(context.destination);
    source.start();
    if (isMix) {
        Module.pktracksMix = source;
    }
});

EM_JS(void, pktracks_audio_stop_mix, (), {
    if (Module.pktracksMix) {
        Module.pktracksMix.stop();
        Module.pktracksMix = null;
    }
});
#endif

namespace {

constexpr int kVoicePoolSize = 8;

double smoothStep(double x)
{
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

// Rounds off the peaks of loud passages instead of clipping them.
double softLimit(double x)
{
    constexpr double kThreshold = 0.7;
    const double magnitude = std::abs(x);
    if (magnitude <= kThreshold) {
        return x;
    }
    constexpr double kRoom = 1.0 - kThreshold;
    return std::copysign(kThreshold + kRoom * std::tanh((magnitude - kThreshold) / kRoom), x);
}

} // namespace

AudioEngine::AudioEngine(QObject* parent)
    : QObject(parent)
{
    m_format.setSampleRate(22050);
    m_format.setChannelCount(1);
    m_format.setSampleFormat(QAudioFormat::Int16);
}

AudioEngine::~AudioEngine()
{
    stopMix();
    delete m_mix.sink;
    delete m_mix.buffer;
    for (Voice* voice : m_voices) {
        if (!voice) {
            continue;
        }
        if (voice->sink) {
            voice->sink->stop();
            delete voice->sink;
        }
        delete voice->buffer;
        delete voice;
    }
    m_voices.clear();
}

void AudioEngine::prewarm()
{
    if (m_prewarmed) {
        return;
    }

    for (ItemKind kind : {
             ItemKind::MusicLowDo,
             ItemKind::MusicRe,
             ItemKind::MusicMi,
             ItemKind::MusicFa,
             ItemKind::MusicSol,
             ItemKind::MusicLa,
             ItemKind::MusicTi,
             ItemKind::MusicHighDo,
         }) {
        for (Direction facing : {Direction::North, Direction::East, Direction::South, Direction::West}) {
            toneForMidi(playedMidi(kind, facing));
        }
    }
    percussionPcm(PercussionKind::BooBox);
    percussionPcm(PercussionKind::BigDrum);
    ensureVoicePool();
    m_prewarmed = true;
}

void AudioEngine::playMatPitch(ItemKind kind, Direction facing)
{
    playPcm(toneForMidi(playedMidi(kind, facing)));
}

void AudioEngine::playPercussion(PercussionKind kind)
{
    playPcm(percussionPcm(kind));
}

const QByteArray& AudioEngine::toneForMidi(int midi)
{
    auto it = m_toneCache.find(midi);
    if (it != m_toneCache.end()) {
        return it.value();
    }
    it = m_toneCache.insert(midi, renderTone(midiToFrequency(midi), 280, 0.20));
    return it.value();
}

const QByteArray& AudioEngine::percussionPcm(PercussionKind kind)
{
    const int key = static_cast<int>(kind);
    auto it = m_percussionCache.find(key);
    if (it != m_percussionCache.end()) {
        return it.value();
    }
    QByteArray pcm = kind == PercussionKind::BigDrum ? renderBigDrum()
        : kind == PercussionKind::HiHat ? renderHiHat()
        : renderBooBox();
    it = m_percussionCache.insert(key, std::move(pcm));
    return it.value();
}

void AudioEngine::ensureVoicePool()
{
#ifdef Q_OS_WASM
    pktracks_audio_unlock();
    return;
#endif
    if (m_poolReady) {
        return;
    }
    m_voices.reserve(kVoicePoolSize);
    for (int i = 0; i < kVoicePoolSize; ++i) {
        auto* voice = new Voice;
        voice->buffer = new QBuffer;
        voice->sink = new QAudioSink(m_format, this);
        voice->sink->setBufferSize(m_format.bytesForDuration(40'000));
        connect(voice->sink, &QAudioSink::stateChanged, this, [this, voice](QAudio::State state) {
            if (state == QAudio::IdleState || state == QAudio::StoppedState) {
                releaseVoice(voice);
            }
        });
        m_voices.push_back(voice);
    }
    m_poolReady = true;
}

AudioEngine::Voice* AudioEngine::acquireVoice()
{
    ensureVoicePool();
    for (Voice* voice : m_voices) {
        if (!voice->busy) {
            return voice;
        }
    }
    if (m_voices.isEmpty()) {
        return nullptr;
    }
    // Pool full: reuse the first voice (synchronous stop on the same thread).
    Voice* stolen = m_voices.first();
    stolen->sink->stop();
    if (stolen->buffer && stolen->buffer->isOpen()) {
        stolen->buffer->close();
    }
    stolen->pcm.clear();
    stolen->busy = false;
    return stolen;
}

void AudioEngine::releaseVoice(Voice* voice)
{
    if (!voice || !voice->busy) {
        return;
    }
    voice->busy = false;
    if (voice->buffer && voice->buffer->isOpen()) {
        voice->buffer->close();
    }
    voice->pcm.clear();
}

void AudioEngine::playPcm(const QByteArray& pcm)
{
#ifdef Q_OS_WASM
    pktracks_audio_unlock();
    pktracks_audio_play(pcm.constData(), static_cast<int>(pcm.size() / sizeof(qint16)), m_format.sampleRate(), false);
    return;
#endif
    Voice* voice = acquireVoice();
    if (!voice || !voice->sink || !voice->buffer) {
        return;
    }

    voice->busy = true;
    voice->pcm = pcm;
    voice->buffer->close();
    voice->buffer->setData(voice->pcm);
    voice->buffer->open(QIODevice::ReadOnly);
    voice->sink->start(voice->buffer);
}

QByteArray AudioEngine::renderMix(const QVector<TimedSound>& sounds, double durationMs)
{
    struct Source {
        qint64 first = 0;
        const qint16* samples = nullptr; // owned by the caches
        qint64 count = 0;
    };
    QVector<Source> sources;
    sources.reserve(sounds.size());
    qint64 longest = 0;
    for (const TimedSound& sound : sounds) {
        const QByteArray& pcm = sound.percussion.has_value() ? percussionPcm(*sound.percussion) : toneForMidi(sound.midi);
        Source source;
        source.first = std::llround(sound.startMs * m_format.sampleRate() / 1000.0);
        source.samples = reinterpret_cast<const qint16*>(pcm.constData());
        source.count = pcm.size() / static_cast<qint64>(sizeof(qint16));
        longest = std::max(longest, source.count);
        sources.push_back(source);
    }

    const int total = static_cast<int>(std::ceil(std::max(0.0, durationMs) * m_format.sampleRate() / 1000.0));
    QByteArray data = allocatePcm(total);
    // In blocks, to keep the wider intermediate sum small.
    constexpr int kBlock = 1 << 16;
    std::vector<float> sum(kBlock);
    qsizetype firstSource = 0;
    for (int blockStart = 0; blockStart < total; blockStart += kBlock) {
        const int blockEnd = std::min(total, blockStart + kBlock);
        std::fill(sum.begin(), sum.end(), 0.0f);
        while (firstSource < sources.size() && sources[firstSource].first + longest <= blockStart) {
            ++firstSource;
        }
        for (qsizetype i = firstSource; i < sources.size() && sources[i].first < blockEnd; ++i) {
            const Source& source = sources[i];
            const qint64 from = std::max<qint64>(source.first, blockStart);
            const qint64 to = std::min<qint64>(source.first + source.count, blockEnd);
            for (qint64 sample = from; sample < to; ++sample) {
                sum[sample - blockStart] += source.samples[sample - source.first] / 32768.0f;
            }
        }
        for (int sample = blockStart; sample < blockEnd; ++sample) {
            writeSample(data, sample, softLimit(sum[sample - blockStart]));
        }
    }
    return data;
}

void AudioEngine::playMix(const QByteArray& pcm)
{
    stopMix();
    if (pcm.isEmpty()) {
        return;
    }
#ifdef Q_OS_WASM
    pktracks_audio_unlock();
    pktracks_audio_play(pcm.constData(), static_cast<int>(pcm.size() / sizeof(qint16)), m_format.sampleRate(), true);
#else
    if (!m_mix.sink) {
        m_mix.buffer = new QBuffer;
        m_mix.sink = new QAudioSink(m_format, this);
        // Long enough to get through the interface being busy for a moment.
        m_mix.sink->setBufferSize(m_format.bytesForDuration(250'000));
    }
    m_mix.pcm = pcm;
    m_mix.buffer->setData(m_mix.pcm);
    m_mix.buffer->open(QIODevice::ReadOnly);
    m_mix.sink->start(m_mix.buffer);
#endif
}

void AudioEngine::stopMix()
{
#ifdef Q_OS_WASM
    pktracks_audio_stop_mix();
#else
    if (m_mix.sink) {
        m_mix.sink->reset(); // unlike stop(), drops what is already buffered
        m_mix.buffer->close();
        m_mix.pcm.clear();
    }
#endif
}

QByteArray AudioEngine::allocatePcm(int sampleCount) const
{
    QByteArray data;
    data.resize(sampleCount * static_cast<int>(sizeof(qint16)));
    std::memset(data.data(), 0, static_cast<size_t>(data.size()));
    return data;
}

void AudioEngine::writeSample(QByteArray& data, int index, double value) const
{
    value = std::clamp(value, -1.0, 1.0);
    const auto sample = static_cast<qint16>(value * 32767.0);
    auto* raw = reinterpret_cast<qint16*>(data.data());
    raw[index] = sample;
}

QByteArray AudioEngine::renderTone(double frequency, int durationMs, double volume) const
{
    const int noteSamples = (m_format.sampleRate() * durationMs) / 1000;
    const int tailSilenceSamples = (m_format.sampleRate() * 10) / 1000;
    QByteArray data = allocatePcm(noteSamples + tailSilenceSamples);

    const int attackSamples = std::max(1, (m_format.sampleRate() * 5) / 1000);
    const int releaseSamples = std::max(1, (m_format.sampleRate() * 70) / 1000);
    const int releaseStart = std::max(0, noteSamples - releaseSamples);
    const std::array<double, 5> harmonicWeights = {1.00, 0.45, 0.24, 0.12, 0.06};
    // Partials above this would come back as wrong, lower notes.
    const double highestFrequency = m_format.sampleRate() / 2.0;

    for (int i = 0; i < noteSamples; ++i) {
        const double t = static_cast<double>(i) / m_format.sampleRate();
        double envelope = std::exp(-3.8 * t) * 0.82 + std::exp(-18.0 * t) * 0.18;
        if (i < attackSamples) {
            envelope *= smoothStep(static_cast<double>(i) / attackSamples);
        } else if (i >= releaseStart) {
            envelope *= smoothStep(static_cast<double>(noteSamples - i - 1) / releaseSamples);
        }
        double pianoWave = 0.0;
        double weightSum = 0.0;
        for (int harmonic = 1; harmonic <= static_cast<int>(harmonicWeights.size()); ++harmonic) {
            const double weight = harmonicWeights[harmonic - 1] * std::exp(-0.18 * harmonic * t);
            const double inharmonicity = 1.0 + 0.0009 * harmonic * harmonic;
            const double partial = frequency * harmonic * inharmonicity;
            if (partial >= highestFrequency) {
                break;
            }
            pianoWave += weight * std::sin(2.0 * kPi * partial * t);
            weightSum += weight;
        }
        pianoWave /= std::max(0.0001, weightSum);
        const double hammerClick = frequency * 9.0 < highestFrequency
            ? std::sin(2.0 * kPi * frequency * 9.0 * t) * std::exp(-95.0 * t) * 0.035
            : 0.0;
        const double value = (pianoWave + hammerClick) * envelope * volume;
        writeSample(data, i, value);
    }
    return data;
}

QByteArray AudioEngine::renderBooBox() const
{
    const int durationMs = 90;
    const int samples = (m_format.sampleRate() * durationMs) / 1000;
    QByteArray data = allocatePcm(samples);
    const int attackSamples = std::max(1, (m_format.sampleRate() * 3) / 1000);
    quint32 state = 0x12345678u;
    for (int i = 0; i < samples; ++i) {
        state = 1664525u * state + 1013904223u;
        const double noise = (static_cast<int>((state >> 16) & 0xffff) / 32768.0) - 1.0;
        const double t = static_cast<double>(i) / m_format.sampleRate();
        const double chirp = std::sin(2.0 * kPi * (620.0 + 900.0 * t) * t);
        double envelope = std::exp(-35.0 * t);
        if (i < attackSamples) {
            envelope *= smoothStep(static_cast<double>(i) / attackSamples);
        }
        writeSample(data, i, (0.65 * noise + 0.35 * chirp) * envelope * 0.45);
    }
    return data;
}

QByteArray AudioEngine::renderBigDrum() const
{
    const int durationMs = 260;
    const int samples = (m_format.sampleRate() * durationMs) / 1000;
    QByteArray data = allocatePcm(samples);
    const int attackSamples = std::max(1, (m_format.sampleRate() * 2) / 1000);
    for (int i = 0; i < samples; ++i) {
        const double t = static_cast<double>(i) / m_format.sampleRate();
        const double frequency = 95.0 * std::exp(-7.0 * t) + 42.0;
        double envelope = std::exp(-10.0 * t);
        if (i < attackSamples) {
            envelope *= smoothStep(static_cast<double>(i) / attackSamples);
        }
        const double thump = std::sin(2.0 * kPi * frequency * t);
        writeSample(data, i, thump * envelope * 0.72);
    }
    return data;
}

QByteArray AudioEngine::renderHiHat() const
{
    const int samples = (m_format.sampleRate() * 45) / 1000;
    QByteArray data = allocatePcm(samples);
    quint32 state = 0x12345678u;
    double previous = 0.0;
    for (int i = 0; i < samples; ++i) {
        state = 1664525u * state + 1013904223u;
        const double noise = (static_cast<int>((state >> 16) & 0xffff) / 32768.0) - 1.0;
        const double t = static_cast<double>(i) / m_format.sampleRate();
        // The difference between neighbors keeps only the bright part of the noise.
        writeSample(data, i, (noise - previous) * std::exp(-90.0 * t) * 0.07);
        previous = noise;
    }
    return data;
}
