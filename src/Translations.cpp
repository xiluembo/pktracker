// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Translations.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QLibraryInfo>
#include <QtCore/QLocale>
#include <QtCore/QTranslator>

namespace {

void installTranslator(QCoreApplication& app, const QString& baseName, const QString& directory)
{
    auto* translator = new QTranslator(&app);
    if (translator->load(QLocale(), baseName, QStringLiteral("_"), directory)) {
        app.installTranslator(translator);
    } else {
        delete translator;
    }
}

} // namespace

void installTranslations(QCoreApplication& app)
{
    // Standard Qt texts (dialog buttons, file dialogs), then the application's own.
#ifdef Q_OS_WASM
    // There is no Qt installation in the browser: the catalog is embedded.
    installTranslator(app, QStringLiteral("qtbase"), QStringLiteral(":/i18n"));
#else
    installTranslator(app, QStringLiteral("qtbase"), QLibraryInfo::path(QLibraryInfo::TranslationsPath));
#endif
    installTranslator(app, QStringLiteral("pktracks"), QStringLiteral(":/i18n"));
}
