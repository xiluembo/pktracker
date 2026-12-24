#include "MidiImportController.h"

#include <MidiFile.h>

#include <QtQml/QQmlComponent>
#include <QtQml/QQmlContext>
#include <QtQml/QQmlEngine>
#include <QtTest/QtTest>

class TestMobileQml : public QObject {
    Q_OBJECT

private slots:
    void gridDivisorComboFollowsTheController();
};

void TestMobileQml::gridDivisorComboFollowsTheController()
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

    MidiImportController controller;
    const int defaultDivisor = controller.gridDivisor();

    QQmlEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("midiImport"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("pktracksIsWeb"), false);
    QQmlComponent component(&engine, QUrl::fromLocalFile(
        QStringLiteral(PKTRACKS_ROOT "/src/mobile/qml/MidiImportPage.qml")));
    const QScopedPointer<QObject> page(component.create());
    QVERIFY2(page, qPrintable(component.errorString()));
    auto* combo = page->findChild<QObject*>(QStringLiteral("gridDivisorCombo"));
    QVERIFY(combo);

    // The page exists before the file is chosen, as in the app.
    QVERIFY(controller.loadMidi(path));
    QVERIFY(controller.gridDivisor() != defaultDivisor);
    QTRY_COMPARE(combo->property("currentText").toString(), QString::number(controller.gridDivisor()));
}

QTEST_MAIN(TestMobileQml)
#include "tst_mobile_qml.moc"
