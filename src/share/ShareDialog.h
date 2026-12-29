// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "LayoutSerializer.h"

class QWidget;

// Shows a link and a QR code that open the map in the browser.
void showShareDialog(QWidget* parent, const QString& site, const TrackLayout& layout);
