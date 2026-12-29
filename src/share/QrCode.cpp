// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "share/QrCode.h"

#include <qrcodegen.h>

#include <iterator>
#include <vector>

namespace {

constexpr int kMargin = 4;         // modules, from the QR code standard
constexpr int kMaxDigits = 7089;   // of the largest QR code

} // namespace

QImage makeQrCode(const ShareLink& link)
{
    if (link.qrDigits.isEmpty() || link.qrPrefix.size() + link.qrDigits.size() > kMaxDigits) {
        return {};
    }

    std::vector<uint8_t> prefixBuffer(
        qrcodegen_calcSegmentBufferSize(qrcodegen_Mode_BYTE, link.qrPrefix.size()));
    std::vector<uint8_t> digitsBuffer(
        qrcodegen_calcSegmentBufferSize(qrcodegen_Mode_NUMERIC, link.qrDigits.size()));
    const qrcodegen_Segment segments[] = {
        qrcodegen_makeBytes(reinterpret_cast<const uint8_t*>(link.qrPrefix.constData()),
                            link.qrPrefix.size(), prefixBuffer.data()),
        qrcodegen_makeNumeric(link.qrDigits.constData(), digitsBuffer.data()),
    };

    // The lowest error correction keeps the modules large, which matters more on a
    // screen. It is raised when that does not take a larger code.
    std::vector<uint8_t> temporary(qrcodegen_BUFFER_LEN_MAX);
    std::vector<uint8_t> code(qrcodegen_BUFFER_LEN_MAX);
    if (!qrcodegen_encodeSegments(segments, std::size(segments), qrcodegen_Ecc_LOW,
                                  temporary.data(), code.data())) {
        return {};
    }

    const int size = qrcodegen_getSize(code.data());
    QImage image(size + 2 * kMargin, size + 2 * kMargin, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (qrcodegen_getModule(code.data(), x, y)) {
                image.setPixel(x + kMargin, y + kMargin, qRgb(0, 0, 0));
            }
        }
    }
    return image;
}
