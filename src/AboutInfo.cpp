// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutInfo.h"

#include <QtCore/QFile>
#include <QtCore/QtGlobal>

#ifdef Q_OS_WASM
#  include <emscripten/version.h>
#endif

namespace {

// Lines at least this long were broken to fit the page, not to end a sentence.
constexpr int kWrappedLineLength = 55;

bool isRule(const QString& line)
{
    return !line.isEmpty() && line.count(line.front()) == line.size();
}

bool continuesPreviousLine(const QString& previous, const QString& line)
{
    return previous.size() >= kWrappedLineLength && !isRule(previous) && !isRule(line)
        && !line.startsWith(QLatin1String("Copyright"), Qt::CaseInsensitive)
        && !line.startsWith(QLatin1String("(c)"), Qt::CaseInsensitive)
        && !line.startsWith(QLatin1String("License:")) && !line.startsWith(QLatin1String("http"))
        && !line.startsWith(QLatin1String("- ")) && !line.startsWith(QLatin1String("* "));
}

} // namespace

QString AboutInfo::name()
{
    return QStringLiteral("Railtune");
}

QString AboutInfo::version()
{
    return QStringLiteral(RAILTUNE_VERSION);
}

QString AboutInfo::description()
{
    return tr("Plan music tracks for the game Pokémon Pokopia.");
}

QString AboutInfo::copyright()
{
    return QStringLiteral("Copyright © 2026 Push X! <pushx.br@gmail.com>");
}

QString AboutInfo::licenseNotice()
{
    return tr("Railtune is free software: you can redistribute it and/or modify it under the terms of "
              "the GNU General Public License as published by the Free Software Foundation, either "
              "version 3 of the License, or (at your option) any later version. "
              "It comes with ABSOLUTELY NO WARRANTY.");
}

QString AboutInfo::disclaimer()
{
    return tr("Unofficial, fan-made tool. Not affiliated with or endorsed by Nintendo, The Pokémon "
              "Company or any other rights holder. Pokémon and Pokopia are trademarks of their "
              "respective owners.");
}

QString AboutInfo::sourceUrl()
{
    return QStringLiteral("https://github.com/xiluembo/pktracker");
}

QString AboutInfo::licenseFile()
{
    return QStringLiteral("GPL-3.0.txt");
}

QList<ThirdPartyComponent> AboutInfo::components()
{
    const QString qtVersion = QString::fromLatin1(qVersion());
    const QString qtSource = QStringLiteral("https://download.qt.io/official_releases/qt/%1/%2/")
                                 .arg(qtVersion.section(QLatin1Char('.'), 0, 1), qtVersion);

    QList<ThirdPartyComponent> list;
    list.append({
        QStringLiteral("Qt"),
        qtVersion,
        tr("Application framework: interface, audio and file access."),
        QStringLiteral("Copyright © The Qt Company Ltd. and other contributors"),
#ifdef Q_OS_WASM
        // The browser platform plugin is not available under the LGPL.
        QStringLiteral("GPL-3.0-only"),
        qtSource,
        licenseFile(),
#else
        QStringLiteral("LGPL-3.0-only"),
        qtSource,
        QStringLiteral("LGPL-3.0.txt"),
#endif
    });
    list.append({
        tr("Third-party code in Qt"),
        QString(),
        tr("Libraries, fonts and data included in Qt, such as FreeType, HarfBuzz, libpng and PCRE2."),
        tr("Several authors, listed in the license text"),
        tr("Several licenses"),
        qtSource,
        QStringLiteral("qt-third-party.txt"),
    });
    list.append({
        QStringLiteral("midifile"),
        QString(),
        tr("Reads MIDI files."),
        QStringLiteral("Copyright © 1999-2018 Craig Stuart Sapp"),
        QStringLiteral("BSD-2-Clause"),
        QStringLiteral("https://github.com/craigsapp/midifile"),
        QStringLiteral("midifile.txt"),
    });
#ifndef Q_OS_WASM
    list.append({
        QStringLiteral("FFmpeg"),
        QString(),
        tr("Audio and video library used by Qt Multimedia."),
        QStringLiteral("Copyright © The FFmpeg developers"),
        QStringLiteral("LGPL-2.1-or-later"),
        QStringLiteral("https://ffmpeg.org/"),
        QStringLiteral("LGPL-2.1.txt"),
    });
#endif
#ifdef Q_OS_ANDROID
    list.append({
        QStringLiteral("AndroidX Core"),
        QString(),
        tr("Android support library used by Qt, with its AndroidX and Kotlin dependencies."),
        QStringLiteral("Copyright © The Android Open Source Project, JetBrains s.r.o. and contributors"),
        QStringLiteral("Apache-2.0"),
        QStringLiteral("https://developer.android.com/jetpack/androidx"),
        QStringLiteral("Apache-2.0.txt"),
    });
#endif
#ifdef Q_OS_WASM
    list.append({
        QStringLiteral("QR Code generator library"),
        QString(),
        tr("Draws the QR code of a shared map."),
        QStringLiteral("Copyright © Project Nayuki"),
        QStringLiteral("MIT"),
        QStringLiteral("https://github.com/nayuki/QR-Code-generator"),
        QStringLiteral("qr-code-generator.txt"),
    });
    list.append({
        QStringLiteral("Emscripten"),
        QStringLiteral("%1.%2.%3")
            .arg(__EMSCRIPTEN_MAJOR__)
            .arg(__EMSCRIPTEN_MINOR__)
            .arg(__EMSCRIPTEN_TINY__),
        tr("Runtime of the WebAssembly build, with the musl C library."),
        QStringLiteral("Copyright © 2010-2014 Emscripten authors; © 2005-2020 Rich Felker, et al. (musl)"),
        QStringLiteral("(MIT OR NCSA) AND MIT"),
        QStringLiteral("https://github.com/emscripten-core/emscripten"),
        QStringLiteral("emscripten.txt"),
    });
#endif
#if defined(_LIBCPP_VERSION) && !defined(Q_OS_DARWIN)
    // On Apple systems it is part of the system instead.
    list.append({
        QStringLiteral("LLVM libc++"),
        QString(),
        tr("C++ standard library."),
        QStringLiteral("Copyright © LLVM project contributors"),
        QStringLiteral("Apache-2.0 WITH LLVM-exception"),
        QStringLiteral("https://github.com/llvm/llvm-project"),
        QStringLiteral("libcxx.txt"),
    });
#endif
    return list;
}

QString AboutInfo::licenseText(const QString& licenseFile)
{
    QFile file(QStringLiteral(":/licenses/") + licenseFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

QStringList AboutInfo::licenseParagraphs(const QString& licenseFile)
{
    QStringList paragraphs;
    QString paragraph;
    QString previous;
    const auto finishParagraph = [&]() {
        if (!paragraph.isEmpty()) {
            paragraphs.append(paragraph);
        }
        paragraph.clear();
        previous.clear();
    };

    const QStringList lines = licenseText(licenseFile).split(QLatin1Char('\n'));
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            finishParagraph();
        } else if (isRule(line) && line.size() > 3) {
            finishParagraph(); // too wide for the screens this is meant for
        } else {
            if (!paragraph.isEmpty()) {
                paragraph += QLatin1Char(continuesPreviousLine(previous, line) ? ' ' : '\n');
            }
            paragraph += line;
            previous = line;
        }
    }
    finishParagraph();
    return paragraphs;
}
