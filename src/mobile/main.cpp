#include "GridCanvasItem.h"
#include "MidiImportController.h"
#include "PlannerSession.h"
#include "Translations.h"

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
    QCoreApplication::setApplicationName(QStringLiteral("PokopiaTrackPlanner"));
    QQuickStyle::setStyle(QStringLiteral("Material"));

    qmlRegisterType<GridCanvasItem>("PokopiaMobile", 1, 0, "GridCanvasItem");
    qmlRegisterType<PlannerSession>("PokopiaMobile", 1, 0, "PlannerSession");
    qmlRegisterType<MidiImportController>("PokopiaMobile", 1, 0, "MidiImportController");

    PlannerSession session;
    MidiImportController midiImport;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("plannerSession"), &session);
    engine.rootContext()->setContextProperty(QStringLiteral("midiImport"), &midiImport);
    engine.rootContext()->setContextProperty(
        QStringLiteral("pktracksIsAndroid"),
#ifdef Q_OS_ANDROID
        true
#else
        false
#endif
    );

    const QUrl url(QStringLiteral("qrc:/qt/qml/PokopiaMobile/Main.qml"));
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
    engine.loadFromModule("PokopiaMobile", "Main");

#ifndef Q_OS_ANDROID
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
