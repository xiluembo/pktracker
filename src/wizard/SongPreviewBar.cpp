// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SongPreviewBar.h"

#include "preview/SongPreview.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QStyle>
#include <QtWidgets/QToolButton>

namespace {

QString formatTime(double ms)
{
    const int seconds = static_cast<int>(ms / 1000.0);
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

SongPreviewBar::SongPreviewBar(SongPreview* preview, QWidget* parent)
    : QWidget(parent)
    , m_preview(preview)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_playButton = new QToolButton(this);
    m_playButton->setObjectName(QStringLiteral("previewPlayButton"));
    layout->addWidget(m_playButton);

    m_originalButton = new QRadioButton(tr("Original"), this);
    m_originalButton->setToolTip(tr("The chosen tracks as written in the MIDI file, with the sound of the music mats."));
    layout->addWidget(m_originalButton);
    m_adaptedButton = new QRadioButton(tr("Adapted"), this);
    m_adaptedButton->setObjectName(QStringLiteral("previewAdaptedButton"));
    m_adaptedButton->setToolTip(tr("What the music mats will play with the current settings. Notes without room on the track are only dropped later, when it is generated."));
    layout->addWidget(m_adaptedButton);

    m_slider = new QSlider(Qt::Horizontal, this);
    m_slider->setSingleStep(1000);
    m_slider->setPageStep(5000);
    m_slider->setAccessibleName(tr("Position in the song"));
    layout->addWidget(m_slider, 1);

    m_timeLabel = new QLabel(this);
    layout->addWidget(m_timeLabel);

    connect(m_playButton, &QToolButton::clicked, this, [this]() {
        m_preview->isPlaying() ? m_preview->stop() : m_preview->play();
    });
    connect(m_adaptedButton, &QRadioButton::toggled, this, [this](bool checked) {
        m_preview->setAdapted(checked);
    });
    connect(m_slider, &QSlider::sliderReleased, this, [this]() {
        m_preview->seek(m_slider->value());
    });
    connect(m_slider, &QSlider::actionTriggered, this, [this](int action) {
        // Keyboard, wheel and clicks beside the handle; the value changes after this signal.
        if (action != QAbstractSlider::SliderMove) {
            m_preview->seek(m_slider->sliderPosition());
        }
    });

    connect(m_preview, &SongPreview::stateChanged, this, &SongPreviewBar::updateState);
    connect(m_preview, &SongPreview::adaptedChanged, this, &SongPreviewBar::updateState);
    connect(m_preview, &SongPreview::positionChanged, this, &SongPreviewBar::updatePosition);
    connect(m_preview, &SongPreview::durationChanged, this, &SongPreviewBar::updatePosition);
    updateState();
    updatePosition();
}

void SongPreviewBar::updateState()
{
    const bool playing = m_preview->isPlaying();
    m_playButton->setIcon(style()->standardIcon(playing ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    m_playButton->setToolTip(playing ? tr("Pause") : tr("Listen"));
    m_playButton->setAccessibleName(m_playButton->toolTip());
    const QSignalBlocker blocker(m_adaptedButton);
    (m_preview->isAdapted() ? m_adaptedButton : m_originalButton)->setChecked(true);
}

void SongPreviewBar::updatePosition()
{
    const double duration = m_preview->durationMs();
    if (!m_slider->isSliderDown()) {
        const QSignalBlocker blocker(m_slider);
        m_slider->setRange(0, static_cast<int>(duration));
        m_slider->setValue(static_cast<int>(m_preview->positionMs()));
    }
    m_timeLabel->setText(QStringLiteral("%1 / %2").arg(formatTime(m_preview->positionMs()), formatTime(duration)));
}
