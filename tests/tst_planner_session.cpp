#include "PlannerSession.h"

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

} // namespace

class TestPlannerSession : public QObject {
    Q_OBJECT

private slots:
    void playbackSignalsExposeTheNewState();
    void editingIsBlockedWhilePlaying();
    void pausedCartFollowsAddedBottomLayer();
    void savedSettingsMarkTheLayoutAsModified();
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

QTEST_GUILESS_MAIN(TestPlannerSession)
#include "tst_planner_session.moc"
