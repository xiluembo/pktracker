// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "LayoutSerializer.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

// Links that carry a whole map in the fragment, the part after "#", which browsers
// do not send to the server.

struct ShareLink {
    QString url; // empty if the map is too large for a link
    // The same map for a QR code. Its data is written in decimal digits, which
    // QR codes store in 3.33 bits each: a third less than the text of the URL.
    QByteArray qrPrefix;
    QByteArray qrDigits;
};

// The site is the address of the page that chooses the interface.
ShareLink makeShareLink(const QString& site, const TrackLayout& layout);

// What to know before sending the link, or empty.
QString shareLinkNote(const ShareLink& link);

bool hasSharedLayout(const QString& fragment);
bool layoutFromFragment(const QString& fragment, TrackLayout* layout, QString* error);

// What only matters to who is building the map: marks and inventory.
bool hasBuildProgress(const TrackLayout& layout);
TrackLayout withoutBuildProgress(TrackLayout layout);

// Base 10, exposed for the tests.
QByteArray bytesToDigits(const QByteArray& bytes);
QByteArray digitsToBytes(const QByteArray& digits); // empty if they are not valid
