// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AppConstants.h"
#include "GridCanvasItem.h"
#include "PlannerSession.h"

#include <QtTest/QtTest>

namespace {

constexpr qreal kViewW = 400.0;
constexpr qreal kViewH = 600.0;

// Where the center of a cell appears in the view.
QPointF viewPos(const GridCanvasItem& canvas, const PlannerSession& session, const QPoint& cell)
{
    const QPointF content = (QPointF(cell - session.visibleBounds().topLeft()) + QPointF(0.5, 0.5)) * kCellSize;
    return content * canvas.contentScale() - QPointF(canvas.contentX(), canvas.contentY());
}

bool close(const QPointF& a, const QPointF& b)
{
    return (a - b).manhattanLength() < 0.01;
}

} // namespace

class TestGridCanvasItem : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void zoomKeepsThePointUnderTheFingers();
    void panningCannotLoseTheMap();
    void theMapStaysStillWhenEditsMoveItsBounds();
    void tapsOutsideTheBoundsHitTheCellUnderTheFinger();
    void fitShowsTheWholeTrackBesideTheControls();
    void loadingALayoutFitsIt();
    void draggingAnItemUndoesAsOneStep();
    void draggingPastTheEdgeDoesNotRunAway();
    void rulersStayClearOfTheMapInBuildMode();
    void nextMissingItemComesIntoView();
    void buildModeDoesNotChangeExportedImages();

private:
    PlannerSession* m_session = nullptr;
    GridCanvasItem* m_canvas = nullptr;
};

void TestGridCanvasItem::init()
{
    m_session = new PlannerSession;
    m_canvas = new GridCanvasItem;
    m_canvas->setSession(m_session);
    m_canvas->setSize(QSizeF(kViewW, kViewH));
}

void TestGridCanvasItem::cleanup()
{
    delete m_canvas;
    delete m_session;
}

void TestGridCanvasItem::zoomKeepsThePointUnderTheFingers()
{
    const QPointF fingers(250, 330);
    const QPointF before = m_canvas->mapToContent(fingers.x(), fingers.y());
    for (qreal scale : {1.5, 3.0, 0.9}) {
        m_canvas->zoomAt(fingers.x(), fingers.y(), scale);
        QCOMPARE(m_canvas->contentScale(), scale);
        QVERIFY(close(m_canvas->mapToContent(fingers.x(), fingers.y()), before));
    }
    m_canvas->zoomAt(0, 0, 100.0);
    QCOMPARE(m_canvas->contentScale(), 4.0);
    m_canvas->zoomAt(0, 0, 0.0001);
    QCOMPARE(m_canvas->contentScale(), 0.2);
}

void TestGridCanvasItem::panningCannotLoseTheMap()
{
    const QRectF map(0, 0, m_canvas->contentWidth(), m_canvas->contentHeight());
    for (const QPointF& pan : {QPointF(1e5, 1e5), QPointF(-1e5, -1e5), QPointF(1e5, -1e5)}) {
        m_canvas->panBy(pan.x(), pan.y());
        QVERIFY(map.contains(m_canvas->mapToContent(kViewW / 2, kViewH / 2)));
    }
}

void TestGridCanvasItem::theMapStaysStillWhenEditsMoveItsBounds()
{
    m_session->setSelectedTool(ItemKind::Rail);
    const QPoint first(0, 0);
    const QPointF tap = viewPos(*m_canvas, *m_session, first);
    m_canvas->tapAt(tap.x(), tap.y());
    QCOMPARE(m_session->model().items().size(), 1);

    const QPoint origin = m_session->visibleBounds().topLeft();
    const QPoint far(-9, -14);
    const QPointF farTap = viewPos(*m_canvas, *m_session, far);
    m_canvas->tapAt(farTap.x(), farTap.y());
    QCOMPARE(m_session->model().items().last().anchor, far);
    QVERIFY(m_session->visibleBounds().topLeft() != origin);
    QVERIFY(close(viewPos(*m_canvas, *m_session, first), tap));

    m_session->undo();
    QVERIFY(close(viewPos(*m_canvas, *m_session, first), tap));
}

void TestGridCanvasItem::tapsOutsideTheBoundsHitTheCellUnderTheFinger()
{
    m_session->setSelectedTool(ItemKind::Rail);
    const QPoint outside = m_session->visibleBounds().topLeft() - QPoint(1, 2);
    const QPointF tap = viewPos(*m_canvas, *m_session, outside);
    m_canvas->tapAt(tap.x(), tap.y());
    QCOMPARE(m_session->model().items().last().anchor, outside);
}

void TestGridCanvasItem::fitShowsTheWholeTrackBesideTheControls()
{
    m_canvas->setProperty("rightInset", 70.0);
    m_canvas->setProperty("bottomInset", 90.0);
    m_session->setSelectedTool(ItemKind::Rail);
    const QVector<QPoint> corners = {{-7, 3}, {15, 3}, {4, -8}, {4, 19}};
    for (const QPoint& cell : corners) {
        m_session->handleCellClicked(cell.x(), cell.y(), 0);
    }
    QCOMPARE(m_session->model().items().size(), 4);
    m_canvas->fitToView();
    for (const QPoint& cell : corners) {
        QVERIFY(QRectF(0, 0, kViewW - 70.0, kViewH - 90.0).contains(viewPos(*m_canvas, *m_session, cell)));
    }
}

void TestGridCanvasItem::loadingALayoutFitsIt()
{
    m_canvas->panBy(500, 500);
    TrackLayout layout;
    layout.items = {Item{1, ItemKind::Rail, QPoint(40, 40), 0, 0}, Item{2, ItemKind::Rail, QPoint(41, 40), 0, 0}};
    QString error;
    QVERIFY2(m_session->loadTrackLayout(layout, &error), qPrintable(error));
    const QPointF middle = (viewPos(*m_canvas, *m_session, {40, 40}) + viewPos(*m_canvas, *m_session, {41, 40})) / 2.0;
    QVERIFY(close(middle, QPointF(kViewW / 2, kViewH / 2)));
}

void TestGridCanvasItem::draggingAnItemUndoesAsOneStep()
{
    m_session->handleCellClicked(QPoint(0, 0), ItemKind::BooBox, Qt::NoModifier);
    const QPointF from = viewPos(*m_canvas, *m_session, {0, 0});
    QVERIFY(m_canvas->beginDragAt(from.x(), from.y()));
    for (int step = 1; step <= 4; ++step) {
        m_canvas->dragTo(from.x() + step * kCellSize * m_canvas->contentScale(), from.y());
    }
    m_canvas->endDrag();
    QCOMPARE(m_session->model().items().first().anchor, QPoint(4, 0));
    m_session->undo();
    QCOMPARE(m_session->model().items().first().anchor, QPoint(0, 0));
}

void TestGridCanvasItem::draggingPastTheEdgeDoesNotRunAway()
{
    m_session->handleCellClicked(QPoint(0, 0), ItemKind::Rail, Qt::NoModifier);
    m_session->handleCellClicked(QPoint(20, 0), ItemKind::Rail, Qt::NoModifier);
    const QPointF from = viewPos(*m_canvas, *m_session, {0, 0});
    const QPointF oneLeft = from - QPointF(kCellSize * m_canvas->contentScale(), 0);
    QVERIFY(m_canvas->beginDragAt(from.x(), from.y()));
    // The finger stays one cell to the left, only trembling.
    for (int move = 0; move < 6; ++move) {
        m_canvas->dragTo(oneLeft.x() + move % 2, oneLeft.y());
    }
    m_canvas->endDrag();
    QCOMPARE(m_session->model().items().first().anchor, QPoint(-1, 0));
}

void TestGridCanvasItem::rulersStayClearOfTheMapInBuildMode()
{
    for (int x = 0; x < 30; ++x) {
        QVERIFY(m_session->model().addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    QCOMPARE(m_canvas->topInset(), 0.0);
    QCOMPARE(m_canvas->leftInset(), 0.0);
    m_session->setBuildMode(true);
    QVERIFY(m_canvas->topInset() > 0.0);
    const QPointF first = viewPos(*m_canvas, *m_session, {0, 0});
    QVERIFY(first.x() > m_canvas->leftInset());
    QVERIFY(viewPos(*m_canvas, *m_session, {29, 0}).x() < kViewW);

    // Drags move the map, never an item.
    QVERIFY(!m_canvas->beginDragAt(first.x(), first.y()));
    m_canvas->tapAt(first.x(), first.y());
    QCOMPARE(m_session->builtInMap(), 1);

    // A cell under a ruler cannot be seen, so it cannot be marked by accident.
    m_canvas->panBy(5 - first.x(), 0);
    m_canvas->tapAt(5, first.y());
    QCOMPARE(m_session->builtInMap(), 1);
}

void TestGridCanvasItem::nextMissingItemComesIntoView()
{
    for (int x = 0; x < 300; ++x) {
        QVERIFY(m_session->model().addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    m_session->setBuildMode(true);
    m_canvas->fitToView();
    QVERIFY(m_canvas->contentScale() < 0.6);
    m_session->handleRectSelection(0, 0, 250, 0);
    m_session->showNextMissingItem();
    QCOMPARE(m_canvas->contentScale(), 1.0);
    const QPointF next = viewPos(*m_canvas, *m_session, {251, 0});
    QVERIFY(QRectF(m_canvas->leftInset(), m_canvas->topInset(), kViewW - 100, kViewH - 100).contains(next));
}

void TestGridCanvasItem::buildModeDoesNotChangeExportedImages()
{
    for (int x = 0; x < 6; ++x) {
        QVERIFY(m_session->model().addItem(ItemKind::Rail, QPoint(x, 0), 0, 0));
    }
    const QImage before = m_session->renderLayerImage(0);
    m_session->setBuildMode(true);
    m_session->handleRectSelection(0, 0, 3, 0);
    QCOMPARE(m_session->renderLayerImage(0), before);
}

QTEST_MAIN(TestGridCanvasItem)
#include "tst_grid_canvas_item.moc"
