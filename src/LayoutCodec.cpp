// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "LayoutCodec.h"

#include <QtCore/QCoreApplication>

#include <algorithm>

namespace {

constexpr char kFormatVersion = 1;
// Links come from strangers: these keep a crafted one from taking all the memory.
constexpr int kMaxPackedSize = 64 * 1024;
constexpr quint64 kMaxItems = 200000;

const QByteArray kZlibHeader = QByteArrayLiteral("\x78\xda");
constexpr int kLengthPrefixSize = 4; // added by qCompress()

void writeNumber(QByteArray& out, quint64 value)
{
    while (value > 0x7f) {
        out.append(static_cast<char>((value & 0x7f) | 0x80));
        value >>= 7;
    }
    out.append(static_cast<char>(value));
}

void writeSigned(QByteArray& out, int value)
{
    writeNumber(out, value < 0 ? -2 * qint64(value) - 1 : 2 * qint64(value));
}

// After reading past the end or an invalid value, stays failed and reads zeros.
class Reader {
public:
    explicit Reader(const QByteArray& data)
        : m_data(data)
    {
    }

    bool isValid() const { return m_valid; }
    bool atEnd() const { return m_position == m_data.size(); }

    quint8 byte()
    {
        if (!m_valid || atEnd()) {
            m_valid = false;
            return 0;
        }
        return static_cast<quint8>(m_data.at(m_position++));
    }

    quint64 number(quint64 maximum)
    {
        quint64 value = 0;
        for (int shift = 0; shift < 63; shift += 7) {
            const quint8 next = byte();
            value |= quint64(next & 0x7f) << shift;
            if (!(next & 0x80)) {
                if (value > maximum) {
                    m_valid = false;
                }
                return m_valid ? value : 0;
            }
        }
        m_valid = false;
        return 0;
    }

    int coordinate()
    {
        const auto value = static_cast<qint64>(number(65535));
        return static_cast<int>(value % 2 ? -(value + 1) / 2 : value / 2);
    }

    ItemKind kind(int value)
    {
        if (value > static_cast<int>(ItemKind::Pinwheel)) {
            m_valid = false;
            return ItemKind::Rail;
        }
        return static_cast<ItemKind>(value);
    }

private:
    const QByteArray& m_data;
    qsizetype m_position = 0;
    bool m_valid = true;
};

bool readLayout(const QByteArray& data, TrackLayout* layout)
{
    Reader in(data);
    const quint8 directions = in.byte();
    layout->initialDirection = directionFromRotation(directions & 3);
    layout->mapNorth = directionFromRotation(directions >> 2 & 3);
    layout->msPerTile = std::max(kMinMsPerTile, static_cast<int>(in.number(kMaxMsPerTile)));

    const int left = in.coordinate();
    const int top = in.coordinate();
    const quint64 columns = in.number(kMaxCoordinate - left + 1);
    const quint64 rows = in.number(kMaxCoordinate - top + 1);
    const quint64 count = in.number(kMaxItems);
    if (!in.isValid() || (count > 0 && (columns == 0 || rows == 0))) {
        return false;
    }

    const quint64 cellCount = (quint64(kMaxLayer) + 1) * rows * columns; // below 2^63
    layout->items.resize(static_cast<qsizetype>(count));
    quint64 position = 0;
    for (Item& item : layout->items) {
        position += in.number(cellCount);
        if (!in.isValid() || position >= cellCount) {
            return false;
        }
        item.anchor = QPoint(left + static_cast<int>(position % columns),
                             top + static_cast<int>(position / columns % rows));
        item.layer = static_cast<int>(position / columns / rows);
    }
    for (Item& item : layout->items) {
        const quint8 packed = in.byte();
        item.kind = in.kind(packed & 15);
        item.rotationQuarters = packed >> 4 & 3;
        item.built = packed >> 6 & 1;
    }

    const quint64 ownedKinds = in.number(static_cast<int>(ItemKind::Pinwheel) + 1);
    for (quint64 i = 0; i < ownedKinds; ++i) {
        const ItemKind kind = in.kind(in.byte());
        layout->ownedItems.insert(kind, static_cast<int>(in.number(kMaxOwnedCount)));
    }
    return in.isValid() && in.atEnd();
}

} // namespace

QByteArray packLayout(const TrackLayout& layout)
{
    if (quint64(layout.items.size()) > kMaxItems) {
        return {};
    }

    int left = 0;
    int top = 0;
    int right = -1;
    int bottom = -1;
    if (!layout.items.isEmpty()) {
        left = right = layout.items.first().anchor.x();
        top = bottom = layout.items.first().anchor.y();
    }
    for (const Item& item : layout.items) {
        left = std::min(left, item.anchor.x());
        right = std::max(right, item.anchor.x());
        top = std::min(top, item.anchor.y());
        bottom = std::max(bottom, item.anchor.y());
    }
    const quint64 columns = right - left + 1;
    const quint64 rows = bottom - top + 1;

    struct Cell {
        quint64 position;
        quint8 packed;
    };
    QVector<Cell> cells;
    cells.reserve(layout.items.size());
    for (const Item& item : layout.items) {
        cells.push_back({(quint64(item.layer) * rows + quint64(item.anchor.y() - top)) * columns
                             + quint64(item.anchor.x() - left),
                         static_cast<quint8>(static_cast<int>(item.kind)
                                             | normalizedRotationQuarters(item.rotationQuarters) << 4
                                             | (item.built ? 1 : 0) << 6)});
    }
    // The handcar is in the same cell as its rail: always in the same order, so
    // that equal maps have equal links.
    std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) {
        return a.position != b.position ? a.position < b.position : a.packed < b.packed;
    });

    QByteArray data;
    data.append(static_cast<char>(directionToRotation(layout.initialDirection)
                                  | directionToRotation(layout.mapNorth) << 2));
    writeNumber(data, layout.msPerTile);
    writeSigned(data, left);
    writeSigned(data, top);
    writeNumber(data, columns);
    writeNumber(data, rows);
    writeNumber(data, cells.size());
    quint64 previous = 0;
    for (const Cell& cell : cells) {
        writeNumber(data, cell.position - previous);
        previous = cell.position;
    }
    for (const Cell& cell : cells) {
        data.append(static_cast<char>(cell.packed));
    }
    writeNumber(data, layout.ownedItems.size());
    for (auto it = layout.ownedItems.cbegin(); it != layout.ownedItems.cend(); ++it) {
        data.append(static_cast<char>(it.key()));
        writeNumber(data, std::max(0, it.value()));
    }

    const QByteArray compressed = qCompress(data, 9);
    Q_ASSERT(compressed.mid(kLengthPrefixSize, kZlibHeader.size()) == kZlibHeader);
    const QByteArray packed = kFormatVersion + compressed.mid(kLengthPrefixSize + kZlibHeader.size());
    return packed.size() <= kMaxPackedSize ? packed : QByteArray();
}

bool unpackLayout(const QByteArray& packed, TrackLayout* layout, QString* error)
{
    if (!packed.isEmpty() && packed.front() > kFormatVersion) {
        if (error) {
            *error = QCoreApplication::translate("LayoutCodec", "This link was made by a newer version of Railtune.");
        }
        return false;
    }

    TrackLayout parsed;
    bool ok = packed.size() > 1 && packed.size() <= kMaxPackedSize && packed.front() == kFormatVersion;
    if (ok) {
        // The length is only a hint for qUncompress(), which grows the buffer.
        const QByteArray lengthHint(kLengthPrefixSize, '\0');
        const QByteArray data = qUncompress(lengthHint + kZlibHeader + packed.mid(1));
        ok = !data.isEmpty() && readLayout(data, &parsed);
    }
    if (!ok) {
        if (error) {
            *error = QCoreApplication::translate("LayoutCodec", "The link is incomplete or damaged. Ask for it again.");
        }
        return false;
    }
    *layout = parsed;
    return true;
}
