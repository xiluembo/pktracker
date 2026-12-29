// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutInfo.h"
#include "GridCanvasItem.h"
#include "ItemIcon.h"
#include "MidiImportController.h"
#include "PlannerSession.h"
#include "QrCodeItem.h"
#include "Translations.h"
#ifdef Q_OS_WASM
#  include "ShareController.h"
#  include "WebFileBridge.h"
#  include "web/WebFiles.h"
#  include "web/WebPage.h"
#endif

#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtQml/QQmlApplicationEngine>
#include <QtQml/QQmlContext>
#include <QtQuick/QQuickWindow>
#include <QtQuickControls2/QQuickStyle>

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    installTranslations(app);
    QCoreApplication::setOrganizationName(QStringLiteral("pktracks"));
    QCoreApplication::setApplicationName(QStringLiteral("Railtune"));
    QQuickStyle::setStyle(QStringLiteral("Material"));

    qmlRegisterType<GridCanvasItem>("RailtuneUi", 1, 0, "GridCanvasItem");
    qmlRegisterType<ItemIcon>("RailtuneUi", 1, 0, "ItemIcon");
    qmlRegisterType<QrCodeItem>("RailtuneUi", 1, 0, "QrCodeItem");
    qmlRegisterType<PlannerSession>("RailtuneUi", 1, 0, "PlannerSession");
    qmlRegisterType<MidiImportController>("RailtuneUi", 1, 0, "MidiImportController");

    PlannerSession session;
    MidiImportController midiImport;
    AboutInfo aboutInfo;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("plannerSession"), &session);
    engine.rootContext()->setContextProperty(QStringLiteral("midiImport"), &midiImport);
    engine.rootContext()->setContextProperty(QStringLiteral("aboutInfo"), &aboutInfo);
    engine.rootContext()->setContextProperty(
        QStringLiteral("pktracksIsAndroid"),
#ifdef Q_OS_ANDROID
        true
#else
        false
#endif
    );

    engine.rootContext()->setContextProperty(
        QStringLiteral("pktracksIsWeb"),
#ifdef Q_OS_WASM
        true
#else
        false
#endif
    );
#ifdef Q_OS_WASM
    WebFileBridge webFiles(&session, &midiImport);
    engine.rootContext()->setContextProperty(QStringLiteral("webFiles"), &webFiles);
    ShareController share(&session, WebPage::siteUrl());
    engine.rootContext()->setContextProperty(QStringLiteral("mapShare"), &share);
    QObject::connect(&session, &PlannerSession::dirtyChanged, &app, [&session]() {
        WebFiles::setUnsavedChanges(session.isDirty());
    });
#endif

    const QUrl url(QStringLiteral("qrc:/qt/qml/RailtuneUi/Main.qml"));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreated,
        &app,
        [url](QObject* obj, const QUrl& objUrl) {
            if (!obj && url == objUrl) {
                QCoreApplication::exit(-1);
            }
        },
        Qt::QueuedConnection);
    engine.loadFromModule("RailtuneUi", "Main");
#ifdef Q_OS_WASM
    // Once the interface is there to show an error.
    QTimer::singleShot(0, &session, [&session]() {
        session.openSharedLayout(WebPage::fragment());
        WebPage::reloadOnNewFragment();
    });
#endif

#if !defined(Q_OS_ANDROID) && !defined(Q_OS_WASM)
    if (!engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            window->setWidth(400);
            window->setHeight(800);
            window->setMinimumWidth(360);
            window->setMinimumHeight(640);
        }
    }
#endif

    return app.exec();
}
