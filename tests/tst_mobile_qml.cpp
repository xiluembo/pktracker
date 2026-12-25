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
};

namespace {

// Lays out the QML files as the "PokopiaMobile" module the app compiles in.
bool makeModule(const QString& root)
{
    const QDir source(QStringLiteral(PKTRACKS_ROOT "/src/mobile/qml"));
    const QString target = root + QStringLiteral("/PokopiaMobile");
    if (!QDir().mkpath(target)) {
        return false;
    }
    QByteArray qmldir = "module PokopiaMobile\n";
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
    qmlRegisterType<ItemIcon>("PokopiaMobile", 1, 0, "ItemIcon");

    MidiImportController controller;
    const int defaultDivisor = controller.gridDivisor();

    QQmlEngine engine;
    engine.addImportPath(dir.path());
    engine.rootContext()->setContextProperty(QStringLiteral("midiImport"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("pktracksIsWeb"), false);
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        dir.filePath(QStringLiteral("PokopiaMobile/MidiImportPage.qml"))));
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

QTEST_MAIN(TestMobileQml)
#include "tst_mobile_qml.moc"
