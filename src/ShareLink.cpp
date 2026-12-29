// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShareLink.h"

#include "LayoutCodec.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QRegularExpression>

#include <algorithm>
#include <iterator>

namespace {

// Digits needed for a group of 0 to 7 bytes. 7 bytes take 17 digits, or 56.7 bits
// of a QR code for 56 of data. No two are equal, so the last group needs no length.
constexpr int kGroupDigits[] = {0, 3, 5, 8, 10, 13, 15, 17};
constexpr int kGroupBytes = 7;

// The longest message in some chat apps.
constexpr int kLongUrl = 2000;

// "#m=" for Base64 and "#d=" for digits. Stops at the first character that cannot
// be part of the data, such as a full stop caught by an app that detects links.
QRegularExpressionMatch matchSharedLayout(const QString& fragment)
{
    static const QRegularExpression pattern(QStringLiteral("^#?(?:m=(?<base64>[\\w-]+)|d=(?<digits>[0-9]+))"));
    return pattern.match(fragment);
}

} // namespace

QByteArray bytesToDigits(const QByteArray& bytes)
{
    QByteArray digits;
    for (qsizetype start = 0; start < bytes.size(); start += kGroupBytes) {
        const QByteArray group = bytes.mid(start, kGroupBytes);
        quint64 value = 0;
        for (const char byte : group) {
            value = value << 8 | static_cast<quint8>(byte);
        }
        digits += QByteArray::number(value).rightJustified(kGroupDigits[group.size()], '0');
    }
    return digits;
}

QByteArray digitsToBytes(const QByteArray& digits)
{
    QByteArray bytes;
    for (qsizetype start = 0; start < digits.size(); start += kGroupDigits[kGroupBytes]) {
        const QByteArray group = digits.mid(start, kGroupDigits[kGroupBytes]);
        const auto* size = std::find(std::begin(kGroupDigits), std::end(kGroupDigits), group.size());
        const int count = static_cast<int>(size - std::begin(kGroupDigits));
        bool ok = false;
        const quint64 value = group.toULongLong(&ok);
        if (!ok || count > kGroupBytes || value >> (8 * count) != 0) {
            return {};
        }
        for (int i = count - 1; i >= 0; --i) {
            bytes.append(static_cast<char>(value >> (8 * i) & 0xff));
        }
    }
    return bytes;
}

ShareLink makeShareLink(const QString& site, const TrackLayout& layout)
{
    const QByteArray packed = packLayout(layout);
    if (packed.isEmpty()) {
        return {};
    }
    const QByteArray base64 = packed.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return {
        site + QStringLiteral("#m=") + QString::fromLatin1(base64),
        site.toUtf8() + "#d=",
        bytesToDigits(packed),
    };
}

QString shareLinkNote(const ShareLink& link)
{
    if (link.url.isEmpty()) {
        return QCoreApplication::translate("ShareLink", "This map is too large for a link. Save it and send the file instead.");
    }
    if (link.url.size() > kLongUrl) {
        return QCoreApplication::translate("ShareLink", "This link has %1 characters, and some apps cut long ones. If it does not open, save the map and send the file instead.")
            .arg(link.url.size());
    }
    return {};
}

bool hasSharedLayout(const QString& fragment)
{
    return matchSharedLayout(fragment).hasMatch();
}

bool layoutFromFragment(const QString& fragment, TrackLayout* layout, QString* error)
{
    const QRegularExpressionMatch match = matchSharedLayout(fragment);
    const QByteArray digits = match.captured(QStringLiteral("digits")).toLatin1();
    const QByteArray packed = digits.isEmpty()
        ? QByteArray::fromBase64(match.captured(QStringLiteral("base64")).toLatin1(), QByteArray::Base64UrlEncoding)
        : digitsToBytes(digits);
    return unpackLayout(packed, layout, error);
}

bool hasBuildProgress(const TrackLayout& layout)
{
    return std::any_of(layout.items.cbegin(), layout.items.cend(), [](const Item& item) { return item.built; })
        || std::any_of(layout.ownedItems.cbegin(), layout.ownedItems.cend(), [](int count) { return count > 0; });
}

TrackLayout withoutBuildProgress(TrackLayout layout)
{
    for (Item& item : layout.items) {
        item.built = false;
    }
    layout.ownedItems.clear();
    return layout;
}
