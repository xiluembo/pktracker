// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <limits>

constexpr int kCellSize = 36;
constexpr int kGridMarginCells = 6;
constexpr int kMinimumGridCells = 20;
constexpr int kMinMsPerTile = 1;
constexpr int kMaxMsPerTile = 5000;
constexpr int kDefaultMsPerTile = 200;
// What layout files and shared links may contain. Far beyond any real track.
constexpr int kMinCoordinate = -32768;
constexpr int kMaxCoordinate = 32767;
// Layers have no practical limit; this only leaves room for "layer + 1" in int.
constexpr int kMaxLayer = std::numeric_limits<int>::max() / 2;
// Leaves room for adding to it.
constexpr int kMaxOwnedCount = std::numeric_limits<int>::max() / 2;
constexpr double kPi = 3.14159265358979323846;
