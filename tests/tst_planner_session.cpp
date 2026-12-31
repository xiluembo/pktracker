// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "LayoutSimulator.h"
#include "PlannerSession.h"

#include <QtCore/QTemporaryDir>
#include <QtTest/QtTest>

namespace {

// Straight eastbound track with the handcar on its first tile.
void buildLine(PlannerSession& session, int length)
{
    for (int x = 0; x < length; ++x) {
        QVERIFY(session.model().addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    QVERIFY(session.model().addItem(ItemKind::Handcar, QPoint(0, 0), 0, 0));
    session.setInitialDirection(directionToRotation(Direction::East));
}

// What a UI reads from the session while handling playbackStateChanged.
struct Observed {
    bool playing = false;
    bool paused = false;
    bool canPlay = false;
};

// Everything undo is expected to bring back, in comparable form.
QString snapshot(const PlannerSession& session)
{
    QStringList parts{QStringLiteral("layers=%1 north=%2").arg(session.maxLayer()).arg(session.mapNorthAsInt())};
    for (const Item& item : session.model().items()) {
        parts << QStringLiteral("%1:%2@%3,%4/%5r%6")
                     .arg(item.id).arg(static_cast<int>(item.kind))
                     .arg(item.anchor.x()).arg(item.anchor.y())
                     .arg(item.layer).arg(item.rotationQuarters);
    }
    return parts.join(QLatin1Char(' '));
}

} // namespace

class TestPlannerSession : public QObject {
    Q_OBJECT

private slots:
    void playbackSignalsExposeTheNewState();
    void editingIsBlockedWhilePlaying();
    void pausedCartFollowsAddedBottomLayer();
    void savedSettingsMarkTheLayoutAsModified();
    void everyEditCanBeUndoneAndRedone();
    void aDragUndoesAsOneStep();
    void rejectedEditsAreNotRecorded();
    void undoKeepsTheModifiedFlagHonest();
    void loadingALayoutClearsTheHistory();
    void undoIsBlockedWhilePlayingAndStopsAPausedCart();
    void buildModeMarksItems();
    void buildModeBlocksEditing();
    void buildProgressIsResumedFromTheFile();
    void placingItemsTakesThemFromTheInventory();
    void inventoryIsPartOfTheLayout();
    void nextMissingItemIsSelectedAndRevealed();
    void rotatingTheHandcarChangesTheInitialDirection();
    void cartDirectionFollowsTheTrack();
};

void TestPlannerSession::playbackSignalsExposeTheNewState()
{
    PlannerSession session;
    buildLine(session, 10);

    Observed seen;
    int notifications = 0;
    connect(&session, &PlannerSession::playbackStateChanged, this, [&]() {
        seen = {session.isPlaying(), session.isPaused(), session.canPlay()};
        ++notifications;
    });

    session.play();
    QCOMPARE(notifications, 1);
    QVERIFY(seen.playing);
    QVERIFY(!seen.paused);
    QVERIFY(!session.canPlay());

    // A second play() while running must not restart the step timing.
    session.play();
    QCOMPARE(notifications, 1);

    session.pause();
    QCOMPARE(notifications, 2);
    QVERIFY(!seen.playing);
    QVERIFY(seen.paused);
    QVERIFY(session.canPlay());

    session.play();
    QCOMPARE(notifications, 3);
    QVERIFY(seen.playing);

    session.stop();
    QCOMPARE(notifications, 4);
    QVERIFY(!seen.playing);
    QVERIFY(!seen.paused);
    QVERIFY(session.canPlay());
}

void TestPlannerSession::editingIsBlockedWhilePlaying()
{
    PlannerSession session;
    buildLine(session, 10);
    QVERIFY(session.model().addItem(ItemKind::MusicSol, QPoint(3, -2), 0, 0));
    const int matId = session.model().items().last().id;
    session.setSelectedItem(matId);
    session.copySelection();
    const int count = session.model().items().size();

    session.play();
    session.rotateSelected();
    QCOMPARE(session.model().findItem(matId)->rotationQuarters, 0);
    session.pasteClipboard();
    session.cutSelection();
    session.deleteSelected();
    QCOMPARE(session.model().items().size(), count);

    session.stop();
    session.setSelectedItem(matId);
    session.deleteSelected();
    QCOMPARE(session.model().items().size(), count - 1);
}

void TestPlannerSession::pausedCartFollowsAddedBottomLayer()
{
    PlannerSession session;
    buildLine(session, 10);
    session.setMsPerTile(1);

    session.play();
    session.pause();
    session.addBottomLayer();
    QCOMPARE(session.simulationCart()->layer, 1);

    QSignalSpy moved(&session, &PlannerSession::cartMoved);
    session.play();
    QVERIFY(moved.wait(1000));
    QVERIFY(session.simulationCart().has_value());
    QVERIFY(session.simulationCart()->cell.x() > 0);
    QCOMPARE(session.simulationCart()->layer, 1);
}

void TestPlannerSession::savedSettingsMarkTheLayoutAsModified()
{
    PlannerSession session;
    QSignalSpy dirtyChanged(&session, &PlannerSession::dirtyChanged);
    const auto expectModified = [&](const std::function<void()>& change) {
        session.model().setDirty(false);
        dirtyChanged.clear();
        change();
        QVERIFY(session.isDirty());
        QVERIFY(dirtyChanged.count() > 0);
    };

    expectModified([&]() { session.setMsPerTile(session.msPerTile() + 1); });
    expectModified([&]() { session.setInitialDirection(directionToRotation(Direction::East)); });
    expectModified([&]() { session.setMapNorth(Direction::West); });
    expectModified([&]() { session.addBottomLayer(); });

    // Loading a layout brings its own settings and is not a modification.
    TrackLayout layout;
    layout.msPerTile = 77;
    layout.initialDirection = Direction::South;
    QString error;
    QVERIFY2(session.loadTrackLayout(layout, &error), qPrintable(error));
    QVERIFY(!session.isDirty());
}

void TestPlannerSession::everyEditCanBeUndoneAndRedone()
{
    PlannerSession session;
    const auto tapWith = [&](std::optional<ItemKind> tool, const QPoint& cell) {
        session.handleCellClicked(cell, tool, Qt::NoModifier);
    };
    const QVector<std::function<void()>> edits = {
        [&]() { tapWith(ItemKind::MusicSol, QPoint(2, 2)); },
        [&]() { session.rotateSelected(); },
        [&]() { QVERIFY(session.handleItemDragged(session.selectedItemIds().first(), QPoint(4, 4))); },
        [&]() { session.copySelection(); session.pasteClipboard(); },
        [&]() { session.cutSelection(); },
        [&]() { session.setMapNorth(Direction::East); },
        [&]() { session.addTopLayer(); },
        [&]() { session.addBottomLayer(); },
        [&]() {
            session.setCurrentLayer(1);
            tapWith(std::nullopt, QPoint(4, 4));
            session.deleteSelected();
        },
    };

    QVERIFY(!session.canUndo());
    QStringList states{snapshot(session)};
    for (const auto& edit : edits) {
        edit();
        QVERIFY2(snapshot(session) != states.last(), qPrintable(states.last()));
        states << snapshot(session);
    }

    for (int i = states.size() - 2; i >= 0; --i) {
        QVERIFY(session.canUndo());
        session.undo();
        QCOMPARE(snapshot(session), states[i]);
        QVERIFY(session.currentLayer() <= session.maxLayer());
    }
    QVERIFY(!session.canUndo());

    for (int i = 1; i < states.size(); ++i) {
        QVERIFY(session.canRedo());
        session.redo();
        QCOMPARE(snapshot(session), states[i]);
    }
    QVERIFY(!session.canRedo());

    // A new edit drops what could be redone.
    session.undo();
    QVERIFY(session.canRedo());
    tapWith(ItemKind::Rail, QPoint(9, 9));
    QVERIFY(!session.canRedo());
}

void TestPlannerSession::aDragUndoesAsOneStep()
{
    PlannerSession session;
    session.handleCellClicked(QPoint(0, 0), ItemKind::BooBox, Qt::NoModifier);
    const int id = session.selectedItemIds().first();
    const QString placed = snapshot(session);

    session.beginEditGroup();
    for (int x = 1; x <= 5; ++x) {
        QVERIFY(session.handleItemDragged(id, QPoint(x, 0)));
    }
    session.endEditGroup();
    session.undo();
    QCOMPARE(snapshot(session), placed);
}

void TestPlannerSession::rejectedEditsAreNotRecorded()
{
    PlannerSession session;
    session.handleCellClicked(QPoint(0, 0), ItemKind::Handcar, Qt::NoModifier); // needs a rail
    session.deleteSelected();
    session.pasteClipboard();
    session.handleCellClicked(QPoint(0, 0), std::nullopt, Qt::NoModifier);
    session.setMsPerTile(session.msPerTile() + 1);
    QVERIFY(!session.canUndo());

    // A drag that stays on the same cell changes nothing either.
    session.handleCellClicked(QPoint(0, 0), ItemKind::BooBox, Qt::NoModifier);
    const int id = session.selectedItemIds().first();
    session.undo();
    session.redo();
    QVERIFY(session.handleItemDragged(id, QPoint(0, 0)));
    session.undo();
    QVERIFY(session.isEmpty());
    QVERIFY(!session.canUndo());
}

void TestPlannerSession::undoKeepsTheModifiedFlagHonest()
{
    PlannerSession session;
    session.handleCellClicked(QPoint(0, 0), ItemKind::Rail, Qt::NoModifier);
    QVERIFY(session.isDirty());
    session.undo();
    QVERIFY(!session.isDirty()); // back to the untouched map
    session.redo();
    QVERIFY(session.isDirty());

    QTemporaryDir dir;
    QVERIFY(session.saveLayoutToPath(dir.filePath(QStringLiteral("a.pktrack.json"))));
    QVERIFY(!session.isDirty());
    session.undo();
    QVERIFY(session.isDirty()); // the file still has the rail
    session.redo();
    QVERIFY(!session.isDirty());

    // Settings are not undone, so no earlier state matches the file any more.
    session.setMsPerTile(session.msPerTile() + 1);
    session.undo();
    QVERIFY(session.isDirty());
}

void TestPlannerSession::loadingALayoutClearsTheHistory()
{
    PlannerSession session;
    session.handleCellClicked(QPoint(0, 0), ItemKind::Rail, Qt::NoModifier);
    session.handleCellClicked(QPoint(1, 0), ItemKind::Rail, Qt::NoModifier);
    session.undo();
    QString error;
    QVERIFY2(session.loadTrackLayout(TrackLayout(), &error), qPrintable(error));
    QVERIFY(!session.canUndo());
    QVERIFY(!session.canRedo());
}

void TestPlannerSession::buildModeMarksItems()
{
    PlannerSession session;
    buildLine(session, 5);
    QVERIFY(session.model().addItem(ItemKind::Rail, QPoint(0, 0), 1, 0));
    session.setSelectedTool(ItemKind::Rail);
    session.setBuildMode(true);
    QVERIFY(session.isBuildMode());
    QCOMPARE(session.selectedToolAsInt(), -1);
    QCOMPARE(session.itemsInLayer(), 6); // with the handcar
    QCOMPARE(session.itemsInMap(), 7);
    session.model().setDirty(false);

    const auto tap = [&](const QPoint& cell, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        // Whatever the tool, nothing is placed.
        session.handleCellClicked(cell, ItemKind::Pinwheel, modifiers);
    };
    tap(QPoint(0, 0)); // the rail and the handcar on it
    QCOMPARE(session.builtInLayer(), 2);
    QVERIFY(session.isDirty());
    tap(QPoint(0, 0));
    QCOMPARE(session.builtInLayer(), 0);
    tap(QPoint(0, 4));
    QCOMPARE(session.builtInLayer(), 0);

    // An area that is partly marked gets marked; a complete one is cleared.
    tap(QPoint(1, 0));
    session.handleRectSelection(0, 0, 2, 0);
    QCOMPARE(session.builtInLayer(), 4);
    session.handleRectSelection(0, 0, 2, 0);
    QCOMPARE(session.builtInLayer(), 0);
    session.undo();
    QCOMPARE(session.builtInLayer(), 4);
    session.undo();
    QCOMPARE(session.builtInLayer(), 1);
    session.redo();
    QCOMPARE(session.builtInLayer(), 4);

    // Shift goes on from the last cell.
    tap(QPoint(3, 0));
    tap(QPoint(4, 0), Qt::ShiftModifier);
    QCOMPARE(session.builtInLayer(), 6);
    QCOMPARE(session.itemsInMap() - session.builtInMap(), 1);
    QCOMPARE(session.model().items().size(), 7);
}

void TestPlannerSession::buildModeBlocksEditing()
{
    PlannerSession session;
    buildLine(session, 5);
    QVERIFY(session.model().addItem(ItemKind::MusicSol, QPoint(3, 3), 1, 0));
    session.setCurrentLayer(0);
    session.setSelectedItem(session.model().items().first().id);
    session.copySelection();
    session.play();
    session.setBuildMode(true);
    QVERIFY(!session.isPlaying());
    QVERIFY(!session.hasSelection());

    const QString before = snapshot(session);
    const QVector<std::function<void()>> edits = {
        [&]() { session.pasteClipboard(); },
        [&]() { session.cutSelection(); },
        [&]() { session.deleteSelected(); },
        [&]() { session.rotateSelected(); },
        [&]() { session.addTopLayer(); },
        [&]() { session.addBottomLayer(); },
        [&]() { session.setMapNorth(Direction::East); },
        [&]() { QVERIFY(!session.handleItemDragged(session.model().items().last().id, QPoint(8, 8))); },
    };
    for (const auto& edit : edits) {
        session.showNextMissingItem(); // leaves an item selected
        edit();
        QCOMPARE(snapshot(session), before);
        QVERIFY(!session.canUndo());
    }

    session.setBuildMode(false);
    QCOMPARE(session.itemsInMap(), 0);
    session.pasteClipboard();
    QVERIFY(snapshot(session) != before);
}

void TestPlannerSession::placingItemsTakesThemFromTheInventory()
{
    PlannerSession session;
    buildLine(session, 10);
    session.setBuildMode(true);
    const auto stock = [&](ItemKind kind) {
        for (const ItemNeed& need : session.itemNeeds()) {
            if (need.kind == kind) {
                return need.inInventory;
            }
        }
        return -1;
    };
    const int rail = static_cast<int>(ItemKind::Rail);
    session.model().setDirty(false);
    QSignalSpy changed(&session, &PlannerSession::inventoryChanged);
    session.setInventoryCount(rail, 4);
    QCOMPARE(changed.count(), 1);
    QVERIFY(session.isDirty());
    QVERIFY(!session.canUndo()); // not an edit of the map
    session.setInventoryCount(rail, 4);
    session.setInventoryCount(-1, 4);
    session.setInventoryCount(99, 4);
    QCOMPARE(changed.count(), 1);

    session.handleRectSelection(1, 0, 3, 0);
    QCOMPARE(changed.count(), 2);
    QCOMPARE(stock(ItemKind::Rail), 1);
    session.handleCellClicked(2, 0, 0); // takes the mark away
    QCOMPARE(stock(ItemKind::Rail), 2);
    session.undo();
    QCOMPARE(stock(ItemKind::Rail), 1);

    // Beyond the inventory: undoing gives back no more than there was.
    session.handleRectSelection(4, 0, 8, 0);
    QCOMPARE(stock(ItemKind::Rail), 0);
    session.undo();
    QCOMPARE(stock(ItemKind::Rail), 1);

    // An undo after counting again agrees with the new count.
    session.setInventoryCount(rail, 7);
    session.undo();
    QCOMPARE(stock(ItemKind::Rail), 10);
    session.redo();
    QCOMPARE(stock(ItemKind::Rail), 7);

    session.setInventoryCount(rail, -5);
    QCOMPARE(stock(ItemKind::Rail), 0);
    QCOMPARE(stock(ItemKind::Handcar), 0);
}

void TestPlannerSession::inventoryIsPartOfTheLayout()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("inventory.pktrack.json"));
    PlannerSession session;
    buildLine(session, 10);
    session.setBuildMode(true);
    session.setInventoryCount(static_cast<int>(ItemKind::Rail), 6);
    session.handleRectSelection(1, 0, 4, 0);
    QVERIFY(session.saveLayoutToPath(path));

    const auto rails = [](const PlannerSession& from) {
        return from.itemNeeds().first();
    };
    PlannerSession other;
    QSignalSpy changed(&other, &PlannerSession::inventoryChanged);
    QVERIFY(other.loadLayoutFromPath(path));
    QVERIFY(changed.count() > 0);
    QCOMPARE(rails(other).kind, ItemKind::Rail);
    QCOMPARE(rails(other).inInventory, 2);
    QCOMPARE(rails(other).missing(), 4);
    QVERIFY(!other.isDirty());

    // A map generated in its place starts from what was still in the inventory.
    GridModel model;
    QVERIFY(model.addItem(ItemKind::Rail, QPoint(0, 0), 0, 0));
    QVERIFY(other.installGridModel(model, TrackLayout{}, true));
    QCOMPARE(rails(other).inInventory, 2);
    // Another file brings its own.
    QVERIFY(other.loadTrackLayout(TrackLayout{kDefaultMsPerTile, Direction::North, Direction::North, model.items(), {}}));
    QCOMPARE(rails(other).inInventory, 0);
}

void TestPlannerSession::buildProgressIsResumedFromTheFile()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("half.pktrack.json"));
    {
        PlannerSession session;
        buildLine(session, 6);
        session.setBuildMode(true);
        session.handleRectSelection(0, 0, 2, 0);
        QVERIFY(session.saveLayoutToPath(path));
        QVERIFY(!session.isDirty());
        QVERIFY(session.isBuildMode());
    }
    PlannerSession session;
    QVERIFY(session.loadLayoutFromPath(path));
    QVERIFY(!session.isDirty());
    session.setBuildMode(true);
    QCOMPARE(session.builtInMap(), 4);
    session.showNextMissingItem();
    QCOMPARE(session.model().findItem(session.selectedItemIds().first())->anchor, QPoint(3, 0));

    // Another file starts out of build mode.
    QVERIFY(session.loadLayoutFromPath(path));
    QVERIFY(!session.isBuildMode());
}

void TestPlannerSession::nextMissingItemIsSelectedAndRevealed()
{
    PlannerSession session;
    buildLine(session, 3);
    session.addTopLayer();
    QVERIFY(session.model().addItem(ItemKind::Laser, QPoint(7, 7), 1, 0));
    session.setCurrentLayer(0);
    QSignalSpy revealed(&session, &PlannerSession::cellRevealed);
    session.showNextMissingItem();
    QCOMPARE(revealed.count(), 0); // only in build mode

    session.setBuildMode(true);
    session.handleRectSelection(0, 0, 1, 0);
    session.showNextMissingItem();
    QCOMPARE(revealed.takeLast().first().toPoint(), QPoint(2, 0));
    session.handleCellClicked(2, 0, 0);
    QVERIFY(!session.hasSelection());

    // The layer is complete, so it goes on in the one above.
    session.showNextMissingItem();
    QCOMPARE(session.currentLayer(), 1);
    QCOMPARE(session.itemsInLayer(), 1);
    QCOMPARE(revealed.takeLast().first().toPoint(), QPoint(7, 7));
    session.handleCellClicked(7, 7, 0);
    QCOMPARE(session.builtInMap(), session.itemsInMap());
    revealed.clear();
    session.showNextMissingItem();
    QCOMPARE(revealed.count(), 0);
}

void TestPlannerSession::undoIsBlockedWhilePlayingAndStopsAPausedCart()
{
    PlannerSession session;
    buildLine(session, 10);
    session.handleCellClicked(QPoint(3, 3), ItemKind::BooBox, Qt::NoModifier);
    const QString edited = snapshot(session);

    session.play();
    session.undo();
    QCOMPARE(snapshot(session), edited);
    QVERIFY(session.isPlaying());

    session.pause();
    session.undo();
    QVERIFY(snapshot(session) != edited);
    QVERIFY(!session.isPaused());
    QVERIFY(!session.simulationCart().has_value());
}

void TestPlannerSession::rotatingTheHandcarChangesTheInitialDirection()
{
    PlannerSession session;
    buildLine(session, 5);
    session.model().setDirty(false);
    const int cartId = session.model().items().last().id;
    session.model().setBuilt({cartId}, true);
    session.setSelectedItem(cartId);
    QCOMPARE(session.renderState().initialDirection, Direction::East);

    QSignalSpy changed(&session, &PlannerSession::initialDirectionChanged);
    for (Direction expected : {Direction::South, Direction::West, Direction::North, Direction::East}) {
        session.rotateSelected();
        QCOMPARE(session.initialDirectionEnum(), expected);
        QCOMPARE(session.renderState().initialDirection, expected);
        // Only the rail to the east can be reached.
        QCOMPARE(session.canPlay(), expected == Direction::East);
    }
    QCOMPARE(changed.count(), 4);
    QVERIFY(session.isDirty());
    // A setting, like when it is chosen from the list.
    QVERIFY(!session.canUndo());
    QVERIFY(session.model().findItem(cartId)->built);

    session.play();
    session.rotateSelected();
    QCOMPARE(session.initialDirectionEnum(), Direction::East);
    session.stop();
    session.setBuildMode(true);
    session.setSelectedItem(cartId);
    session.rotateSelected();
    QCOMPARE(session.initialDirectionEnum(), Direction::East);
}

void TestPlannerSession::cartDirectionFollowsTheTrack()
{
    // East, then south, up to a dead end.
    PlannerSession session;
    buildLine(session, 3);
    QVERIFY(session.model().addItem(ItemKind::Rail, QPoint(2, 1), 0, 0));
    QVERIFY(session.model().addItem(ItemKind::Rail, QPoint(2, 2), 0, 0));
    session.setMsPerTile(20);

    QHash<QPoint, Direction> seen;
    connect(&session, &PlannerSession::cartMoved, this, [&](int x, int y, int) {
        seen.insert(QPoint(x, y), session.renderState().simulationCartDirection);
    });
    session.play();
    QCOMPARE(session.simulationCartDirection(), Direction::East);
    QTRY_VERIFY(!session.isPlaying());
    // A slow machine can skip tiles, so only what was seen is checked.
    const QHash<QPoint, Direction> expected = {
        {QPoint(1, 0), Direction::East},
        {QPoint(2, 0), Direction::South}, // already points around the curve
        {QPoint(2, 1), Direction::South},
        {QPoint(2, 2), Direction::South}, // nowhere to go: keeps the last one
    };
    QVERIFY(!seen.isEmpty());
    for (auto it = seen.cbegin(); it != seen.cend(); ++it) {
        QVERIFY(expected.contains(it.key()));
        QCOMPARE(it.value(), expected.value(it.key()));
    }
    QCOMPARE(session.simulationCartDirection(), Direction::East); // back at the start

    for (auto it = expected.cbegin(); it != expected.cend(); ++it) {
        const QPoint cell = it.key();
        const QPoint from = cell.y() == 0 ? cell - QPoint(1, 0) : cell - QPoint(0, 1);
        QCOMPARE(LayoutSimulation::cartDirection(session.model(), {cell, 0}, LayerCell{from, 0}, Direction::North), it.value());
    }
}

QTEST_GUILESS_MAIN(TestPlannerSession)
#include "tst_planner_session.moc"
