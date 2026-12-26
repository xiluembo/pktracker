// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutInfo.h"
#include "ItemIcon.h"
#include "MidiImportController.h"

#include <MidiFile.h>

#include <QtQml/QQmlComponent>
#include <QtQml/QQmlContext>
#include <QtQml/QQmlEngine>
#include <QtTest/QtTest>

class TestMobileQml : public QObject {
    Q_OBJECT

private slots:
    void gridDivisorControlFollowsTheController();
    void importPagePlaysThePreview();
    void aboutPagesLoad();
};

namespace {

// Lays out the QML files as the "RailtuneUi" module the app compiles in.
bool makeModule(const QString& root)
{
    const QDir source(QStringLiteral(PKTRACKS_ROOT "/src/mobile/qml"));
    const QString target = root + QStringLiteral("/RailtuneUi");
    if (!QDir().mkpath(target)) {
        return false;
    }
    QByteArray qmldir = "module RailtuneUi\n";
    for (const QString& name : source.entryList({QStringLiteral("*.qml")}, QDir::Files)) {
        if (!QFile::copy(source.filePath(name), target + QLatin1Char('/') + name)) {
            return false;
        }
        const bool singleton = name == QLatin1String("Theme.qml") || name == QLatin1String("Icons.qml");
        qmldir += (singleton ? "singleton " : "") + QFileInfo(name).baseName().toUtf8()
                  + " 1.0 " + name.toUtf8() + '\n';
    }
    QFile file(target + QStringLiteral("/qmldir"));
    return file.open(QIODevice::WriteOnly) && file.write(qmldir) == qmldir.size();
}

} // namespace

void TestMobileQml::gridDivisorControlFollowsTheController()
{
    // Eighth notes: the suggested divisor differs from the profile default.
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("eighths.mid"));
    smf::MidiFile midi;
    midi.setTicksPerQuarterNote(480);
    midi.addTempo(0, 0, 120);
    for (int i = 0; i < 16; ++i) {
        midi.addNoteOn(0, i * 240, 0, 60 + i % 5, 90);
        midi.addNoteOff(0, (i + 1) * 240, 0, 60 + i % 5);
    }
    midi.sortTracks();
    QVERIFY(midi.write(path.toStdString()));

    QVERIFY(makeModule(dir.path()));
    qmlRegisterType<ItemIcon>("RailtuneUi", 1, 0, "ItemIcon");

    MidiImportController controller;
    const int defaultDivisor = controller.gridDivisor();

    QQmlEngine engine;
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("midiImport"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("pktracksIsWeb"), false);
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        dir.filePath(QStringLiteral("RailtuneUi/MidiImportPage.qml"))));
    const QScopedPointer<QObject> page(component.create());
    QVERIFY2(page, qPrintable(component.errorString()));
    auto* control = page->findChild<QObject*>(QStringLiteral("gridDivisorControl"));
    QVERIFY(control);
    const auto shownDivisor = [control]() {
        const int index = control->property("currentIndex").toInt();
        return control->property("model").toStringList().value(index).toInt();
    };

    // The page exists before the file is chosen, as in the app.
    QVERIFY(controller.loadMidi(path));
    QVERIFY(controller.gridDivisor() != defaultDivisor);
    QTRY_COMPARE(shownDivisor(), controller.gridDivisor());
}

void TestMobileQml::importPagePlaysThePreview()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("song.mid"));
    smf::MidiFile midi;
    midi.setTicksPerQuarterNote(480);
    midi.addTempo(0, 0, 120);
    for (int i = 0; i < 16; ++i) {
        midi.addNoteOn(0, i * 480, 0, 60 + i % 5, 90);
        midi.addNoteOff(0, (i + 1) * 480, 0, 60 + i % 5);
    }
    midi.sortTracks();
    QVERIFY(midi.write(path.toStdString()));
    QVERIFY(makeModule(dir.path()));
    qmlRegisterType<ItemIcon>("RailtuneUi", 1, 0, "ItemIcon");

    MidiImportController controller;
    QVERIFY(controller.loadMidi(path));
    SongPreview* preview = controller.preview();

    QQmlEngine engine;
    QSignalSpy warnings(&engine, &QQmlEngine::warnings);
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("midiImport"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("pktracksIsWeb"), false);
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        dir.filePath(QStringLiteral("RailtuneUi/MidiImportPage.qml"))));
    QScopedPointer<QObject> page(component.create());
    QVERIFY2(page, qPrintable(component.errorString()));

    auto* playButton = page->findChild<QObject*>(QStringLiteral("previewPlayButton"));
    auto* versions = page->findChild<QObject*>(QStringLiteral("previewVersionControl"));
    QVERIFY(playButton);
    QVERIFY(versions);
    QVERIFY(QMetaObject::invokeMethod(versions, "activated", Q_ARG(int, 1)));
    QVERIFY(preview->isAdapted());
    QCOMPARE(versions->property("currentIndex").toInt(), 1);
    QVERIFY(QMetaObject::invokeMethod(playButton, "clicked"));
    QVERIFY(preview->isPlaying());
    QCOMPARE(playButton->property("glyph").toString(), QStringLiteral("pause"));
    QVERIFY(QMetaObject::invokeMethod(playButton, "clicked"));
    QVERIFY(!preview->isPlaying());

    // Closing the page stops the sound.
    preview->playTrack(0);
    QCOMPARE(preview->playingTrack(), 0);
    page.reset();
    QCOMPARE(preview->playingTrack(), -1);
    QCOMPARE(warnings.count(), 0);
}

void TestMobileQml::aboutPagesLoad()
{
    QTemporaryDir dir;
    QVERIFY(makeModule(dir.path()));

    AboutInfo aboutInfo;
    QQmlEngine engine;
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("aboutInfo"), &aboutInfo);
    const auto create = [&](const char* file, const QVariantMap& properties = {}) {
        QQmlComponent component(&engine, QUrl::fromLocalFile(
            dir.filePath(QLatin1String("RailtuneUi/") + QLatin1String(file))));
        QObject* page = component.createWithInitialProperties(properties);
        if (!page) {
            qWarning().noquote() << component.errorString();
        }
        return page;
    };
    QSignalSpy warnings(&engine, &QQmlEngine::warnings);

    const QScopedPointer<QObject> about(create("AboutPage.qml"));
    QVERIFY(about);

    const QScopedPointer<QObject> thirdParty(create("ThirdPartyPage.qml"));
    QVERIFY(thirdParty);
    auto* components = thirdParty->findChild<QObject*>(QStringLiteral("componentList"));
    QVERIFY(components);
    QCOMPARE(components->property("count").toInt(), int(AboutInfo::components().size()));

    const QScopedPointer<QObject> license(
        create("LicensePage.qml", {{QStringLiteral("licenseFile"), AboutInfo::licenseFile()}}));
    QVERIFY(license);
    auto* text = license->findChild<QObject*>(QStringLiteral("licenseView"));
    QVERIFY(text);
    QVERIFY(text->property("count").toInt() > 0);

    QCOMPARE(warnings.count(), 0);
}

QTEST_MAIN(TestMobileQml)
#include "tst_mobile_qml.moc"
