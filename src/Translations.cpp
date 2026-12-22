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
    installTranslator(app, QStringLiteral("qtbase"), QLibraryInfo::path(QLibraryInfo::TranslationsPath));
    installTranslator(app, QStringLiteral("pktracks"), QStringLiteral(":/i18n"));
}
