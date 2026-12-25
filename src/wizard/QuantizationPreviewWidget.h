// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "generator/NoteMapping.h"

#include <QtCore/QCoreApplication>
#include <QtWidgets/QWidget>

// Horizontal heatmap of the polyphony per step after quantization.
class QuantizationPreviewWidget : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(QuantizationPreviewWidget)

public:
    explicit QuantizationPreviewWidget(QWidget* parent = nullptr);

    void setPreview(const QuantizationPreviewStats& stats, int maxNotesPerStep);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QuantizationPreviewStats m_stats;
    int m_maxNotesPerStep = 6;
};
