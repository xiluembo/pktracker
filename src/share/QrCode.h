// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ShareLink.h"

#include <QtGui/QImage>

// One pixel per module, with the white margin that readers need. Null if the map
// does not fit in the largest QR code.
QImage makeQrCode(const ShareLink& link);
