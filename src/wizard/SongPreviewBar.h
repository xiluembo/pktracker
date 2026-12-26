// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QWidget>

class QLabel;
class QRadioButton;
class QSlider;
class QToolButton;
class SongPreview;

// Plays the song and switches between the original and the adapted version.
class SongPreviewBar : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(SongPreviewBar)

public:
    explicit SongPreviewBar(SongPreview* preview, QWidget* parent = nullptr);

private:
    void updateState();
    void updatePosition();

    SongPreview* m_preview = nullptr;
    QToolButton* m_playButton = nullptr;
    QRadioButton* m_originalButton = nullptr;
    QRadioButton* m_adaptedButton = nullptr;
    QSlider* m_slider = nullptr;
    QLabel* m_timeLabel = nullptr;
};
