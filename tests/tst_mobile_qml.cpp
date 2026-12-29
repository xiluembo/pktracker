// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutInfo.h"
#include "ItemIcon.h"
#include "MidiImportController.h"
#include "PlannerSession.h"

#include <MidiFile.h>

#include <QtQml/QQmlComponent>
#include <QtQml/QQmlContext>
#include <QtQml/QQmlEngine>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtQuickControls2/QQuickStyle>
#include <QtTest/QtTest>

namespace {

// Also finds what a Repeater creates, which findChildren() does not.
QVector<QQuickItem*> visualChildren(QObject* root, const QString& name)
{
    QVector<QQuickItem*> found;
    if (auto* item = qobject_cast<QQuickItem*>(root)) {
        for (QQuickItem* child : item->childItems()) {
            if (child->objectName() == name) {
                found.push_back(child);
            }
            found += visualChildren(child, name);
        }
    }
    return found;
}

} // namespace

class TestMobileQml : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void gridDivisorControlFollowsTheController();
    void importPagePlaysThePreview();
    void aboutPagesLoad();
    void buildBarShowsTheProgress();
    void materialsPageFollowsTheInventory();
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

void TestMobileQml::initTestCase()
{
    // As in the app. The native styles of Windows and macOS warn about every
    // customized control.
    QQuickStyle::setStyle(QStringLiteral("Material"));
}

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

void TestMobileQml::buildBarShowsTheProgress()
{
    QTemporaryDir dir;
    QVERIFY(makeModule(dir.path()));

    PlannerSession session;
    for (int x = 0; x < 4; ++x) {
        QVERIFY(session.model().addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    session.setBuildMode(true);

    QQmlEngine engine;
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("plannerSession"), &session);
    QSignalSpy warnings(&engine, &QQmlEngine::warnings);
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        dir.filePath(QStringLiteral("RailtuneUi/BuildBar.qml"))));
    const QScopedPointer<QObject> bar(component.create());
    QVERIFY2(bar, qPrintable(component.errorString()));
    const auto child = [&](const char* name) { return bar->findChild<QObject*>(QLatin1String(name)); };
    QObject* label = child("layerProgressLabel");
    QObject* next = child("nextMissingButton");
    QVERIFY(label && next && child("areaButton") && child("materialsButton") && child("leaveBuildButton"));

    session.handleRectSelection(0, 0, 2, 0);
    QCOMPARE(label->property("text").toString(), QStringLiteral("Layer 0: 3 of 4"));
    QVERIFY(QMetaObject::invokeMethod(next, "click"));
    QCOMPARE(session.selectedItemIds(), QVector<int>{session.model().items().last().id});
    session.handleCellClicked(3, 0, 0);
    QVERIFY(!next->property("enabled").toBool());

    QVERIFY(QMetaObject::invokeMethod(child("leaveBuildButton"), "click"));
    QVERIFY(!session.isBuildMode());
    QCOMPARE(warnings.count(), 0);
}

void TestMobileQml::materialsPageFollowsTheInventory()
{
    QTemporaryDir dir;
    QVERIFY(makeModule(dir.path()));

    PlannerSession session;
    for (int x = 0; x < 12; ++x) {
        QVERIFY(session.model().addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    QVERIFY(session.model().addItem(ItemKind::BooBox, QPoint(0, 3), 0, 0));
    session.setBuildMode(true);

    QQmlEngine engine;
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("plannerSession"), &session);
    QSignalSpy warnings(&engine, &QQmlEngine::warnings);
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        dir.filePath(QStringLiteral("RailtuneUi/MaterialsPage.qml"))));
    const QScopedPointer<QObject> page(component.create());
    QVERIFY2(page, qPrintable(component.errorString()));

    // In the order of ItemKind: the box, then the rails.
    const auto spins = visualChildren(page.data(), QStringLiteral("inventorySpinBox"));
    const auto labels = visualChildren(page.data(), QStringLiteral("itemNeedLabel"));
    QCOMPARE(spins.size(), 2);
    const auto materials = [&]() {
        QStringList parts;
        for (const QVariant& entry : page->property("materials").toList()) {
            parts.push_back(entry.toMap().value(QStringLiteral("quantity")).toString() + QLatin1Char(' ')
                            + entry.toMap().value(QStringLiteral("name")).toString());
        }
        return parts;
    };
    QCOMPARE(materials(), (QStringList{QStringLiteral("2 Iron ingot"), QStringLiteral("2 Stone")}));
    QCOMPARE(visualChildren(page.data(), QStringLiteral("craftingNote")).size(), 2);

    QQuickWindow window;
    window.resize(400, 800);
    qobject_cast<QQuickItem*>(page.data())->setParentItem(window.contentItem());
    qobject_cast<QQuickItem*>(page.data())->setSize(window.size());
    window.show();
    window.requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* field = spins[1]->property("contentItem").value<QQuickItem*>();
    QVERIFY(field);
    field->forceActiveFocus();
    QVERIFY(QMetaObject::invokeMethod(field, "selectAll"));
    QTest::keyClick(&window, Qt::Key_1);
    QTest::keyClick(&window, Qt::Key_1); // counts at once, without leaving the field
    QCOMPARE(labels[1]->property("text").toString(), QStringLiteral("1 of 12 missing"));
    // It still follows the inventory after being typed into.
    session.handleRectSelection(0, 0, 1, 0);
    QCOMPARE(spins[1]->property("value").toInt(), 9);
    session.undo();
    session.setInventoryCount(static_cast<int>(ItemKind::Rail), 3);
    QCOMPARE(spins[1]->property("value").toInt(), 3);
    QCOMPARE(labels[1]->property("text").toString(), QStringLiteral("9 of 12 missing"));
    QCOMPARE(materials(), (QStringList{QStringLiteral("1 Iron ingot"), QStringLiteral("1 Stone")}));

    QObject* method = page->findChild<QObject*>(QStringLiteral("methodControl"));
    QVERIFY(method);
    QVERIFY(QMetaObject::invokeMethod(method, "activated", Q_ARG(int, 1)));
    QCOMPARE(materials(), (QStringList{QStringLiteral("9 Pokémetal"), QStringLiteral("5 Rare Pokémetal")}));
    QCOMPARE(page->property("printing").toBool(), true);

    QCOMPARE(warnings.count(), 0);
}

QTEST_MAIN(TestMobileQml)
#include "tst_mobile_qml.moc"
