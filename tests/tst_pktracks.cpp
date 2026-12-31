// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutInfo.h"
#include "BuildProgress.h"
#include "GridModel.h"
#include "LayoutSerializer.h"
#include "LaserUtils.h"
#include "LayoutSimulator.h"
#include "MapRenderer.h"
#include "Materials.h"
#include "generator/NoteMapping.h"
#include "generator/TrackGenerator.h"
#include "midi/MidiSong.h"

#include <MidiFile.h>

#include <QtCore/QElapsedTimer>
#include <QtCore/QHash>
#include <QtCore/QSet>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtTest/QtTest>

#include <algorithm>

namespace {

StepNote melodicNote(int midi, int priority = 0)
{
    const auto mat = matForMidi(midi);
    StepNote note;
    note.midi = midi;
    note.kind = mat->first;
    note.rotationQuarters = mat->second;
    note.priority = priority;
    return note;
}

QuantizedSong songFromSteps(const QMap<int, QVector<int>>& midisByStep)
{
    QuantizedSong song;
    for (auto it = midisByStep.constBegin(); it != midisByStep.constEnd(); ++it) {
        QVector<StepNote> notes;
        for (int i = 0; i < it.value().size(); ++i) {
            notes.push_back(melodicNote(it.value()[i], i));
        }
        song.steps.insert(it.key(), notes);
        song.lastStep = std::max(song.lastStep, it.key());
        song.totalNotes += notes.size();
    }
    return song;
}

int countKind(const TrackLayout& layout, ItemKind kind)
{
    int count = 0;
    for (const Item& item : layout.items) {
        if (item.kind == kind) {
            ++count;
        }
    }
    return count;
}

} // namespace

class TestPktracks : public QObject {
    Q_OBJECT

private slots:
    void aboutInfoHasEveryLicenseText();
    void licenseParagraphsJoinWrappedLines();
    void laserCountMatchesTheLaserTargets();
    void triggerCountsDrawTheSameWhenClipped();
    void handcarArrowShowsTheDirection();
    void triggerCountsStayFastOnLargeMaps();
    void midiMapCoversPlayableRange();
    void foldKeepsRange();
    void foldPreservesPhraseContour();
    void foldResetsRegisterAfterRest();
    void foldSplitsLongPhraseIntoWindows();
    void foldMapsChordAsBlock();
    void assignSuggestedRolesPrefersHighTessitura();
    void serializerRoundTrip();
    void serializerRejectsOutOfRangeValues();
    void serializerKeepsWhatIsBuilt();
    void editsTakeTheBuiltMarkAway();
    void buildProgressCountsLayersRowsAndColumns();
    void materialsCoverWhatIsMissing();
    void everyItemHasAWayToGetIt();
    void ownedItemsAreKeptInTheFile();
    void nextMissingItemGoesOnFromTheLastArea();
    void buildProgressStaysFastOnLargeMaps();
    void quantizeMergesAndDedupes();
    void quantizePreservesMelodyContour();
    void quantizeUsesGlobalTranspose();
    void quantizeRangesConcatenate();
    void quantizeMsPerTileDoesNotChangeSteps();
    void quantizationPreviewStats();
    void suggestGridDivisorPrefersCoarseWhenAligned();
    void suggestGridDivisorDetectsSixteenths();
    void suggestGridDivisorDetectsTriplets();
    void suggestTransposeWeightsMelody();
    void suggestTransposePrefersMelodyNearC5();
    void suggestGridBpmUsesCodaFinalTempo();
    void msPerTileFollowsBpmAndDivisor();
    void quantizeOuterVoicesOnlyKeepsExtremes();
    void quantizeOuterVoicesKeepsOctaveDoubling();
    void quantizeDoesNotFoldBassAboveMelody();
    void suggestUniqueBarRangesSkipsRepeats();
    void suggestUniqueBarRangesKeepsShortEchoes();
    void suggestUniqueBarRangesKeepsBridgeAfterReprise();
    void suggestUniqueBarsDropsTicoRepriseTails();
    void barTicksUsesTimeSignature();
    void suggestUniqueBarsToleratesSmallVariation();
    void uniqueBarRangesFollowTempoMap();
    void quantizeDropsOrnaments();
    void quantizeSkylinePrefersLouderTop();
    void quantizeMergesPedalRepeats();
    void suggestBarGridOffsetAlignsHumanized();
    void quantizeCollapsesOctaveDoubles();
    void quantizeOuterVoicesPrefersMelodyAndBassRoles();
    void songLooksHomophonicDenseDetectsChords();
    void linearGenerationMatchesSimulation();
    void linearPolyphonyUsesPinwheelChain();
    void pinwheelDepthZeroDropsInsteadOfChaining();
    void pinwheelsWaitForFreeCells_data();
    void pinwheelsWaitForFreeCells();
    void percussionSpreadsBeforeUsingPinwheels();
    void rectangularGenerationLoops();
    void rectangularSquarenessChangesShape();
    void zigzagGenerationMatchesSimulation();
    void zigzagPlacesAsManyNotesAsLinear_data();
    void zigzagPlacesAsManyNotesAsLinear();
    void zigzagPinwheelsOnlyFireTheirOwnStep();
    void percussionGeneration();
    void midiFileEndToEnd();
    void midiFormat0SeparatesPercussion();
    void ticoTicoImportMatchesSimplified();
    void regressionExistingLayouts();
    void gridModelIndexesMatchBruteForce();
    void gridModelIndexesSurviveMutations();
    void gridModelRemovesLargeSelectionAtOnce();
    void playbackHotPathKeepsPace();
};

void TestPktracks::midiMapCoversPlayableRange()
{
    for (int midi = 48; midi <= 73; ++midi) {
        const auto mat = matForMidi(midi);
        QVERIFY2(mat.has_value(), qPrintable(QString("no mat for %1").arg(midi)));
        // The mat with this rotation must play exactly this note.
        QCOMPARE(playedMidiForItem(mat->first, mat->second, Direction::North), midi);
    }
    QVERIFY(!matForMidi(47).has_value());
    QVERIFY(!matForMidi(74).has_value());
}

void TestPktracks::foldKeepsRange()
{
    QCOMPARE(foldMidiToPlayableRange(47), 59);
    QCOMPARE(foldMidiToPlayableRange(74), 62);
    QCOMPARE(foldMidiToPlayableRange(24), 48);
    QCOMPARE(foldMidiToPlayableRange(60), 60);
}

void TestPktracks::foldPreservesPhraseContour()
{
    // Peak above C#5: the whole phrase moves down an octave instead of just the peak.
    const QVector<int> pitches = {65, 68, 72, 76, 72, 68};
    const QVector<double> starts = {0, 120, 240, 360, 480, 600};
    const QVector<double> durs = {100, 100, 100, 100, 100, 100};
    QCOMPARE(mapPitchesToPlayableRange(pitches, starts, durs, 1000.0),
             QVector<int>({53, 56, 60, 64, 60, 56}));

    // Phrase too wide for a single shift: past the cap, it stays on the folded
    // octave instead of jumping back.
    const QVector<int> wide = {48, 60, 72, 76, 72};
    const QVector<double> wideStarts = {0, 120, 240, 360, 480};
    const QVector<double> wideDurs = {100, 100, 100, 100, 100};
    QCOMPARE(mapPitchesToPlayableRange(wide, wideStarts, wideDurs, 1000.0),
             QVector<int>({48, 60, 72, 64, 60}));

    // An isolated out-of-range note still gets the naive fold.
    QCOMPARE(mapPitchesToPlayableRange({84}, {0.0}, {100.0}, 1000.0), QVector<int>({72}));
    QCOMPARE(mapPitchesToPlayableRange({30}, {0.0}, {100.0}, 1000.0), QVector<int>({54}));
}

void TestPktracks::foldResetsRegisterAfterRest()
{
    // Folded climax, then a phrase rest: the register returns to natural.
    const QVector<int> pitches = {72, 76, 60};
    const QVector<double> starts = {0.0, 120.0, 3000.0};
    const QVector<double> durs = {100.0, 100.0, 100.0};
    QCOMPARE(mapPitchesToPlayableRange(pitches, starts, durs, 1000.0),
             QVector<int>({60, 64, 60}));
}

void TestPktracks::foldSplitsLongPhraseIntoWindows()
{
    // Continuous phrase that doesn't fit a single offset: gap=500ms → window=1000ms.
    // Window 1 (high) goes down −24; window 2 restarts in the natural register.
    const QVector<int> pitches = {72, 84, 96, 55, 57};
    const QVector<double> starts = {0.0, 250.0, 500.0, 1100.0, 1300.0};
    const QVector<double> durs = {100.0, 100.0, 100.0, 100.0, 100.0};
    const QVector<int> mapped = mapPitchesToPlayableRange(pitches, starts, durs, 500.0);
    QCOMPARE(mapped, QVector<int>({48, 60, 72, 55, 57}));
}

void TestPktracks::foldMapsChordAsBlock()
{
    // Two notes on the same onset (±15 ms): they share the top note's delta.
    const QVector<int> pitches = {36, 48, 60};
    const QVector<double> starts = {0.0, 8.0, 300.0};
    const QVector<double> durs = {100.0, 100.0, 100.0};
    const QVector<int> mapped = mapPitchesToPlayableRange(pitches, starts, durs, 1000.0);
    QCOMPARE(mapped.size(), 3);
    // Chord 36+48 moves up +12 as a block → 48+60 (interval of 12 preserved).
    QCOMPARE(mapped[0], 48);
    QCOMPARE(mapped[1], 60);
    QCOMPARE(mapped[1] - mapped[0], 12);
    QVERIFY(midiInPlayableRange(mapped[2]));
}

void TestPktracks::assignSuggestedRolesPrefersHighTessitura()
{
    QVector<MidiTrackInfo> tracks(3);
    tracks[0].index = 0;
    tracks[0].name = "Pad";
    tracks[0].noteCount = 200;
    tracks[0].avgMidi = 52.0;
    tracks[0].maxChordSize = 1;

    tracks[1].index = 1;
    tracks[1].name = "Lead";
    tracks[1].noteCount = 40;
    tracks[1].avgMidi = 72.0;
    tracks[1].maxChordSize = 1;

    tracks[2].index = 2;
    tracks[2].name = "Drums";
    tracks[2].noteCount = 100;
    tracks[2].avgMidi = 40.0;
    tracks[2].isPercussion = true;
    tracks[2].maxChordSize = 1;

    assignSuggestedRoles(tracks);
    QCOMPARE(tracks[0].suggestedRole, TrackRole::Accompaniment);
    QCOMPARE(tracks[1].suggestedRole, TrackRole::Melody);
    QCOMPARE(tracks[2].suggestedRole, TrackRole::Percussion);

    // avgMidi tie: the Piano name beats the track without a melodic name.
    QVector<MidiTrackInfo> tied(2);
    tied[0].index = 0;
    tied[0].name = "Strings";
    tied[0].noteCount = 80;
    tied[0].avgMidi = 65.0;
    tied[0].maxChordSize = 1;
    tied[1].index = 1;
    tied[1].name = "Piano";
    tied[1].noteCount = 50;
    tied[1].avgMidi = 65.0;
    tied[1].maxChordSize = 1;
    assignSuggestedRoles(tied);
    QCOMPARE(tied[0].suggestedRole, TrackRole::Accompaniment);
    QCOMPARE(tied[1].suggestedRole, TrackRole::Melody);
}

void TestPktracks::serializerRoundTrip()
{
    TrackLayout layout;
    layout.msPerTile = 107;
    layout.initialDirection = Direction::East;
    layout.mapNorth = Direction::West;
    layout.items = {
        Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
        Item{0, ItemKind::Rail, QPoint(1, 0), 0, 0},
        Item{0, ItemKind::Laser, QPoint(1, -1), 2, 0},
        Item{0, ItemKind::MusicSol, QPoint(1, -2), 1, 1},
        Item{0, ItemKind::Handcar, QPoint(0, 0), 0, 0},
    };

    TrackLayout parsed;
    QString error;
    QVERIFY2(layoutFromJson(layoutToJson(layout), &parsed, &error), qPrintable(error));
    QCOMPARE(parsed.msPerTile, layout.msPerTile);
    QCOMPARE(parsed.initialDirection, layout.initialDirection);
    QCOMPARE(parsed.mapNorth, layout.mapNorth);
    QCOMPARE(parsed.items.size(), layout.items.size());
    for (int i = 0; i < parsed.items.size(); ++i) {
        QCOMPARE(parsed.items[i].kind, layout.items[i].kind);
        QCOMPARE(parsed.items[i].anchor, layout.items[i].anchor);
        QCOMPARE(parsed.items[i].rotationQuarters, layout.items[i].rotationQuarters);
        QCOMPARE(parsed.items[i].layer, layout.items[i].layer);
    }

    GridModel model;
    QVERIFY2(buildGridModelFromLayout(parsed, &model, &error), qPrintable(error));
    QCOMPARE(model.items().size(), layout.items.size());
}

void TestPktracks::serializerRejectsOutOfRangeValues()
{
    auto parse = [](const QByteArray& item, int msPerTile, TrackLayout* layout) {
        const QByteArray json = "{\"format\":\"pktracks-layout\",\"formatVersion\":1,\"msPerTile\":"
            + QByteArray::number(msPerTile) + ",\"items\":[{\"kind\":\"railway_track\"" + item + "}]}";
        QString error;
        return layoutFromJson(QJsonDocument::fromJson(json).object(), layout, &error);
    };

    TrackLayout layout;
    const QByteArray origin = ",\"anchor\":{\"col\":0,\"row\":0}";
    QVERIFY(parse(origin, -5, &layout));
    QCOMPARE(layout.msPerTile, 1);
    QVERIFY(parse(origin, 900000, &layout));
    QCOMPARE(layout.msPerTile, 5000);
    QVERIFY(parse(",\"anchor\":{\"col\":-32768,\"row\":32767},\"layer\":256", 100, &layout));
    QCOMPARE(layout.items.first().layer, 256);

    QVERIFY(!parse("", 100, &layout));
    QVERIFY(!parse(",\"anchor\":{\"col\":0}", 100, &layout));
    QVERIFY(!parse(",\"anchor\":{\"col\":2000000,\"row\":0}", 100, &layout));
    QVERIFY(!parse(",\"anchor\":{\"col\":0,\"row\":1e12}", 100, &layout));
    QVERIFY(!parse(",\"anchor\":{\"col\":0.5,\"row\":0}", 100, &layout));
    QVERIFY(!parse(origin + ",\"layer\":-1", 100, &layout));
    QVERIFY(!parse(origin + ",\"layer\":1e12", 100, &layout));
}

void TestPktracks::serializerKeepsWhatIsBuilt()
{
    TrackLayout layout;
    layout.items = {
        Item{0, ItemKind::Handcar, QPoint(0, 0), 0, 0, true}, // added after the rails
        Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0, true},
        Item{0, ItemKind::Rail, QPoint(1, 0), 0, 0},
    };
    const QJsonObject json = layoutToJson(layout);
    const QJsonArray items = json.value("items").toArray();
    QCOMPARE(items.at(0).toObject().value("built").toBool(), true);
    // Files without marks stay as they were before build mode.
    QVERIFY(!items.at(2).toObject().contains("built"));

    TrackLayout parsed;
    GridModel model;
    QString error;
    QVERIFY2(layoutFromJson(json, &parsed, &error), qPrintable(error));
    QVERIFY2(buildGridModelFromLayout(parsed, &model, &error), qPrintable(error));
    QVERIFY(!model.isDirty());
    QCOMPARE(model.items().size(), 3);
    for (const Item& item : model.items()) {
        QCOMPARE(item.built, item.anchor == QPoint(0, 0));
    }
}

void TestPktracks::editsTakeTheBuiltMarkAway()
{
    GridModel model;
    int mat = 0;
    int laser = 0;
    int drum = 0;
    QVERIFY(model.addItem(ItemKind::MusicSol, QPoint(0, 0), 0, 0, &mat));
    QVERIFY(model.addItem(ItemKind::Laser, QPoint(2, 0), 0, 0, &laser));
    QVERIFY(model.addItem(ItemKind::BigDrum, QPoint(4, 0), 0, 0, &drum));
    const GridModel before = model;
    model.setDirty(false);
    const QVector<int> all{mat, laser, drum};
    QCOMPARE(model.setBuilt(all, false), 0);
    QVERIFY(!model.isDirty());
    QCOMPARE(model.setBuilt(all, true), 3);
    QVERIFY(model.isDirty());
    QCOMPARE(model.setBuilt(all, true), 0);
    QVERIFY(!before.findItem(mat)->built); // copies are kept for undo

    QVERIFY(model.rotateItem(mat));
    QVERIFY(!model.findItem(mat)->built);
    QVERIFY(model.moveItem(laser, QPoint(2, 3)));
    QVERIFY(!model.findItem(laser)->built);
    QVERIFY(model.moveItems({laser}, QPoint(1, 0)));
    QVERIFY(model.findItem(drum)->built);
    // Neither changes where the items go in relation to each other.
    model.shiftLayersUp(0);
    model.setBuilt({mat}, true);
    model.remapMusicMatRotationsForMapNorth(Direction::North, Direction::East);
    QVERIFY(model.findItem(mat)->built);
    QVERIFY(model.findItem(drum)->built);
}

void TestPktracks::materialsCoverWhatIsMissing()
{
    GridModel model;
    QVector<int> rails;
    for (int x = 0; x < 25; ++x) {
        int id = 0;
        QVERIFY(model.addItem(ItemKind::Rail, QPoint(x, 0), 0, 0, &id));
        rails.push_back(id);
    }
    for (int x = 0; x < 3; ++x) {
        QVERIFY(model.addItem(ItemKind::Laser, QPoint(x, 3), 0, 0));
        QVERIFY(model.addItem(ItemKind::MusicMi, QPoint(x, 6), 1, 0)); // every layer counts
    }
    QVERIFY(model.addItem(ItemKind::BooBox, QPoint(0, 10), 0, 0));

    const auto need = [&](const ItemCounts& owned, ItemKind kind) {
        for (const ItemNeed& entry : itemNeeds(model, owned)) {
            if (entry.kind == kind) {
                return entry;
            }
        }
        return ItemNeed{kind, -1, -1};
    };
    const auto text = [](const QVector<MaterialAmount>& amounts) {
        QStringList parts;
        for (const MaterialAmount& amount : amounts) {
            parts.push_back(QStringLiteral("%1 %2").arg(amount.quantity).arg(materialDisplayName(amount.material)));
        }
        return parts.join(QStringLiteral(", "));
    };

    // 25 rails take three craftings; the Boo-in-the-box has no recipe.
    QCOMPARE(text(craftingMaterials(itemNeeds(model, {}))),
             QStringLiteral("6 Iron ingot, 3 Stone, 6 Pokémetal, 3 Glowing stone"));
    QCOMPARE(text(printingMaterials(itemNeeds(model, {}))),
             QStringLiteral("55 Pokémetal, 11 Rare Pokémetal"));

    const ItemCounts owned{{ItemKind::Rail, 15}, {ItemKind::Laser, 9}, {ItemKind::Pinwheel, 4}};
    QCOMPARE(need(owned, ItemKind::Rail).missing(), 10);
    QCOMPARE(need(owned, ItemKind::Laser).missing(), 0);
    QCOMPARE(need(owned, ItemKind::Pinwheel).toPlace, -1); // not on the map
    QCOMPARE(text(craftingMaterials(itemNeeds(model, owned))),
             QStringLiteral("1 Iron ingot, 1 Stone, 3 Pokémetal, 3 Glowing stone"));

    // Placing items uses up the inventory and never changes what is missing...
    model.setBuilt(rails.first(12), true);
    QCOMPARE(need(owned, ItemKind::Rail).toPlace, 13);
    QCOMPARE(need(owned, ItemKind::Rail).inInventory, 3);
    QCOMPARE(need(owned, ItemKind::Rail).missing(), 10);
    // ... until there is nothing left in it.
    model.setBuilt(rails.first(20), true);
    QCOMPARE(need(owned, ItemKind::Rail).inInventory, 0);
    QCOMPARE(need(owned, ItemKind::Rail).missing(), 5);
    model.setBuilt(rails, true);
    QCOMPARE(need(owned, ItemKind::Rail).toPlace, 0); // complete, still listed
}

void TestPktracks::everyItemHasAWayToGetIt()
{
    for (int kind = 0; kind <= static_cast<int>(ItemKind::Pinwheel); ++kind) {
        const auto itemKind = static_cast<ItemKind>(kind);
        QVERIFY(printingCost(itemKind).quantity > 0);
        const auto recipe = craftingRecipe(itemKind);
        QCOMPARE(recipe.has_value(), itemKind != ItemKind::BooBox);
        if (recipe.has_value()) {
            QVERIFY(recipe->makes > 0 && !recipe->materials.isEmpty());
        }
    }
}

void TestPktracks::ownedItemsAreKeptInTheFile()
{
    TrackLayout layout;
    // Files without an inventory stay as they were.
    QVERIFY(!layoutToJson(layout).contains("ownedItems"));
    layout.ownedItems = {{ItemKind::Rail, 40}, {ItemKind::Laser, 0}};
    QJsonObject json = layoutToJson(layout);
    QCOMPARE(json.value("ownedItems").toObject(), (QJsonObject{{"railway_track", 40}}));

    TrackLayout parsed;
    QString error;
    QVERIFY2(layoutFromJson(json, &parsed, &error), qPrintable(error));
    QCOMPARE(parsed.ownedItems, (ItemCounts{{ItemKind::Rail, 40}}));

    for (const QJsonObject& invalid : {QJsonObject{{"railway_track", -1}}, QJsonObject{{"railway_track", 1.5}},
                                       QJsonObject{{"railway_track", "4"}}, QJsonObject{{"rope", 1}}}) {
        json["ownedItems"] = invalid;
        QVERIFY(!layoutFromJson(json, &parsed, &error));
        QVERIFY(!error.isEmpty());
    }
}

void TestPktracks::buildProgressCountsLayersRowsAndColumns()
{
    QCOMPARE(buildProgress(GridModel(), 0).map.total, 0);
    QVERIFY(!buildProgress(GridModel(), 0).map.isComplete());

    GridModel model;
    int rail = 0;
    int drum = 0;
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(-2, 5), 0, 0, &rail));
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(-1, 5), 0, 0));
    QVERIFY(model.addItem(ItemKind::BigDrum, QPoint(-2, 6), 0, 0, &drum)); // down to row 7
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(1, 3), 2, 0));
    model.setBuilt({rail, drum}, true);

    const BuildProgress ground = buildProgress(model, 0);
    // The rulers count from the same cell on every layer.
    QCOMPARE(ground.bounds, QRect(QPoint(-2, 3), QPoint(1, 7)));
    QCOMPARE(buildProgress(model, 2).bounds, ground.bounds);
    QCOMPARE(ground.map.built, 2);
    QCOMPARE(ground.map.total, 4);
    QCOMPARE(ground.layer.built, 2);
    QCOMPARE(ground.layer.total, 3);
    QVERIFY(ground.columns.at(0).isComplete());
    QCOMPARE(ground.columns.at(0).total, 2);
    QCOMPARE(ground.columns.at(1).built, 0);
    QCOMPARE(ground.columns.at(1).total, 1);
    QCOMPARE(ground.columns.at(3).total, 0); // only on the other layer
    QCOMPARE(ground.rows.at(2).built, 1);
    QCOMPARE(ground.rows.at(2).total, 2);
    QVERIFY(ground.rows.at(3).isComplete());
    QVERIFY(ground.rows.at(4).isComplete());
}

void TestPktracks::nextMissingItemGoesOnFromTheLastArea()
{
    GridModel model;
    for (int x = 0; x < 10; ++x) {
        QVERIFY(model.addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    QVERIFY(model.addItem(ItemKind::Handcar, QPoint(0, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(0, 9), 1, 0));
    const auto next = [&](int layer, const QRect& from = {}) {
        const Item* item = nextMissingItem(model, layer, from);
        return item ? LayerCell{item->anchor, item->layer} : LayerCell{QPoint(-99, -99), -1};
    };
    const auto mark = [&](const QRect& cells, int layer) {
        model.setBuilt(model.itemIdsInRect(cells, layer), true);
    };

    QCOMPARE(nextMissingItem(model, 0)->kind, ItemKind::Rail); // the handcar needs it
    QCOMPARE(next(0).cell, QPoint(0, 0));
    QCOMPARE(next(1).layer, 1);

    // After reopening the file: beside what is built, not at the start of the map.
    mark(QRect(4, 0, 2, 1), 0);
    QCOMPARE(next(0).cell, QPoint(3, 0));
    // After marking an area: the closest to it.
    mark(QRect(6, 0, 2, 1), 0);
    QCOMPARE(next(0, QRect(6, 0, 2, 1)).cell, QPoint(8, 0));

    mark(QRect(0, 0, 10, 1), 0);
    QCOMPARE(next(0).layer, 1);
    mark(QRect(0, 9, 1, 1), 1);
    QVERIFY(!nextMissingItem(model, 0));
}

void TestPktracks::buildProgressStaysFastOnLargeMaps()
{
    TrackLayout layout;
    for (int i = 0; i < 20000; ++i) {
        layout.items.push_back(Item{0, ItemKind::Rail, QPoint(i % 200, i / 200), 0, 0, i % 2 == 0});
    }
    GridModel model;
    QString error;
    QVERIFY2(buildGridModelFromLayout(layout, &model, &error), qPrintable(error));
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < 10; ++i) {
        QCOMPARE(buildProgress(model, 0).map.built, 10000);
        QVERIFY(nextMissingItem(model, 0));
    }
    // One mark on this map must not be felt. Generous, for slow CI machines.
    QVERIFY2(timer.elapsed() < 2000, qPrintable(QString::number(timer.elapsed())));
}

void TestPktracks::suggestGridDivisorPrefersCoarseWhenAligned()
{
    MidiSong song;
    song.ppq = 480;
    // Onsets only on eighth notes (ppq/2): a 1/8 grid is enough.
    for (int i = 0; i < 16; ++i) {
        song.notes.push_back(MidiNote{0, 0, 60, 100, i * 240L, 100, 0.0, 100.0});
    }
    QCOMPARE(suggestGridDivisor(song, {0}), 2);
}

void TestPktracks::suggestGridDivisorDetectsSixteenths()
{
    MidiSong song;
    song.ppq = 480;
    // Onsets on sixteenth notes (ppq/4): needs 1/16.
    for (int i = 0; i < 32; ++i) {
        song.notes.push_back(MidiNote{0, 0, 60, 100, i * 120L, 50, 0.0, 50.0});
    }
    QCOMPARE(suggestGridDivisor(song, {0}), 4);
}

void TestPktracks::suggestGridDivisorDetectsTriplets()
{
    MidiSong song;
    song.ppq = 480;
    // Onsets on eighth-note triplets (ppq/3).
    for (int i = 0; i < 24; ++i) {
        song.notes.push_back(MidiNote{0, 0, 60, 100, i * 160L, 50, 0.0, 50.0});
    }
    QCOMPARE(suggestGridDivisor(song, {0}), 3);
}

void TestPktracks::suggestTransposeWeightsMelody()
{
    // A raw count favors the low accompaniment (+12); with weights the high
    // melody wins (−12) because Melody=4 × notes > Accomp.=1 × notes.
    QVector<MidiNote> notes;
    for (int i = 0; i < 10; ++i) {
        notes.push_back(MidiNote{0, 0, 36, 100, i * 10L, 5, 0.0, 5.0}); // acc
    }
    for (int i = 0; i < 5; ++i) {
        // 85: only −12 (→73) fits; −11 (→74) is out — avoids a score tie.
        notes.push_back(MidiNote{1, 0, 85, 100, i * 10L, 5, 0.0, 5.0});
    }
    const int unweighted = suggestTranspose(notes, {0, 1});
    QHash<int, TrackRole> roles;
    roles.insert(0, TrackRole::Accompaniment);
    roles.insert(1, TrackRole::Melody);
    const int weighted = suggestTranspose(notes, {0, 1}, roles);
    QCOMPARE(unweighted, 12);
    // Peak 85: prefers landing on C5 (84→72) over squeezing in 73 unfolded.
    QVERIFY(weighted < 0);
    const int foldedPeak = [](int midi) {
        while (midi < 48) {
            midi += 12;
        }
        while (midi > 73) {
            midi -= 12;
        }
        return midi;
    }(85 + weighted);
    QCOMPARE(foldedPeak, 72);
}

void TestPktracks::suggestTransposePrefersMelodyNearC5()
{
    // 4 hands on the attack: 88/76/64/52. t=-4 → 84/72 (C5); t=-11 → 65 (F4).
    QVector<MidiNote> notes;
    for (int i = 0; i < 24; ++i) {
        notes.push_back(MidiNote{0, 0, 88, 100, i * 10L, 5, 0.0, 5.0});
        notes.push_back(MidiNote{0, 0, 76, 100, i * 10L, 5, 0.0, 5.0});
        notes.push_back(MidiNote{1, 0, 64, 100, i * 10L, 5, 0.0, 5.0});
        notes.push_back(MidiNote{2, 0, 52, 100, i * 10L, 5, 0.0, 5.0});
        notes.push_back(MidiNote{3, 0, 40, 100, i * 10L, 5, 0.0, 5.0});
    }
    QHash<int, TrackRole> roles;
    roles.insert(0, TrackRole::Melody);
    roles.insert(1, TrackRole::Accompaniment);
    roles.insert(2, TrackRole::Accompaniment);
    roles.insert(3, TrackRole::Bass);
    QCOMPARE(suggestTranspose(notes, {0, 1, 2, 3}, roles), -4);
}

void TestPktracks::suggestGridBpmUsesCodaFinalTempo()
{
    // Like Tico-Tico: ~104 bpm for almost the whole piece, 70 only in the coda.
    MidiSong song;
    song.initialBpm = 104.0;
    song.totalMs = 100000.0;
    song.tempoChanges = {
        MidiTempoChange{0, 0.0, 104.0},
        MidiTempoChange{1000, 95000.0, 70.0},
    };
    QCOMPARE(suggestGridBpm(song), 70.0);

    // Change in the middle → longest segment.
    song.tempoChanges = {
        MidiTempoChange{0, 0.0, 120.0},
        MidiTempoChange{1000, 20000.0, 90.0},
        MidiTempoChange{2000, 80000.0, 60.0},
    };
    QCOMPARE(suggestGridBpm(song), 90.0);
}

void TestPktracks::msPerTileFollowsBpmAndDivisor()
{
    QCOMPARE(msPerTileFromBpm(70.0, 4), 214);
    QCOMPARE(msPerTileFromBpm(120.0, 4), 125);
    QCOMPARE(msPerTileFromBpm(120.0, 2), 250);
}

void TestPktracks::quantizeOuterVoicesOnlyKeepsExtremes()
{
    MidiSong song;
    song.totalMs = 500.0;
    song.notes = {
        MidiNote{0, 0, 48, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 55, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 60, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 67, 100, 0, 100, 0.0, 100.0},
    };
    ImportProfile profile;
    profile.msPerTile = 125;
    profile.outerVoicesOnly = true;
    profile.maxNotesPerStep = 6;
    profile.tracks = {TrackImportSettings{0, true, 0, TrackRole::Melody}};

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.steps.value(0).size(), 2);
    QSet<int> midis;
    for (const StepNote& note : quantized.steps.value(0)) {
        midis.insert(note.midi);
    }
    QVERIFY(midis.contains(48));
    QVERIFY(midis.contains(67));
    QVERIFY(!midis.contains(55));
    QVERIFY(!midis.contains(60));
}

void TestPktracks::quantizeOuterVoicesKeepsOctaveDoubling()
{
    // Tico-Tico: 4 octaves on the attack + a bass that later goes down to 28.
    // Folding the whole low voice by phrase would go up +24 and become unison;
    // max+min + note-by-note folding on the low voice → 72 and 48.
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 70.0;
    song.totalMs = 4000.0;
    song.notes = {
        MidiNote{0, 0, 88, 100, 0, 100, 0.0, 100.0},
        MidiNote{1, 0, 76, 100, 0, 100, 0.0, 100.0},
        MidiNote{2, 0, 64, 100, 0, 100, 0.0, 100.0},
        MidiNote{3, 0, 52, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 86, 100, 120, 100, 214.0, 100.0},
        MidiNote{3, 0, 50, 100, 120, 100, 214.0, 100.0},
        MidiNote{0, 0, 76, 100, 2400, 100, 2000.0, 100.0},
        MidiNote{3, 0, 28, 100, 2400, 100, 2000.0, 100.0},
    };
    ImportProfile profile;
    profile.gridDivisor = 4;
    profile.msPerTile = 214;
    profile.transpose = -4;
    profile.foldToRange = true;
    profile.outerVoicesOnly = true;
    profile.maxNotesPerStep = 4;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 1, TrackRole::Accompaniment},
        TrackImportSettings{2, true, 2, TrackRole::Accompaniment},
        TrackImportSettings{3, true, 3, TrackRole::Bass},
    };

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.steps.value(0).size(), 2);
    QSet<int> midis;
    for (const StepNote& note : quantized.steps.value(0)) {
        midis.insert(note.midi);
    }
    QVERIFY(midis.contains(72));
    QVERIFY(midis.contains(48));
    QCOMPARE(quantized.steps.value(1).size(), 2);
}

void TestPktracks::quantizeDoesNotFoldBassAboveMelody()
{
    // Melody at the bottom of the range (50); bass 45 folds to 57 and would sit above.
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.totalMs = 1000.0;
    song.notes = {
        MidiNote{0, 0, 50, 100, 0, 100, 0.0, 100.0},
        MidiNote{1, 0, 45, 100, 0, 100, 0.0, 100.0},
    };
    ImportProfile profile;
    profile.foldToRange = true;
    profile.outerVoicesOnly = true;
    profile.transpose = 0;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 1, TrackRole::Bass},
    };

    const QuantizedSong quantized = quantizeSong(song, profile);
    QSet<int> midis;
    for (const StepNote& note : quantized.steps.value(0)) {
        midis.insert(note.midi);
    }
    QVERIFY(midis.contains(50));
    QVERIFY(!midis.contains(57));
}

void TestPktracks::suggestUniqueBarRangesSkipsRepeats()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    // 4 bars of theme + 4 of identical reprise + 2 new ones.
    const QVector<QVector<int>> theme = {
        {60, 61, 62, 63},
        {64, 65, 66, 67},
        {67, 66, 65, 64},
        {63, 62, 61, 60},
    };
    auto addBar = [&](int bar, const QVector<int>& pitches) {
        for (int i = 0; i < pitches.size(); ++i) {
            const long tick = bar * 480L * 4 + i * 480L;
            song.notes.push_back(MidiNote{0, 0, pitches[i], 100, tick, 100, 0.0, 100.0});
        }
    };
    for (int bar = 0; bar < 4; ++bar) {
        addBar(bar, theme[bar]);
    }
    for (int bar = 0; bar < 4; ++bar) {
        addBar(4 + bar, theme[bar]);
    }
    addBar(8, {72, 73, 74, 75});
    addBar(9, {76, 77, 79, 81});
    song.totalMs = 10 * 4 * (60000.0 / 120.0);

    const auto ranges = suggestUniqueBarRangesMs(song, {0}, 2);
    QVERIFY(ranges.size() >= 2);
    double kept = 0.0;
    for (const auto& r : ranges) {
        kept += r.second - r.first;
    }
    // Theme + new material (~60%); the 4-bar reprise goes away.
    QVERIFY(kept < song.totalMs * 0.75);
    QVERIFY(kept > song.totalMs * 0.45);
}

void TestPktracks::suggestUniqueBarRangesKeepsShortEchoes()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    const QVector<QVector<int>> bars = {
        {60, 62, 64, 65},
        {67, 69, 71, 72},
        {64, 62, 60, 59},
        {57, 55, 53, 52},
        {60, 64, 67, 72},
        {71, 69, 67, 65},
        {64, 62, 60, 59}, // 2-bar echo
        {57, 55, 53, 52}, // 3-bar echo
    };
    for (int bar = 0; bar < bars.size(); ++bar) {
        for (int i = 0; i < bars[bar].size(); ++i) {
            const long tick = bar * 480L * 4 + i * 480L;
            song.notes.push_back(MidiNote{0, 0, bars[bar][i], 100, tick, 100, 0.0, 100.0});
        }
    }
    song.totalMs = 8 * 4 * (60000.0 / 120.0);

    const auto ranges = suggestUniqueBarRangesMs(song, {0}, 2);
    double kept = 0.0;
    for (const auto& r : ranges) {
        kept += r.second - r.first;
    }
    // An internal 2-bar echo is not a reprise: the whole form stays.
    QVERIFY(kept > song.totalMs * 0.90);
}

void TestPktracks::suggestUniqueBarRangesKeepsBridgeAfterReprise()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    const QVector<QVector<int>> theme = {
        {60, 61, 62, 63},
        {64, 65, 66, 67},
        {67, 66, 65, 64},
        {63, 62, 61, 60},
    };
    auto addBar = [&](int bar, const QVector<int>& pitches) {
        for (int i = 0; i < pitches.size(); ++i) {
            const long tick = bar * 480L * 4 + i * 480L;
            song.notes.push_back(MidiNote{0, 0, pitches[i], 100, tick, 100, 0.0, 100.0});
        }
    };
    for (int bar = 0; bar < 4; ++bar) {
        addBar(bar, theme[bar]);
    }
    for (int bar = 0; bar < 4; ++bar) {
        addBar(4 + bar, theme[bar]);
    }
    addBar(8, theme[2]); // 2-bar bridge (like Tico 47–48)
    addBar(9, theme[3]);
    addBar(10, {72, 74, 76, 79});
    song.totalMs = 11 * 4 * (60000.0 / 120.0);

    const auto ranges = suggestUniqueBarRangesMs(song, {0}, 2);
    double kept = 0.0;
    for (const auto& r : ranges) {
        kept += r.second - r.first;
    }
    // Reprise 4–7 goes away; the bridge (9) and new material (10) stay, with the theme.
    QVERIFY(kept > song.totalMs * 0.45);
    QVERIFY(kept < song.totalMs * 0.75);
}

void TestPktracks::suggestUniqueBarsDropsTicoRepriseTails()
{
    const QString midiPath = QStringLiteral(
        "D:/Downloads/Telegram Desktop/Tico_Tico_no_fub_for__Hands__1781297373595.mid");
    if (!QFile::exists(midiPath)) {
        QSKIP("Tico-Tico MIDI file not found");
    }
    MidiSong song;
    QString error;
    QVERIFY2(song.load(midiPath, &error), qPrintable(error));
    QVector<int> enabled;
    for (const MidiTrackInfo& track : song.tracks) {
        if (track.noteCount > 0 && !track.isPercussion) {
            enabled.push_back(track.index);
        }
    }
    const QVector<int> bars = suggestUniqueBars(song, enabled, 4);
    // Form A+B+C+ending; without tails 16/49/56. The fuzzy fingerprint may
    // absorb bridge 48 when it is ~equal to earlier material.
    QVERIFY(!bars.contains(16));
    QVERIFY(!bars.contains(49));
    QVERIFY(!bars.contains(56));
    QVERIFY(bars.contains(0));
    QVERIFY(bars.contains(17));
    QVERIFY(bars.contains(33));
    QVERIFY(bars.contains(57));
    QVERIFY(bars.size() >= 27 && bars.size() <= 32);
}

void TestPktracks::barTicksUsesTimeSignature()
{
    MidiSong song;
    song.ppq = 480;
    song.timeSignatureNumerator = 4;
    song.timeSignatureDenominator = 4;
    QCOMPARE(barTicksForSong(song), 1920L);

    song.timeSignatureNumerator = 3;
    song.timeSignatureDenominator = 4;
    QCOMPARE(barTicksForSong(song), 1440L);

    song.timeSignatureNumerator = 6;
    song.timeSignatureDenominator = 8;
    QCOMPARE(barTicksForSong(song), 1440L);

    song.timeSignatureNumerator = 2;
    song.timeSignatureDenominator = 4;
    QCOMPARE(barTicksForSong(song), 960L);
    QCOMPARE(sectionBarTicksForSong(song), 1920L); // hypermeasure for reprises
}

void TestPktracks::uniqueBarRangesFollowTempoMap()
{
    // 16 distinct bars at 140 BPM, then the same 16 bars again at half speed.
    constexpr int ppq = 480;
    constexpr int bars = 16;
    const double fastBeatMs = 60000.0 / 140.0;

    MidiSong song;
    song.ppq = ppq;
    song.initialBpm = 140.0;
    song.tempoChanges = {{0, 0.0, 140.0}, {bars * 4 * ppq, bars * 4 * fastBeatMs, 70.0}};
    for (int i = 0; i < 2 * bars * 4; ++i) {
        const int beat = i % (bars * 4);
        MidiNote note;
        note.midi = 48 + ((beat / 4) * 5 + (beat % 4) * ((beat / 4) % 3 + 1)) % 24;
        note.tick = static_cast<long>(i) * ppq;
        note.durTicks = ppq;
        note.startMs = tickToMs(song, note.tick);
        note.durMs = tickToMs(song, note.tick + ppq) - note.startMs;
        song.totalMs = note.startMs + note.durMs;
        song.notes.push_back(note);
    }

    const auto ranges = suggestUniqueBarRangesMs(song, {0}, 4);
    QCOMPARE(ranges.size(), 1);
    QCOMPARE(ranges[0].first, 0.0);
    QCOMPARE(ranges[0].second, bars * 4 * fastBeatMs);

    // Only the first pass: the downbeat of the repeat is not included.
    ImportProfile profile;
    profile.tracks = {{0, true, 0, TrackRole::Melody}};
    profile.mergePedalRepeats = false;
    profile.ranges = {{ranges[0].first, ranges[0].second}};
    QCOMPARE(quantizeSong(song, profile).lastStep, (bars * 4 - 1) * 4);

    // A range starting on a bar line keeps its downbeat even after the wizard
    // rounds the boundary to whole milliseconds.
    const double barMs = 4 * fastBeatMs;
    profile.ranges = {{std::ceil(barMs), std::round(2 * barMs)}};
    const QuantizedSong oneBar = quantizeSong(song, profile);
    QCOMPARE(oneBar.steps.size(), 4);
    QCOMPARE(oneBar.lastStep, 12);
}

void TestPktracks::suggestUniqueBarsToleratesSmallVariation()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.timeSignatureNumerator = 4;
    song.timeSignatureDenominator = 4;
    auto addBarContent = [&](int bar, int contentId, int mutateAt) {
        for (int i = 0; i < 16; ++i) {
            const long tick = bar * 1920L + i * 120L;
            int midi = 48 + (contentId % 12) + (i % 5);
            if (i == mutateAt) {
                ++midi;
            }
            song.notes.push_back(MidiNote{0, 0, midi, 100, tick, 50, 0.0, 50.0});
        }
    };
    // Theme 0–3 and material 4–7 (distinct contents).
    for (int bar = 0; bar < 8; ++bar) {
        addBarContent(bar, bar, -1);
    }
    // Reprise 8–11 ≈ theme 0–3 (distance 8); bar 9 has 1 differing cell.
    for (int bar = 0; bar < 4; ++bar) {
        addBarContent(8 + bar, bar, bar == 1 ? 4 : -1);
    }
    song.totalMs = 12 * 4 * (60000.0 / 120.0);

    const QVector<int> bars = suggestUniqueBars(song, {0}, 4);
    QVERIFY(!bars.contains(8));
    QVERIFY(!bars.contains(9));
    QVERIFY(!bars.contains(10));
    QVERIFY(!bars.contains(11));
    QCOMPARE(bars, (QVector<int>{0, 1, 2, 3, 4, 5, 6, 7}));
}

void TestPktracks::quantizeDropsOrnaments()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.totalMs = 1000.0;
    // Regular on-grid note + off-grid grace note (tick 30, dur 20).
    song.notes = {
        MidiNote{0, 0, 72, 100, 0, 120, 0.0, 100.0},
        MidiNote{0, 0, 74, 40, 30, 20, 62.0, 10.0},
    };
    ImportProfile profile;
    profile.gridDivisor = 4;
    profile.msPerTile = 125;
    profile.dropOrnaments = true;
    profile.mergePedalRepeats = false;
    profile.tracks = {TrackImportSettings{0, true, 0, TrackRole::Melody}};

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.totalNotes, 1);
    QCOMPARE(quantized.steps.value(0).first().midi, 72);
    QVERIFY(quantized.dropped.size() >= 1);
}

void TestPktracks::quantizeSkylinePrefersLouderTop()
{
    // Weak accompaniment above a strong melody: skyline picks the melody.
    MidiSong song;
    song.ppq = 480;
    song.totalMs = 500.0;
    song.notes = {
        MidiNote{0, 0, 67, 110, 0, 200, 0.0, 200.0}, // melody
        MidiNote{1, 0, 72, 30, 0, 40, 0.0, 40.0},    // weak arpeggio above
        MidiNote{2, 0, 48, 90, 0, 200, 0.0, 200.0},  // bass
    };
    ImportProfile profile;
    profile.gridDivisor = 4;
    profile.outerVoicesOnly = true;
    profile.dropOrnaments = false; // the arpeggio's duration may be < half a step
    profile.mergePedalRepeats = false;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 1, TrackRole::Accompaniment},
        TrackImportSettings{2, true, 2, TrackRole::Bass},
    };

    const QuantizedSong quantized = quantizeSong(song, profile);
    QSet<int> midis;
    for (const StepNote& note : quantized.steps.value(0)) {
        midis.insert(note.midi);
    }
    QVERIFY(midis.contains(67));
    QVERIFY(midis.contains(48));
    QVERIFY(!midis.contains(72));
}

void TestPktracks::quantizeMergesPedalRepeats()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.totalMs = 2000.0;
    // Changing melody + pedal bass on the same pitch over 8 steps.
    for (int i = 0; i < 8; ++i) {
        song.notes.push_back(MidiNote{0, 0, 72 - (i % 3), 100, i * 120L, 100, i * 125.0, 100.0});
        song.notes.push_back(MidiNote{1, 0, 48, 100, i * 120L, 100, i * 125.0, 100.0});
    }
    ImportProfile profile;
    profile.gridDivisor = 4;
    profile.msPerTile = 125;
    profile.outerVoicesOnly = true;
    profile.mergePedalRepeats = true;
    profile.dropOrnaments = false;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 1, TrackRole::Bass},
    };

    const QuantizedSong quantized = quantizeSong(song, profile);
    int bassHits = 0;
    for (auto it = quantized.steps.constBegin(); it != quantized.steps.constEnd(); ++it) {
        for (const StepNote& note : it.value()) {
            if (note.midi == 48) {
                ++bassHits;
            }
        }
    }
    // Pedal 48 only once per beat (2 hits in 8 steps), melody intact.
    QCOMPARE(bassHits, 2);
    QVERIFY(quantized.steps.size() >= 6);
}

void TestPktracks::suggestBarGridOffsetAlignsHumanized()
{
    MidiSong song;
    song.ppq = 480;
    song.timeSignatureNumerator = 4;
    song.timeSignatureDenominator = 4;
    // Humanized attacks close to beat 1 (tick 480), not 0.
    for (int bar = 0; bar < 4; ++bar) {
        const long down = bar * 1920L + 480L;
        song.notes.push_back(MidiNote{0, 0, 60, 100, down - 12, 100, 0.0, 100.0});
        song.notes.push_back(MidiNote{0, 0, 64, 100, down + 8, 100, 0.0, 100.0});
        song.notes.push_back(MidiNote{0, 0, 48, 90, down - 5, 100, 0.0, 100.0});
    }
    const long offset = suggestBarGridOffsetTicks(song, {0});
    QCOMPARE(offset, 480L);
}

void TestPktracks::quantizeCollapsesOctaveDoubles()
{
    MidiSong song;
    song.ppq = 480;
    song.totalMs = 500.0;
    song.notes = {
        MidiNote{0, 0, 72, 110, 0, 200, 0.0, 200.0},
        MidiNote{0, 0, 60, 90, 0, 200, 0.0, 200.0},  // +12 below
        MidiNote{1, 0, 48, 100, 0, 200, 0.0, 200.0},
    };
    ImportProfile profile;
    profile.outerVoicesOnly = true;
    profile.collapseOctaveDoubles = true;
    profile.dropOrnaments = false;
    profile.mergePedalRepeats = false;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 1, TrackRole::Bass},
    };
    const QuantizedSong quantized = quantizeSong(song, profile);
    QSet<int> midis;
    for (const StepNote& note : quantized.steps.value(0)) {
        midis.insert(note.midi);
    }
    QVERIFY(midis.contains(72));
    QVERIFY(midis.contains(48));
    QVERIFY(!midis.contains(60));
    QVERIFY(quantized.dropped.size() >= 1);
}

void TestPktracks::quantizeOuterVoicesPrefersMelodyAndBassRoles()
{
    // Accompaniment above the melody: with roles, the top comes from the Melody.
    MidiSong song;
    song.ppq = 480;
    song.totalMs = 500.0;
    song.notes = {
        MidiNote{0, 0, 67, 100, 0, 200, 0.0, 200.0}, // melody
        MidiNote{1, 0, 79, 100, 0, 200, 0.0, 200.0}, // accomp. above
        MidiNote{2, 0, 48, 100, 0, 200, 0.0, 200.0}, // bass
    };
    ImportProfile profile;
    profile.outerVoicesOnly = true;
    profile.collapseOctaveDoubles = false;
    profile.dropOrnaments = false;
    profile.mergePedalRepeats = false;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 1, TrackRole::Accompaniment},
        TrackImportSettings{2, true, 2, TrackRole::Bass},
    };
    const QuantizedSong quantized = quantizeSong(song, profile);
    QSet<int> midis;
    for (const StepNote& note : quantized.steps.value(0)) {
        midis.insert(note.midi);
    }
    QVERIFY(midis.contains(67));
    QVERIFY(midis.contains(48));
    QVERIFY(!midis.contains(79));
}

void TestPktracks::songLooksHomophonicDenseDetectsChords()
{
    MidiSong sparse;
    sparse.ppq = 480;
    for (int i = 0; i < 40; ++i) {
        sparse.notes.push_back(MidiNote{0, 0, 60, 100, i * 120L, 50, 0.0, 50.0});
    }
    QVERIFY(!songLooksHomophonicDense(sparse, {0}, 4));

    MidiSong dense;
    dense.ppq = 480;
    for (int i = 0; i < 40; ++i) {
        for (int m = 0; m < 4; ++m) {
            dense.notes.push_back(MidiNote{0, 0, 48 + m * 4, 100, i * 120L, 50, 0.0, 50.0});
        }
    }
    QVERIFY(songLooksHomophonicDense(dense, {0}, 4));
}

void TestPktracks::quantizeMergesAndDedupes()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.totalMs = 5000.0;
    // Two tracks with the same note at the same instant + isolated out-of-range notes.
    // Grid: ticksPerStep = 480/4 = 120 → steps 0, 20, 32.
    song.notes = {
        MidiNote{0, 0, 60, 100, 0, 100, 0.0, 100.0},
        MidiNote{1, 1, 60, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 84, 100, 2400, 100, 2500.0, 100.0}, // 84 folds to 72
        MidiNote{1, 1, 30, 100, 3840, 100, 4000.0, 100.0}, // 30 folds to 54
    };

    ImportProfile profile;
    profile.msPerTile = 125;
    profile.gridDivisor = 4;
    profile.tracks = {
        TrackImportSettings{0, true, 0, TrackRole::Melody},
        TrackImportSettings{1, true, 2, TrackRole::Accompaniment},
    };

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.steps.value(0).size(), 1); // note 60 deduplicated
    QCOMPARE(quantized.steps.value(0).first().priority, 0);
    QCOMPARE(quantized.steps.value(20).first().midi, 72);
    QCOMPARE(quantized.steps.value(32).first().midi, 54);
    QCOMPARE(quantized.totalNotes, 3);
}

void TestPktracks::quantizePreservesMelodyContour()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.totalMs = 2000.0;
    // Sixteenth notes in ticks; msPerTile does not define the grid.
    song.notes = {
        MidiNote{0, 0, 65, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 68, 100, 120, 100, 125.0, 100.0},
        MidiNote{0, 0, 72, 100, 240, 100, 250.0, 100.0},
        MidiNote{0, 0, 76, 100, 360, 100, 375.0, 100.0},
        MidiNote{0, 0, 72, 100, 480, 100, 500.0, 100.0},
        MidiNote{0, 0, 68, 100, 600, 100, 625.0, 100.0},
    };
    ImportProfile profile;
    profile.msPerTile = 214; // slow playback must not merge steps
    profile.gridDivisor = 4;
    profile.tracks = {TrackImportSettings{0, true, 0, TrackRole::Melody}};

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.totalNotes, 6);
    const QVector<int> expected = {53, 56, 60, 64, 60, 56};
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(quantized.steps.value(i).first().midi, expected[i]);
    }
}

void TestPktracks::quantizeUsesGlobalTranspose()
{
    MidiSong song;
    song.totalMs = 500.0;
    song.notes = {
        MidiNote{0, 0, 72, 100, 0, 100, 0.0, 100.0}, // +12 → 84 → folds to 72
    };
    ImportProfile profile;
    profile.msPerTile = 125;
    profile.transpose = 12;
    profile.foldToRange = true;
    profile.tracks = {TrackImportSettings{0, true, 0, TrackRole::Melody}};

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.totalNotes, 1);
    QCOMPARE(quantized.steps.value(0).first().midi, 72);
}

void TestPktracks::quantizeRangesConcatenate()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 120.0;
    song.totalMs = 10000.0;
    // 120 bpm: 1 ms → 0.96 ticks; notes at 0 ms and 8000 ms.
    song.notes = {
        MidiNote{0, 0, 60, 100, 0, 100, 0.0, 100.0},
        MidiNote{0, 0, 62, 100, 4800, 100, 5000.0, 100.0}, // outside the ranges
        MidiNote{0, 0, 64, 100, 7680, 100, 8000.0, 100.0},
    };
    ImportProfile profile;
    profile.msPerTile = 100;
    profile.gridDivisor = 4;
    profile.tracks = {TrackImportSettings{0, true, 0, TrackRole::Melody}};
    profile.ranges = {{0.0, 1000.0}, {7900.0, 9000.0}};

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.totalNotes, 2);
    QVERIFY(quantized.steps.contains(0));
    // 1st range: 0..960 ticks → 8 steps; 2nd: tick 7680 with anchor 7584 → local step 1
    QVERIFY(quantized.steps.contains(8 + 1));
}

void TestPktracks::quantizeMsPerTileDoesNotChangeSteps()
{
    MidiSong song;
    song.ppq = 480;
    song.initialBpm = 104.0;
    song.totalMs = 2000.0;
    for (int i = 0; i < 8; ++i) {
        const long tick = i * 120L; // sixteenth notes
        song.notes.push_back(MidiNote{0, 0, 72 - i, 100, tick, 60, i * 144.0, 60.0});
    }
    ImportProfile a;
    a.gridDivisor = 4;
    a.msPerTile = 144;
    a.tracks = {TrackImportSettings{0, true, 0, TrackRole::Melody}};
    ImportProfile b = a;
    b.msPerTile = 214;

    const QuantizedSong qa = quantizeSong(song, a);
    const QuantizedSong qb = quantizeSong(song, b);
    QCOMPARE(qa.totalNotes, qb.totalNotes);
    QCOMPARE(qa.lastStep, qb.lastStep);
    for (auto it = qa.steps.constBegin(); it != qa.steps.constEnd(); ++it) {
        QCOMPARE(qb.steps.value(it.key()).size(), it.value().size());
        if (!it.value().isEmpty()) {
            QCOMPARE(qb.steps.value(it.key()).first().midi, it.value().first().midi);
        }
    }
}

void TestPktracks::quantizationPreviewStats()
{
    QuantizedSong song;
    song.lastStep = 4;
    song.steps.insert(0, {melodicNote(60), melodicNote(64), melodicNote(67)});
    song.steps.insert(2, {melodicNote(62)});
    song.steps.insert(4, {
        melodicNote(48), melodicNote(50), melodicNote(52),
        melodicNote(53), melodicNote(55), melodicNote(57), melodicNote(59),
    });
    song.totalNotes = 3 + 1 + 7;
    song.dropped = {
        DroppedNote{1, 72, DropReason::AboveNoteCap},
        DroppedNote{3, 74, DropReason::OutOfRange},
    };

    const QuantizationPreviewStats stats = buildQuantizationPreviewStats(song, 125, 6);
    QCOMPARE(stats.stepsWithNotes, 3);
    QCOMPARE(stats.tileCount, 5);
    QCOMPARE(stats.totalNotes, 11);
    QCOMPARE(stats.droppedNotes, 2);
    QCOMPARE(stats.maxPolyphony, 7);
    QCOMPARE(stats.stepsOverCap, 1);
    QCOMPARE(stats.durationSeconds, 0.625);
    QCOMPARE(stats.notesPerStep, (QVector<int>{3, 0, 1, 0, 7}));
    QCOMPARE(stats.dropsByReason.value(DropReason::AboveNoteCap), 1);
    QCOMPARE(stats.dropsByReason.value(DropReason::OutOfRange), 1);
    QVERIFY(stats.polyStepPercent > 50.0);
    QVERIFY(stats.avgTopMidi > 0.0);
}

void TestPktracks::linearGenerationMatchesSimulation()
{
    QMap<int, QVector<int>> steps;
    for (int s = 0; s <= 20; s += 2) {
        steps[s] = {48 + s};
    }
    const QuantizedSong song = songFromSteps(steps);

    ImportProfile profile;
    profile.geometry = TrackGeometry::Linear;
    profile.msPerTile = 120;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, song.totalNotes);
    QCOMPARE(result.dropped.size(), 0);
    QCOMPARE(result.stats.pinwheels, 0);
    QCOMPARE(countKind(result.layout, ItemKind::Handcar), 1);
}

void TestPktracks::linearPolyphonyUsesPinwheelChain()
{
    // One note more than the 7 free cells around each of the two lasers.
    QMap<int, QVector<int>> steps;
    for (int midi = 48; midi < 48 + 15; ++midi) {
        steps[0].push_back(midi);
    }
    const QuantizedSong song = songFromSteps(steps);

    ImportProfile profile;
    profile.geometry = TrackGeometry::Linear;
    profile.maxNotesPerStep = 15;
    profile.maxPinwheelDepth = 1;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, 15);
    QCOMPARE(result.stats.pinwheels, 1);
}

void TestPktracks::pinwheelDepthZeroDropsInsteadOfChaining()
{
    QMap<int, QVector<int>> steps;
    for (int midi = 48; midi < 48 + 16; ++midi) {
        steps[0].push_back(midi);
    }
    const QuantizedSong song = songFromSteps(steps);

    ImportProfile profile;
    profile.geometry = TrackGeometry::Linear;
    profile.maxNotesPerStep = 16;
    profile.maxPinwheelDepth = 0;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QCOMPARE(result.stats.pinwheels, 0);
    // Without a chain, each side holds 7 notes: two levels behind the laser and on
    // both sides of it, and one on top of it.
    QCOMPARE(result.stats.placedNotes, 14);
    QCOMPARE(result.dropped.size(), 2);
}

void TestPktracks::pinwheelsWaitForFreeCells_data()
{
    QTest::addColumn<int>("geometry");
    QTest::addColumn<QVector<int>>("notesPerStep"); // repeated along the song

    const int linear = static_cast<int>(TrackGeometry::Linear);
    const int rectangular = static_cast<int>(TrackGeometry::Rectangular);
    QTest::newRow("cells beside the laser") << linear << QVector<int>{10, 0, 0, 0};
    QTest::newRow("cell above the laser, notes across the track") << linear << QVector<int>{5, 1};
    QTest::newRow("neighbors moved to one side") << linear << QVector<int>{5, 2};
    QTest::newRow("inner side of the circuit") << rectangular << QVector<int>{4, 0};
    QTest::newRow("inner side of the circuit, notes on every step") << rectangular << QVector<int>{3, 1};
}

void TestPktracks::pinwheelsWaitForFreeCells()
{
    QFETCH(int, geometry);
    QFETCH(QVector<int>, notesPerStep);

    // Starts and ends with empty steps, for the corners of the rectangle.
    QMap<int, QVector<int>> steps;
    for (int s = 2; s < 22; ++s) {
        for (int i = 0; i < notesPerStep[s % notesPerStep.size()]; ++i) {
            steps[s].push_back(48 + (s + 2 * i) % 26);
        }
    }
    QuantizedSong song = songFromSteps(steps);
    song.lastStep = 59;

    ImportProfile profile;
    profile.geometry = static_cast<TrackGeometry>(geometry);
    profile.rectSquareness = 0.0;
    profile.maxNotesPerStep = 12;
    profile.maxPinwheelDepth = 2;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, song.totalNotes);
    QCOMPARE(result.stats.pinwheels, 0);
}

// Two percussion items don't fit behind the same laser, but one on each side does.
void TestPktracks::percussionSpreadsBeforeUsingPinwheels()
{
    QuantizedSong song;
    for (int s = 0; s <= 16; ++s) {
        StepNote kick;
        kick.midi = 36;
        kick.kind = ItemKind::BigDrum;
        kick.percussion = true;
        StepNote snare;
        snare.midi = 38;
        snare.kind = ItemKind::BooBox;
        snare.percussion = true;
        if (s % 2 == 0) {
            song.steps.insert(s, {kick, snare, melodicNote(60), melodicNote(64)});
        } else {
            song.steps.insert(s, {melodicNote(60), melodicNote(64), kick, snare});
        }
        song.lastStep = s;
        song.totalNotes += 4;
    }

    const GenerationResult result = generateTrack(song, ImportProfile());
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, song.totalNotes);
    QCOMPARE(result.stats.pinwheels, 0);
}

void TestPktracks::rectangularGenerationLoops()
{
    QMap<int, QVector<int>> steps;
    for (int s = 0; s < 40; s += 2) {
        steps[s] = {48 + (s % 24)};
    }
    QuantizedSong song = songFromSteps(steps);
    song.lastStep = 39; // even period of 40 steps

    ImportProfile profile;
    profile.geometry = TrackGeometry::Rectangular;
    profile.rectSquareness = 1.0;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, song.totalNotes);
    QCOMPARE(result.stats.pathTiles, 40);

    // The circuit must close: every rail with degree 2.
    GridModel model;
    QString error;
    QVERIFY(buildGridModelFromLayout(result.layout, &model, &error));
    for (const Item& item : model.items()) {
        if (item.kind == ItemKind::Rail) {
            QCOMPARE(model.railDegree({item.anchor, item.layer}), 2);
        }
    }
}

void TestPktracks::rectangularSquarenessChangesShape()
{
    QMap<int, QVector<int>> steps;
    for (int s = 0; s < 60; s += 3) {
        steps[s] = {50};
    }
    QuantizedSong song = songFromSteps(steps);
    song.lastStep = 59;

    ImportProfile squareProfile;
    squareProfile.geometry = TrackGeometry::Rectangular;
    squareProfile.rectSquareness = 1.0;
    const GenerationResult squareResult = generateTrack(song, squareProfile);
    QVERIFY2(squareResult.ok, qPrintable(squareResult.error));

    ImportProfile flatProfile;
    flatProfile.geometry = TrackGeometry::Rectangular;
    flatProfile.rectSquareness = 0.0;
    const GenerationResult flatResult = generateTrack(song, flatProfile);
    QVERIFY2(flatResult.ok, qPrintable(flatResult.error));

    const double squareRatio = double(squareResult.stats.width) / squareResult.stats.height;
    const double flatRatio = double(flatResult.stats.width) / flatResult.stats.height;
    QVERIFY(flatRatio > squareRatio);
}

void TestPktracks::zigzagGenerationMatchesSimulation()
{
    QMap<int, QVector<int>> steps;
    for (int s = 0; s <= 180; s += 2) {
        steps[s] = {48 + (s % 26)};
        if (s % 8 == 0) {
            steps[s].push_back(48 + ((s + 7) % 26));
        }
    }
    const QuantizedSong song = songFromSteps(steps);

    ImportProfile profile;
    profile.geometry = TrackGeometry::Zigzag;
    profile.zigzagRowGap = 7;
    profile.zigzagAspect = 1.0;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QVERIFY(result.stats.rows >= 2);
    QVERIFY(result.stats.placedNotes > 0);
    QCOMPARE(result.stats.placedNotes, song.totalNotes);
}

void TestPktracks::zigzagPlacesAsManyNotesAsLinear_data()
{
    QTest::addColumn<int>("notesPerStep");
    QTest::addColumn<int>("rowGap");

    for (int notesPerStep : {1, 2}) {
        for (int rowGap : {5, 7}) {
            QTest::addRow("%d note(s), row gap %d", notesPerStep, rowGap) << notesPerStep << rowGap;
        }
    }
}

// Notes on every step, so that the corners and the connectors get some too.
void TestPktracks::zigzagPlacesAsManyNotesAsLinear()
{
    QFETCH(int, notesPerStep);
    QFETCH(int, rowGap);

    QMap<int, QVector<int>> steps;
    for (int s = 0; s <= 180; ++s) {
        for (int i = 0; i < notesPerStep; ++i) {
            steps[s].push_back(48 + ((s + 7 * i) % 26));
        }
    }
    const QuantizedSong song = songFromSteps(steps);

    ImportProfile profile;
    const GenerationResult linear = generateTrack(song, profile);
    QVERIFY2(linear.ok, qPrintable(linear.error));
    QCOMPARE(linear.stats.placedNotes, song.totalNotes);

    profile.geometry = TrackGeometry::Zigzag;
    profile.zigzagRowGap = rowGap;
    const GenerationResult zigzag = generateTrack(song, profile);
    QVERIFY2(zigzag.ok, qPrintable(zigzag.error));
    QVERIFY2(zigzag.warnings.isEmpty(), qPrintable(zigzag.warnings.join("; ")));
    QVERIFY(zigzag.stats.rows >= 3);
    QCOMPARE(zigzag.stats.placedNotes, linear.stats.placedNotes);
    QVERIFY(zigzag.dropped.isEmpty());
}

// Around a corner, the beam of one step's laser can reach the pinwheel of another.
void TestPktracks::zigzagPinwheelsOnlyFireTheirOwnStep()
{
    for (int lastStep = 120; lastStep <= 180; lastStep += 3) {
        QMap<int, QVector<int>> steps;
        for (int s = 0; s <= lastStep; s += 3) {
            for (int i = 0; i < 8; ++i) {
                steps[s].push_back(48 + ((s + 3 * i) % 26));
            }
        }
        const QuantizedSong song = songFromSteps(steps);

        ImportProfile profile;
        profile.geometry = TrackGeometry::Zigzag;
        profile.maxPinwheelDepth = 2;

        const GenerationResult result = generateTrack(song, profile);
        QVERIFY2(result.ok, qPrintable(result.error));
        QVERIFY(result.stats.pinwheels > 0);
        QVERIFY2(result.warnings.isEmpty(),
            qPrintable(QString("last step %1: %2").arg(lastStep).arg(result.warnings.join("; "))));
        QCOMPARE(result.stats.placedNotes + result.dropped.size(), song.totalNotes);
    }
}

void TestPktracks::percussionGeneration()
{
    QuantizedSong song;
    for (int s = 0; s <= 16; s += 4) {
        StepNote kick;
        kick.midi = 36;
        kick.kind = ItemKind::BigDrum;
        kick.percussion = true;
        kick.priority = 1;
        StepNote snare;
        snare.midi = 38;
        snare.kind = ItemKind::BooBox;
        snare.percussion = true;
        snare.priority = 1;
        song.steps.insert(s, {melodicNote(60, 0), kick, snare});
        song.lastStep = s;
        song.totalNotes += 3;
    }

    ImportProfile profile;
    profile.geometry = TrackGeometry::Linear;

    const GenerationResult result = generateTrack(song, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, song.totalNotes);
    QCOMPARE(result.stats.percussion, 10);
    QCOMPARE(countKind(result.layout, ItemKind::BigDrum), 5);
    QCOMPARE(countKind(result.layout, ItemKind::BooBox), 5);
}

void TestPktracks::midiFormat0SeparatesPercussion()
{
    // One track holding both a melody and a kick drum on channel 10.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString midiPath = dir.filePath("format0.mid");

    smf::MidiFile file;
    file.setTicksPerQuarterNote(480);
    file.addTempo(0, 0, 120.0);
    file.addTrackName(0, 0, "Song");
    for (int i = 0; i < 8; ++i) {
        file.addNoteOn(0, i * 480, 0, 72, 100);
        file.addNoteOff(0, i * 480 + 240, 0, 72);
        file.addNoteOn(0, i * 480, 9, 36, 100);
        file.addNoteOff(0, i * 480 + 120, 9, 36);
    }
    file.sortTracks();
    QVERIFY(file.write(midiPath.toStdString()));

    MidiSong song;
    QString error;
    QVERIFY2(song.load(midiPath, &error), qPrintable(error));
    QCOMPARE(song.tracks.size(), 2);
    QCOMPARE(song.tracks[0].noteCount, 8);
    QCOMPARE(song.tracks[0].minMidi, 72);
    QVERIFY(song.tracks[0].suggestedRole == TrackRole::Melody);
    QCOMPARE(song.tracks[1].index, 1);
    QCOMPARE(song.tracks[1].noteCount, 8);
    QVERIFY(song.tracks[1].isPercussion);
    QVERIFY(song.tracks[1].suggestedRole == TrackRole::Percussion);

    ImportProfile profile;
    for (const MidiTrackInfo& info : song.tracks) {
        profile.tracks.push_back({info.index, true, 0, info.suggestedRole});
    }
    int melodic = 0;
    int percussion = 0;
    for (const QVector<StepNote>& notes : quantizeSong(song, profile).steps) {
        for (const StepNote& note : notes) {
            (note.percussion ? percussion : melodic) += 1;
        }
    }
    QCOMPARE(melodic, 8);
    QCOMPARE(percussion, 8);
}

void TestPktracks::midiFileEndToEnd()
{
    // Writes a real MIDI file (melody + drums) and runs the full pipeline:
    // reading, analysis, quantization and linear generation.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString midiPath = dir.filePath("song.mid");

    smf::MidiFile file;
    file.setTicksPerQuarterNote(480);
    file.addTracks(2);
    file.addTempo(0, 0, 120.0);
    file.addTrackName(1, 0, "Melody");
    const int melody[] = {60, 62, 64, 65, 67, 69, 71, 72};
    for (int i = 0; i < 8; ++i) {
        file.addNoteOn(1, i * 480, 0, melody[i], 100);
        file.addNoteOff(1, i * 480 + 240, 0, melody[i]);
    }
    file.addTrackName(2, 0, "Drums");
    for (int i = 0; i < 8; i += 2) {
        file.addNoteOn(2, i * 480, 9, 36, 100);
        file.addNoteOff(2, i * 480 + 120, 9, 36);
    }
    file.sortTracks();
    QVERIFY(file.write(midiPath.toStdString()));

    MidiSong song;
    QString error;
    QVERIFY2(song.load(midiPath, &error), qPrintable(error));
    // The wizard relies on the full path to detect reloads and suggest the save folder.
    QCOMPARE(song.path, midiPath);
    QCOMPARE(song.ppq, 480);
    QCOMPARE(song.initialBpm, 120.0);
    QCOMPARE(song.notes.size(), 12);
    QVERIFY(song.tracks.size() >= 3);
    QCOMPARE(song.tracks[1].name, QString("Melody"));
    QVERIFY(song.tracks[2].isPercussion);
    QCOMPARE(song.tracks[2].suggestedRole, TrackRole::Percussion);

    ImportProfile profile;
    profile.msPerTile = 125; // quarter note @ 120 bpm = 500ms = 4 steps
    profile.tracks = {
        TrackImportSettings{1, true, 0, TrackRole::Melody},
        TrackImportSettings{2, true, 1, TrackRole::Percussion},
    };
    profile.geometry = TrackGeometry::Linear;

    const QuantizedSong quantized = quantizeSong(song, profile);
    QCOMPARE(quantized.totalNotes, 12);
    QCOMPARE(quantized.lastStep, 28);

    const GenerationResult result = generateTrack(quantized, profile);
    QVERIFY2(result.ok, qPrintable(result.error));
    QVERIFY2(result.warnings.isEmpty(), qPrintable(result.warnings.join("; ")));
    QCOMPARE(result.stats.placedNotes, 12);
    QCOMPARE(countKind(result.layout, ItemKind::BigDrum), 4);
}

void TestPktracks::ticoTicoImportMatchesSimplified()
{
    const QStringList candidates = {
        QStringLiteral("D:/Downloads/Telegram Desktop/Tico_Tico_no_fub_for__Hands__1781297373595.mid"),
        QStringLiteral(PKTRACKS_ROOT "/Tico_Tico_no_fub_for__Hands__1781297373595.mid"),
    };
    QString midiPath;
    for (const QString& path : candidates) {
        if (QFile::exists(path)) {
            midiPath = path;
            break;
        }
    }
    if (midiPath.isEmpty()) {
        QSKIP("Tico-Tico MIDI file not found");
    }

    MidiSong song;
    QString error;
    QVERIFY2(song.load(midiPath, &error), qPrintable(error));

    QVector<int> enabled;
    QHash<int, TrackRole> roles;
    for (const MidiTrackInfo& track : song.tracks) {
        if (track.noteCount <= 0 || track.isPercussion) {
            continue;
        }
        enabled.push_back(track.index);
        roles.insert(track.index, track.suggestedRole);
    }
    QVERIFY(enabled.size() >= 4);
    QCOMPARE(suggestTranspose(song.notes, enabled, roles), -4);
    QVERIFY(qAbs(suggestGridBpm(song) - 70.0) < 0.01);
    QCOMPARE(msPerTileFromBpm(70.0, 4), 214);

    ImportProfile profile;
    profile.gridDivisor = 4;
    profile.msPerTile = 214;
    profile.transpose = -4;
    profile.foldToRange = true;
    profile.outerVoicesOnly = true;
    profile.maxNotesPerStep = 4;
    for (int i = 0; i < enabled.size(); ++i) {
        profile.tracks.push_back(
            {enabled[i], true, i, roles.value(enabled[i])});
    }
    const auto unique = suggestUniqueBarRangesMs(song, enabled, 4);
    QVERIFY(!unique.isEmpty());
    for (const auto& range : unique) {
        profile.ranges.push_back({range.first, range.second});
    }

    const QuantizedSong quantized = quantizeSong(song, profile);
    const QVector<int> goldOpen = {72, 70, 68, 67, 65, 64, 67, 68, 70, 72, 72};
    QVector<int> tops;
    int openingDoubles = 0;
    for (int step = 0; step <= quantized.lastStep && tops.size() < goldOpen.size(); ++step) {
        const QVector<StepNote> notes = quantized.steps.value(step);
        if (notes.isEmpty()) {
            continue;
        }
        int top = notes.first().midi;
        int bottom = notes.first().midi;
        for (const StepNote& note : notes) {
            top = std::max(top, note.midi);
            bottom = std::min(bottom, note.midi);
        }
        if (tops.size() < 11 && top != bottom) {
            ++openingDoubles;
        }
        tops.push_back(top);
    }
    QCOMPARE(tops, goldOpen);
    QVERIFY(openingDoubles >= 8);
    QSet<int> first;
    for (const StepNote& note : quantized.steps.value(0)) {
        first.insert(note.midi);
    }
    QVERIFY(first.contains(72));
    QVERIFY(first.contains(48));
    QVERIFY2(quantized.lastStep >= 450 && quantized.lastStep <= 500,
        qPrintable(QString("lastStep=%1 (target ~476)").arg(quantized.lastStep)));
}

void TestPktracks::regressionExistingLayouts()
{
    const QStringList files = {
        QStringLiteral(PKTRACKS_ROOT "/vibraphone_loop.pktrack.json"),
        QStringLiteral(PKTRACKS_ROOT "/select8_loop.pktrack.json"),
    };
    for (const QString& file : files) {
        if (!QFile::exists(file)) {
            QSKIP("regression layout not found");
        }
        TrackLayout layout;
        QString error;
        QVERIFY2(loadLayoutFile(file, &layout, &error), qPrintable(file + ": " + error));

        GridModel model;
        QVERIFY2(buildGridModelFromLayout(layout, &model, &error), qPrintable(file + ": " + error));

        const LayoutSimulation::Result sim = LayoutSimulation::run(model, layout.initialDirection);
        QVERIFY2(sim.error.isEmpty(), qPrintable(file + ": " + sim.error));
        QVERIFY(!sim.events.isEmpty());
    }
}

namespace {

QVector<int> idsOf(const QVector<const Item*>& items)
{
    QVector<int> ids;
    ids.reserve(items.size());
    for (const Item* item : items) {
        ids.push_back(item->id);
    }
    return ids;
}

QVector<int> bruteForceOccupyingIds(const GridModel& model, const QPoint& cell, int layer)
{
    QVector<int> ids;
    const LayerCell target{cell, layer};
    for (const Item& item : model.items()) {
        if (model.occupiedLayerCells(item).contains(target)) {
            ids.push_back(item.id);
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

bool bruteForceHasRail(const GridModel& model, const QPoint& cell, int layer)
{
    for (const Item& item : model.items()) {
        if (item.kind == ItemKind::Rail && item.anchor == cell && item.layer == layer) {
            return true;
        }
    }
    return false;
}

QVector<int> bruteForceLaserIds(const GridModel& model)
{
    QVector<int> ids;
    for (const Item& item : model.items()) {
        if (item.kind == ItemKind::Laser) {
            ids.push_back(item.id);
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

void assertIndexedQueriesMatch(const GridModel& model)
{
    QSet<LayerCell> cells;
    for (const Item& item : model.items()) {
        for (const LayerCell& cell : model.occupiedLayerCells(item)) {
            cells.insert(cell);
            cells.insert({cell.cell + QPoint(1, 0), cell.layer});
            cells.insert({cell.cell + QPoint(0, 1), cell.layer});
        }
    }

    for (const LayerCell& cell : cells) {
        QVector<int> indexed = idsOf(model.itemsOccupying(cell.cell, cell.layer));
        std::sort(indexed.begin(), indexed.end());
        QCOMPARE(indexed, bruteForceOccupyingIds(model, cell.cell, cell.layer));
        QCOMPARE(model.hasRailAt(cell.cell, cell.layer), bruteForceHasRail(model, cell.cell, cell.layer));
    }

    QVector<int> laserIds = idsOf(model.laserSensors());
    std::sort(laserIds.begin(), laserIds.end());
    QCOMPARE(laserIds, bruteForceLaserIds(model));
}

} // namespace

void TestPktracks::gridModelIndexesMatchBruteForce()
{
    GridModel model;
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(0, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(1, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(2, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::MusicLowDo, QPoint(1, 1), 0, 0));
    QVERIFY(model.addItem(ItemKind::Laser, QPoint(1, -1), 0, directionToRotation(Direction::South)));
    QVERIFY(model.addItem(ItemKind::BooBox, QPoint(3, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::Handcar, QPoint(0, 0), 0, 0));
    assertIndexedQueriesMatch(model);
}

void TestPktracks::gridModelIndexesSurviveMutations()
{
    GridModel model;
    int railId = 0;
    int matId = 0;
    int laserId = 0;
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(0, 0), 0, 0, &railId));
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(1, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(2, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::MusicRe, QPoint(1, 1), 0, 0, &matId));
    QVERIFY(model.addItem(ItemKind::Laser, QPoint(1, -1), 0, directionToRotation(Direction::South), &laserId));
    QVERIFY(model.addItem(ItemKind::Handcar, QPoint(0, 0), 0, 0));
    assertIndexedQueriesMatch(model);

    QVERIFY(model.moveItem(matId, QPoint(2, 1)));
    assertIndexedQueriesMatch(model);

    QVERIFY(model.rotateItem(laserId));
    assertIndexedQueriesMatch(model);

    QVERIFY(model.moveItems({matId}, QPoint(0, 1)));
    assertIndexedQueriesMatch(model);

    model.shiftLayersUp(0);
    assertIndexedQueriesMatch(model);

    QVERIFY(model.removeItem(matId));
    assertIndexedQueriesMatch(model);

    GridModel copied = model;
    assertIndexedQueriesMatch(copied);
}

void TestPktracks::gridModelRemovesLargeSelectionAtOnce()
{
    GridModel model;
    constexpr int kLength = 4000;
    for (int x = 0; x < kLength; ++x) {
        QVERIFY(model.addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    QVERIFY(model.addItem(ItemKind::Handcar, QPoint(0, 0), 0, 0));
    QVERIFY(model.addItem(ItemKind::MusicSol, QPoint(0, -2), 0, 0));
    const int matId = model.items().last().id;

    QVector<int> rails;
    for (const Item& item : model.items()) {
        if (item.kind == ItemKind::Rail) {
            rails.push_back(item.id);
        }
    }
    model.setDirty(false);
    QVERIFY(!model.removeItems({-1}));
    QVERIFY(!model.isDirty());

    QElapsedTimer timer;
    timer.start();
    QVERIFY(model.removeItems(rails));
    // Quadratic removal took seconds here.
    QVERIFY2(timer.elapsed() < 500, qPrintable(QString::number(timer.elapsed())));

    // The handcar left with its rail; the mat stayed and is still indexed.
    QCOMPARE(model.items().size(), 1);
    QVERIFY(model.findItem(matId) != nullptr);
    QVERIFY(!model.hasRailAt(QPoint(0, 0), 0));
    QVERIFY(model.isDirty());
}

void TestPktracks::playbackHotPathKeepsPace()
{
    const QString path = QStringLiteral(PKTRACKS_ROOT "/canon_rock.pktrack.json");
    if (!QFile::exists(path)) {
        QSKIP("canon_rock.pktrack.json not found");
    }

    TrackLayout layout;
    QString error;
    QVERIFY2(loadLayoutFile(path, &layout, &error), qPrintable(error));

    GridModel model;
    QVERIFY2(buildGridModelFromLayout(layout, &model, &error), qPrintable(error));

    const int msPerTile = std::max(1, layout.msPerTile);
    const int targetSteps = std::max(1, 60000 / msPerTile); // ~60s nominal
    const auto handcar = model.firstHandcarCell();
    QVERIFY(handcar.has_value());

    std::optional<LayerCell> previous;
    LayerCell current = *handcar;
    QVector<int> activeLaserIds;
    int sounds = 0;

    QElapsedTimer timer;
    timer.start();
    for (int step = 0; step < targetSteps; ++step) {
        const auto next = LayoutSimulation::nextRailCell(model, current, previous, layout.initialDirection);
        if (!next.has_value()) {
            break;
        }
        previous = current;
        current = *next;
        LayoutSimulation::triggerLasersForCart(model, current, activeLaserIds, [&](const Item&) {
            ++sounds;
        });
    }
    const qint64 elapsedMs = timer.elapsed();
    const qint64 budgetMs = static_cast<qint64>(targetSteps) * msPerTile;

    QVERIFY2(elapsedMs < budgetMs,
             qPrintable(QString("slow hot path: %1 ms for %2 tiles (budget %3 ms, sounds=%4)")
                            .arg(elapsedMs)
                            .arg(targetSteps)
                            .arg(budgetMs)
                            .arg(sounds)));
}

void TestPktracks::aboutInfoHasEveryLicenseText()
{
    QVERIFY(!AboutInfo::version().isEmpty());
    QVERIFY(AboutInfo::licenseText(AboutInfo::licenseFile()).contains(QLatin1String("GNU GENERAL PUBLIC LICENSE")));

    const QList<ThirdPartyComponent> components = AboutInfo::components();
    QVERIFY(!components.isEmpty());
    for (const ThirdPartyComponent& component : components) {
        QVERIFY2(!component.license.isEmpty(), qPrintable(component.name));
        QVERIFY2(!AboutInfo::licenseText(component.licenseFile).isEmpty(), qPrintable(component.name));
    }
}

void TestPktracks::licenseParagraphsJoinWrappedLines()
{
    const QStringList paragraphs = AboutInfo::licenseParagraphs(QStringLiteral("midifile.txt"));
    QCOMPARE(paragraphs.value(0),
             QStringLiteral("Copyright (c) 1999-2018, Craig Stuart Sapp\nAll rights reserved."));
    QCOMPARE(paragraphs.value(1),
             QStringLiteral("Redistribution and use in source and binary forms, with or without modification, "
                            "are permitted provided that the following conditions are met:"));
}

void TestPktracks::laserCountMatchesTheLaserTargets()
{
    // Sound items of every shape among lasers facing every way, on four layers.
    GridModel model;
    const QVector<ItemKind> kinds = {ItemKind::Laser, ItemKind::MusicMi, ItemKind::Laser, ItemKind::BigDrum,
                                     ItemKind::Laser, ItemKind::BooBox, ItemKind::Rail};
    int next = 0;
    for (int layer = 0; layer < 4; ++layer) {
        for (int y = 0; y < 9; ++y) {
            for (int x = 0; x < 9; ++x, ++next) {
                model.addItem(kinds[next % kinds.size()], QPoint(x, y), layer, (next / 3) % 4);
            }
        }
    }

    QSet<int> counts;
    for (const Item& item : model.items()) {
        if (!isSoundItem(item.kind)) {
            continue;
        }
        int expected = 0;
        const QVector<LayerCell> cells = model.occupiedLayerCells(item);
        for (const Item* laser : model.laserSensors()) {
            const QVector<LayerCell> targets = laserSoundTargetCells(*laser);
            if (std::any_of(cells.cbegin(), cells.cend(), [&](const LayerCell& cell) { return targets.contains(cell); })) {
                ++expected;
            }
        }
        QCOMPARE(model.laserCountFor(item), expected);
        counts.insert(expected);
    }
    QVERIFY(counts.size() > 3); // the map covers different counts
}

void TestPktracks::triggerCountsDrawTheSameWhenClipped()
{
    GridModel model;
    QVERIFY(model.addItem(ItemKind::Laser, QPoint(2, 2), 0, 0));
    QVERIFY(model.addItem(ItemKind::MusicMi, QPoint(2, 3), 0, 0));
    QVERIFY(model.addItem(ItemKind::BigDrum, QPoint(3, 2), 0, 0));
    QVERIFY(model.addItem(ItemKind::MusicRe, QPoint(9, 9), 0, 0));

    const MapRenderer renderer(&model);
    MapRenderState state;
    state.showTriggerCountOverlay = true;
    const MapRenderOptions options;
    const QImage whole = renderer.renderLayerToImage(0, state, options);

    // Repaint the map in tiles that cut through the items and their badges.
    QImage tiled(whole.size(), whole.format());
    tiled.fill(options.colors.background);
    const QSize tile(50, 50);
    for (int y = 0; y < whole.height(); y += tile.height()) {
        for (int x = 0; x < whole.width(); x += tile.width()) {
            const QRect clip(QPoint(x, y), tile);
            QPainter painter(&tiled);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setClipRect(clip);
            renderer.paintMap(painter, 0, state, options, &clip);
        }
    }
    QCOMPARE(tiled, whole);
}

void TestPktracks::handcarArrowShowsTheDirection()
{
    GridModel model;
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(2, 2), 0, 0));
    QVERIFY(model.addItem(ItemKind::Handcar, QPoint(2, 2), 0, 0));
    const MapRenderer renderer(&model);

    QVector<QImage> placed;
    for (Direction direction : {Direction::North, Direction::East, Direction::South, Direction::West}) {
        MapRenderState state;
        state.initialDirection = direction;
        const QImage image = renderer.renderLayerToImage(0, state, {});
        QVERIFY(!placed.contains(image));
        placed << image;

        // The moving cart has a direction of its own.
        MapRenderState moving;
        moving.initialDirection = directionFromRotation(directionToRotation(direction) + 1);
        moving.simulationCart = LayerCell{QPoint(2, 2), 0};
        moving.simulationCartDirection = direction;
        QCOMPARE(renderer.renderLayerToImage(0, moving, {}), image);
    }
}

void TestPktracks::triggerCountsStayFastOnLargeMaps()
{
    GridModel model;
    for (int i = 0; i < 2000; ++i) {
        const QPoint cell((i % 100) * 2, (i / 100) * 4);
        QVERIFY(model.addItem(ItemKind::Laser, cell, 0, 2));
        QVERIFY(model.addItem(ItemKind::MusicMi, cell - QPoint(0, 1), 0, 0));
        QVERIFY(model.addItem(ItemKind::MusicMi, cell + QPoint(1, 0), 0, 0));
    }

    const MapRenderer renderer(&model);
    MapRenderState state;
    state.showTriggerCountOverlay = true;
    const QRect clip(400, 300, 44, 44); // what one step of the cart repaints
    QImage image(500, 400, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    QElapsedTimer timer;
    timer.start();
    renderer.paintMap(painter, 0, state, MapRenderOptions(), &clip);
    // Takes a few milliseconds. Comparing every item with every laser took seconds.
    QVERIFY2(timer.elapsed() < 1000, qPrintable(QString("%1 ms").arg(timer.elapsed())));
}

QTEST_MAIN(TestPktracks)
#include "tst_pktracks.moc"
