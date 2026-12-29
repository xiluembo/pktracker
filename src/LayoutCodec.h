// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "LayoutSerializer.h"

#include <QtCore/QByteArray>

// Compact binary form of a layout, for links and QR codes. A generated track of
// 5000 items takes 1 to 2 KB, against some 400 KB in a layout file.
//
// The first byte is the version of the format. The rest is a zlib stream without
// its two-byte header, which is always the same; the checksum at its end tells a
// damaged link. Inside it, where "number" is a variable-length integer, 7 bits per
// byte from the lowest ones, and "signed" is a zigzag-encoded one:
//
//   byte    initial direction | map north << 2
//   number  milliseconds per tile
//   signed  first column, first row
//   number  columns, rows, item count
//   number  for each item, its distance from the previous one
//   byte    for each item, kind | rotation << 4 | built << 6
//   number  how many kinds the player owns, then the kind and the quantity of each
//
// Items are in reading order: layer, row, column. Distances are counted in cells
// along that order. Keeping them apart from the kinds lets the repetition of a
// track show, which is what compresses well.

// Empty if the layout is too large for it.
QByteArray packLayout(const TrackLayout& layout);

// Does not check the placement of the items: see buildGridModelFromLayout().
bool unpackLayout(const QByteArray& packed, TrackLayout* layout, QString* error);
