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

QTEST_GUILESS_MAIN(TestPlannerSession)
#include "tst_planner_session.moc"
