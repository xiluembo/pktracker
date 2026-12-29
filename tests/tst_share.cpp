// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "GridModel.h"
#include "LayoutCodec.h"
#include "ShareLink.h"
#include "generator/NoteMapping.h"
#include "generator/TrackGenerator.h"
#include "share/QrCode.h"
#include "share/ShareDialog.h"

#include <QtCore/QJsonDocument>
#include <QtGui/QClipboard>
#include <QtTest/QtTest>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>

#include <algorithm>
#include <tuple>

namespace {

const QString kSite = QStringLiteral("https://xiluembo.github.io/pktracker/");

QString fragmentOf(const QString& url)
{
    return url.mid(url.indexOf(QLatin1Char('#')));
}

QByteArray fileText(TrackLayout layout)
{
    // Shared maps come back in reading order.
    std::stable_sort(layout.items.begin(), layout.items.end(), [](const Item& a, const Item& b) {
        return std::make_tuple(a.layer, a.anchor.y(), a.anchor.x(), a.kind)
            < std::make_tuple(b.layer, b.anchor.y(), b.anchor.x(), b.kind);
    });
    return QJsonDocument(layoutToJson(layout)).toJson();
}

TrackLayout sampleLayout()
{
    TrackLayout layout;
    layout.msPerTile = 125;
    layout.initialDirection = Direction::East;
    layout.mapNorth = Direction::West;
    layout.items = {
        Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0, true},
        Item{0, ItemKind::Rail, QPoint(1, 0), 0, 0},
        Item{0, ItemKind::Rail, QPoint(2, 0), 0, 0},
        Item{0, ItemKind::Laser, QPoint(1, -1), 2, 0},
        Item{0, ItemKind::MusicMi, QPoint(1, -2), 2, 0},
        Item{0, ItemKind::BigDrum, QPoint(-3, 5), 1, 2, true},
        Item{0, ItemKind::Pinwheel, QPoint(7, -9), 0, 5},
        Item{0, ItemKind::Handcar, QPoint(0, 0), 0, 0},
    };
    layout.ownedItems = {{ItemKind::Rail, 40}, {ItemKind::Pinwheel, 300}};
    return layout;
}

// A long song: a phrase of eight bars that comes back with some changes.
TrackLayout longTrack(TrackGeometry geometry)
{
    QuantizedSong song;
    int melody = 60;
    for (int step = 0; step < 16 * 64; step += 2) {
        const int phrase = step % (16 * 8);
        melody = 60 + (phrase * 7 + (step / (16 * 24)) * (phrase % 5)) % 13;
        QVector<int> notes{melody};
        if (step % 4 == 0) {
            notes << 48 + (step / 16 % 4) * 2;
        }
        QVector<StepNote> chord;
        for (int midi : notes) {
            const auto mat = matForMidi(midi);
            StepNote note;
            note.midi = midi;
            note.kind = mat->first;
            note.rotationQuarters = mat->second;
            chord.push_back(note);
        }
        song.steps.insert(step, chord);
        song.lastStep = step;
        song.totalNotes += chord.size();
    }
    ImportProfile profile;
    profile.geometry = geometry;
    return generateTrack(song, profile).layout;
}

// Nothing repeats, so it does not compress.
TrackLayout noise(int count)
{
    QRandomGenerator random(1);
    TrackLayout layout;
    for (int i = 0; i < count; ++i) {
        layout.items.push_back(Item{0, static_cast<ItemKind>(random.bounded(8)),
                                    QPoint(random.bounded(500), i), random.bounded(4), 0});
    }
    return layout;
}

} // namespace

class TestShare : public QObject {
    Q_OBJECT

private slots:
    void linksKeepTheWholeMap();
    void linksKeepExtremePositions();
    void oldLinksKeepWorking();
    void theOrderOfTheItemsDoesNotChangeTheLink();
    void digitsKeepEveryByte();
    void fragmentsWithoutAMapAreIgnored();
    void damagedLinksAreRejected();
    void linksOfNewerVersionsAreRejected();
    void longTracksFitInAQrCode_data();
    void longTracksFitInAQrCode();
    void hugeMapsHaveNoLink();
    void progressIsLeftOut();
    void dialogShowsAndCopiesTheLink();
};

void TestShare::linksKeepTheWholeMap()
{
    for (const TrackLayout& layout : {sampleLayout(), TrackLayout()}) {
        const ShareLink link = makeShareLink(kSite, layout);
        QVERIFY(link.url.startsWith(kSite + QLatin1Char('#')));
        const QString digits = QString::fromLatin1(link.qrPrefix + link.qrDigits);
        QVERIFY(digits.startsWith(kSite + QLatin1Char('#')));
        for (const QString& url : {link.url, digits, link.url + QStringLiteral(".")}) {
            QVERIFY(hasSharedLayout(fragmentOf(url)));
            TrackLayout opened;
            QString error;
            QVERIFY2(layoutFromFragment(fragmentOf(url), &opened, &error), qPrintable(error));
            QCOMPARE(fileText(opened), fileText(layout));
        }
    }
}

void TestShare::linksKeepExtremePositions()
{
    TrackLayout layout;
    layout.msPerTile = kMaxMsPerTile;
    layout.items = {Item{0, ItemKind::Rail, QPoint(kMinCoordinate, kMinCoordinate), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(kMaxCoordinate, kMaxCoordinate), 0, kMaxLayer}};
    layout.ownedItems = {{ItemKind::Rail, kMaxOwnedCount}};
    TrackLayout opened;
    QString error;
    QVERIFY2(unpackLayout(packLayout(layout), &opened, &error), qPrintable(error));
    QCOMPARE(fileText(opened), fileText(layout));
}

void TestShare::oldLinksKeepWorking()
{
    // Do not update this link: people have ones like it. A change of the format
    // needs a new version number, and the old one must still be read.
    TrackLayout opened;
    QString error;
    QVERIFY2(layoutFromFragment(QStringLiteral("#m=AeOtZRXk5ucI5OZiYGT8w3SfSUmH24uLK5KXiUuDdw0TAE3GBRY"), &opened, &error), qPrintable(error));
    QCOMPARE(fileText(opened), fileText(sampleLayout()));
}

void TestShare::theOrderOfTheItemsDoesNotChangeTheLink()
{
    const TrackLayout layout = sampleLayout();
    TrackLayout reversed = layout;
    std::reverse(reversed.items.begin(), reversed.items.end());
    QCOMPARE(packLayout(reversed), packLayout(layout));
}

void TestShare::digitsKeepEveryByte()
{
    for (int size = 0; size <= 21; ++size) {
        for (const char fill : {'\x00', '\x01', '\x7f', '\xff'}) {
            const QByteArray bytes(size, fill);
            QCOMPARE(digitsToBytes(bytesToDigits(bytes)), bytes);
        }
    }
    QVERIFY(digitsToBytes("1").isEmpty());   // no group has this length
    QVERIFY(digitsToBytes("256").isEmpty()); // more than a byte
    QVERIFY(digitsToBytes("99999999999999999").isEmpty());
}

void TestShare::fragmentsWithoutAMapAreIgnored()
{
    for (const char* fragment : {"", "#", "#top", "#m=", "#d=abc", "#x#m=AQ"}) {
        QVERIFY2(!hasSharedLayout(QLatin1String(fragment)), fragment);
    }
}

void TestShare::damagedLinksAreRejected()
{
    const QByteArray packed = packLayout(sampleLayout());
    TrackLayout untouched = sampleLayout();
    for (qsizetype size = 0; size < packed.size(); ++size) {
        QString error;
        QVERIFY(!unpackLayout(packed.left(size), &untouched, &error));
        QVERIFY(!error.isEmpty());
    }
    for (qsizetype at = 0; at < packed.size(); ++at) {
        QByteArray changed = packed;
        changed[at] = static_cast<char>(changed[at] ^ 0x10);
        QString error;
        QVERIFY2(!unpackLayout(changed, &untouched, &error), qPrintable(QString::number(at)));
    }
    QCOMPARE(fileText(untouched), fileText(sampleLayout()));

    // Well compressed, but not a layout: values out of range or missing.
    const auto pack = [](const QByteArray& data) { return '\x01' + qCompress(data, 9).mid(6); };
    const QByteArray valid = QByteArray::fromHex("01c801000001010100" "0a" "00");
    QString error;
    QVERIFY2(unpackLayout(pack(valid), &untouched, &error), qPrintable(error));
    for (const char* hex : {
             "01c801000001010100" "0a",           // ends early
             "01c801000001010100" "0a" "0000",    // goes on after the end
             "01c801000001010100" "0e" "00",      // unknown kind
             "01c80100000001" "0100" "0a" "00",   // no columns
             "01c801000001010180808080" "04" "0a" "00", // beyond the last layer
             "01c80100000101" "ffffffffffffffffff7f",    // absurd number of items
             "01c80100000101" "ffffff7f",                // more than allowed
             "01c801feff0302010100" "0a" "00",    // past the last column
         }) {
        QVERIFY2(!unpackLayout(pack(QByteArray::fromHex(hex)), &untouched, &error), hex);
    }
}

void TestShare::linksOfNewerVersionsAreRejected()
{
    QByteArray packed = packLayout(sampleLayout());
    packed[0] = 2;
    TrackLayout layout;
    QString error;
    QVERIFY(!unpackLayout(packed, &layout, &error));
    QVERIFY(error.contains(QLatin1String("newer version")));
}

void TestShare::longTracksFitInAQrCode_data()
{
    QTest::addColumn<TrackGeometry>("geometry");
    QTest::newRow("line") << TrackGeometry::Linear;
    QTest::newRow("loop") << TrackGeometry::Rectangular;
    QTest::newRow("zigzag") << TrackGeometry::Zigzag;
}

void TestShare::longTracksFitInAQrCode()
{
    QFETCH(TrackGeometry, geometry);
    const TrackLayout layout = longTrack(geometry);
    QVERIFY(layout.items.size() > 2000);

    const ShareLink link = makeShareLink(kSite, layout);
    qInfo("%d items: link of %d characters", int(layout.items.size()), int(link.url.size()));
    QVERIFY(link.url.size() < layout.items.size());
    const QImage code = makeQrCode(link);
    QVERIFY(!code.isNull());

    TrackLayout opened;
    QString error;
    QVERIFY2(layoutFromFragment(fragmentOf(link.url), &opened, &error), qPrintable(error));
    QCOMPARE(fileText(opened), fileText(layout));
    GridModel model;
    QVERIFY2(buildGridModelFromLayout(opened, &model, &error), qPrintable(error));
}

void TestShare::hugeMapsHaveNoLink()
{
    const ShareLink large = makeShareLink(kSite, noise(3000));
    QVERIFY(!large.url.isEmpty());
    QVERIFY(makeQrCode(large).isNull());
    QVERIFY(shareLinkNote(large).contains(QString::number(large.url.size())));

    const ShareLink huge = makeShareLink(kSite, noise(60000));
    QVERIFY(huge.url.isEmpty());
    QVERIFY(makeQrCode(huge).isNull());
    QVERIFY(!shareLinkNote(huge).isEmpty());
}

void TestShare::progressIsLeftOut()
{
    const TrackLayout layout = sampleLayout();
    QVERIFY(hasBuildProgress(layout));
    const TrackLayout clean = withoutBuildProgress(layout);
    QVERIFY(!hasBuildProgress(clean));
    QCOMPARE(clean.items.size(), layout.items.size());
}

void TestShare::dialogShowsAndCopiesTheLink()
{
    QWidget parent;
    parent.show();
    const auto open = [&](const TrackLayout& layout) {
        showShareDialog(&parent, kSite, layout);
        return parent.findChild<QDialog*>(QStringLiteral("shareDialog"));
    };

    const TrackLayout layout = sampleLayout();
    QDialog* dialog = open(layout);
    QVERIFY(dialog);
    auto* link = dialog->findChild<QLineEdit*>();
    auto* progress = dialog->findChild<QCheckBox*>();
    auto* copy = dialog->findChild<QPushButton*>(QStringLiteral("copyLinkButton"));
    auto* code = dialog->findChild<QWidget*>(QStringLiteral("qrCode"));
    QVERIFY(link && progress && copy && code);
    QCOMPARE(link->text(), makeShareLink(kSite, withoutBuildProgress(layout)).url);
    QVERIFY(code->isVisible());
    QVERIFY(progress->isVisible());
    progress->click();
    QCOMPARE(link->text(), makeShareLink(kSite, layout).url);
    copy->click();
    QCOMPARE(QGuiApplication::clipboard()->text(), link->text());
    delete dialog;

    dialog = open(withoutBuildProgress(layout));
    QVERIFY(!dialog->findChild<QCheckBox*>()->isVisible());
    delete dialog;

    // A large code does not run into the text around it.
    dialog = open(noise(700));
    code = dialog->findChild<QWidget*>(QStringLiteral("qrCode"));
    const auto* above = dialog->findChild<QLabel*>(QStringLiteral("linkNote"));
    const auto* below = dialog->findChild<QLabel*>(QStringLiteral("codeNote"));
    QVERIFY(code->isVisible() && above->isVisible());
    for (const QLabel* label : {above, below}) {
        QVERIFY(!label->geometry().intersects(code->geometry()));
        QVERIFY(label->height() >= label->heightForWidth(label->width()));
    }
}

QTEST_MAIN(TestShare)
#include "tst_share.moc"
