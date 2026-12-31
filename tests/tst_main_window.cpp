// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MainWindow.h"

#include "AppConstants.h"
#include "MaterialsPanel.h"

#include <QtGui/QAction>
#include <QtTest/QtTest>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QToolButton>

class TestMainWindow : public QObject {
    Q_OBJECT

private slots:
    void closingAsksAboutUnsavedChanges();
    void draggingPastTheEdgeDoesNotRunAway();
    void undoAndRedoFromTheEditMenu();
    void draggingUndoesAsOneStep();
    void helpMenuOpensTheAboutDialogs();
    void buildModeMarksWithClicksAndAreas();
    void materialsPanelFollowsTheInventory();
    void rotatingTheHandcarTurnsItsArrow();
    void zoomKeepsThePointUnderThePointer();
    void editingFollowsTheZoom();
    void fittingShowsTheWholeTrack();
};

void TestMainWindow::closingAsksAboutUnsavedChanges()
{
    MainWindow window;
    window.show();

    // Place a rail so that the layout has unsaved changes.
    auto* palette = window.findChild<QListWidget*>();
    QVERIFY(palette);
    for (int row = 0; row < palette->count(); ++row) {
        if (palette->item(row)->data(Qt::UserRole).toInt() == static_cast<int>(ItemKind::Rail)) {
            palette->setCurrentRow(row);
        }
    }
    // GridCanvas has no Q_OBJECT, so findChild<GridCanvas*>() cannot single it out.
    QWidget* canvas = window.findChild<QScrollArea*>()->widget();
    QVERIFY(canvas);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(kCellSize / 2, kCellSize / 2));

    // Answers the modal question that close() opens.
    bool asked = false;
    const auto answer = [&asked](QMessageBox::StandardButton button) {
        QTimer::singleShot(0, qApp, [&asked, button]() {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                asked = true;
                box->button(button)->click();
            }
        });
    };

    answer(QMessageBox::Cancel);
    QVERIFY(!window.close());
    QVERIFY(asked);
    QVERIFY(window.isVisible());

    asked = false;
    answer(QMessageBox::Discard);
    QVERIFY(window.close());
    QVERIFY(asked);
    QVERIFY(!window.isVisible());
}

void TestMainWindow::draggingPastTheEdgeDoesNotRunAway()
{
    MainWindow window;
    window.resize(900, 700);
    window.show();

    TrackLayout layout;
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(20, 0), 0, 0}};
    QString error;
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));

    GridModel model;
    QVERIFY(buildGridModelFromLayout(layout, &model, &error));
    const QRect bounds = model.visibleBounds(0);
    QWidget* canvas = window.findChild<QScrollArea*>()->widget();
    const QSize sizeBefore = canvas->size();

    const auto send = [canvas](QEvent::Type type, const QPoint& pos) {
        const bool move = type == QEvent::MouseMove;
        const bool release = type == QEvent::MouseButtonRelease;
        QMouseEvent event(type, pos, canvas->mapToGlobal(pos),
                          move ? Qt::NoButton : Qt::LeftButton,
                          release ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &event);
    };
    const QPoint start((0 - bounds.left()) * kCellSize + kCellSize / 2,
                       (0 - bounds.top()) * kCellSize + kCellSize / 2);
    const QPoint oneLeft = start - QPoint(kCellSize, 0);

    send(QEvent::MouseButtonPress, start);
    for (int i = 0; i < 6; ++i) {
        send(QEvent::MouseMove, oneLeft + QPoint(i % 2, 0));
        QCOMPARE(canvas->size(), sizeBefore);
    }
    send(QEvent::MouseButtonRelease, oneLeft);

    // The rail moved one cell, so the map grew by exactly one column.
    QCOMPARE(canvas->size(), sizeBefore + QSize(kCellSize, 0));
}

void TestMainWindow::undoAndRedoFromTheEditMenu()
{
    MainWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    auto* undo = window.findChild<QAction*>(QStringLiteral("undoAction"));
    auto* redo = window.findChild<QAction*>(QStringLiteral("redoAction"));
    QVERIFY(undo && redo);
    QVERIFY(!undo->isEnabled());
    QVERIFY(!redo->isEnabled());

    auto* palette = window.findChild<QListWidget*>();
    int railRow = -1;
    for (int row = 0; row < palette->count(); ++row) {
        if (palette->item(row)->data(Qt::UserRole).toInt() == static_cast<int>(ItemKind::Rail)) {
            railRow = row;
        }
    }
    QVERIFY(railRow >= 0);
    // The palette shows how many of each item are on the map.
    const auto railLabel = [&]() { return palette->item(railRow)->text(); };
    const QString empty = railLabel();
    palette->setCurrentRow(railRow);
    QWidget* canvas = window.findChild<QScrollArea*>()->widget();
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(kCellSize / 2, kCellSize / 2));
    const QString placed = railLabel();
    QVERIFY(placed != empty);
    QVERIFY(undo->isEnabled());
    QVERIFY(!redo->isEnabled());

    QTest::keySequence(canvas, QKeySequence(QKeySequence::Undo));
    QCOMPARE(railLabel(), empty);
    QVERIFY(!undo->isEnabled());
    QVERIFY(redo->isEnabled());

    QTest::keySequence(canvas, QKeySequence(QKeySequence::Redo));
    QCOMPARE(railLabel(), placed);
    QVERIFY(undo->isEnabled());
    QVERIFY(!redo->isEnabled());

    undo->trigger(); // nothing left to save when the window closes
    QVERIFY(window.close());
}

void TestMainWindow::draggingUndoesAsOneStep()
{
    MainWindow window;
    window.resize(900, 700);
    window.show();

    TrackLayout layout;
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(20, 0), 0, 0}};
    QString error;
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));
    GridModel model;
    QVERIFY(buildGridModelFromLayout(layout, &model, &error));
    const QRect bounds = model.visibleBounds(0);

    auto* undo = window.findChild<QAction*>(QStringLiteral("undoAction"));
    auto* redo = window.findChild<QAction*>(QStringLiteral("redoAction"));
    QWidget* canvas = window.findChild<QScrollArea*>()->widget();
    const QSize sizeBefore = canvas->size();
    const QSize sizeAfter = sizeBefore + QSize(2 * kCellSize, 0);
    const QPoint start((0 - bounds.left()) * kCellSize + kCellSize / 2,
                       (0 - bounds.top()) * kCellSize + kCellSize / 2);

    const auto send = [canvas](QEvent::Type type, const QPoint& pos) {
        const bool move = type == QEvent::MouseMove;
        const bool release = type == QEvent::MouseButtonRelease;
        QMouseEvent event(type, pos, canvas->mapToGlobal(pos),
                          move ? Qt::NoButton : Qt::LeftButton,
                          release ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &event);
    };
    const auto dragTwoLeft = [&]() {
        send(QEvent::MouseButtonPress, start);
        send(QEvent::MouseMove, start - QPoint(kCellSize, 0));
        send(QEvent::MouseMove, start - QPoint(2 * kCellSize, 0));
    };

    dragTwoLeft();
    send(QEvent::MouseButtonRelease, start - QPoint(2 * kCellSize, 0));
    QCOMPARE(canvas->size(), sizeAfter);
    undo->trigger();
    QCOMPARE(canvas->size(), sizeBefore);
    QVERIFY(!undo->isEnabled());

    redo->trigger();
    QCOMPARE(canvas->size(), sizeAfter);
    undo->trigger();
    dragTwoLeft();

    // Undoing with the button still down cancels the whole drag.
    undo->trigger();
    QCOMPARE(canvas->size(), sizeBefore);
    QVERIFY(!undo->isEnabled());
    send(QEvent::MouseMove, start - QPoint(kCellSize, 0));
    send(QEvent::MouseButtonRelease, start - QPoint(kCellSize, 0));
    QCOMPARE(canvas->size(), sizeBefore);
    QVERIFY(!undo->isEnabled());

    // The bounds pinned during the drag did not come back with the undone
    // state: an item placed at the edge still makes the map grow.
    auto* palette = window.findChild<QListWidget*>();
    for (int row = 0; row < palette->count(); ++row) {
        if (palette->item(row)->data(Qt::UserRole).toInt() == static_cast<int>(ItemKind::Rail)) {
            palette->setCurrentRow(row);
        }
    }
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, QPoint(kCellSize / 2, start.y()));
    QVERIFY(undo->isEnabled());
    QVERIFY(canvas->width() > sizeBefore.width());
}

void TestMainWindow::helpMenuOpensTheAboutDialogs()
{
    MainWindow window;
    window.show();

    const auto open = [&window](const char* action, const char* dialog) {
        window.findChild<QAction*>(QLatin1String(action))->trigger();
        return window.findChild<QDialog*>(QLatin1String(dialog));
    };

    QPointer<QDialog> about = open("aboutAction", "aboutDialog");
    QVERIFY(about);
    QVERIFY(about->isVisible());
    about->close();
    QTRY_VERIFY(!about);

    QPointer<QDialog> thirdParty = open("thirdPartyAction", "thirdPartyDialog");
    QVERIFY(thirdParty);
    QVERIFY(thirdParty->isVisible());
    auto* list = thirdParty->findChild<QListWidget*>();
    auto* license = thirdParty->findChild<QPlainTextEdit*>();
    QVERIFY(list && list->count() > 0);
    QVERIFY(license);
    for (int row = 0; row < list->count(); ++row) {
        license->clear();
        list->setCurrentRow(-1);
        list->setCurrentRow(row);
        QVERIFY2(!license->toPlainText().isEmpty(), qPrintable(list->item(row)->text()));
    }
}

void TestMainWindow::buildModeMarksWithClicksAndAreas()
{
    MainWindow window;
    window.resize(900, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto* mode = window.findChild<QAction*>(QStringLiteral("buildModeAction"));
    auto* next = window.findChild<QAction*>(QStringLiteral("nextMissingAction"));
    auto* bar = window.findChild<QToolBar*>(QStringLiteral("buildBar"));
    auto* progress = window.findChild<QLabel*>(QStringLiteral("layerProgressLabel"));
    auto* undo = window.findChild<QAction*>(QStringLiteral("undoAction"));
    auto* palette = window.findChild<QListWidget*>();
    auto* scrollArea = window.findChild<QScrollArea*>();
    QWidget* canvas = scrollArea->widget();
    auto* materialsDock = window.findChild<QDockWidget*>(QStringLiteral("materialsDock"));
    auto* materialsAction = window.findChild<QAction*>(QStringLiteral("materialsAction"));
    QVERIFY(mode && next && bar && progress && undo && materialsDock && materialsAction);
    QVERIFY(!mode->isEnabled()); // nothing to build yet

    TrackLayout layout;
    for (int x = 0; x < 60; ++x) {
        layout.items.push_back(Item{0, ItemKind::Rail, QPoint(x, 0), 0, 0});
    }
    QString error;
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));
    GridModel model;
    QVERIFY(buildGridModelFromLayout(layout, &model, &error));
    const QRect bounds = model.visibleBounds(0);
    const auto at = [&](int x) {
        return QPoint((x - bounds.left()) * kCellSize + kCellSize / 2, (0 - bounds.top()) * kCellSize + kCellSize / 2);
    };
    const auto drag = [&](int from, int to) {
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, at(from));
        QMouseEvent move(QEvent::MouseMove, at(to), canvas->mapToGlobal(at(to)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &move);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, at(to));
    };

    palette->setCurrentRow(palette->count() - 1);
    QVERIFY(mode->isEnabled());
    QVERIFY(!bar->isVisible());
    const QSize mapSize = canvas->size();
    mode->trigger();
    QVERIFY(bar->isVisible());
    QVERIFY(materialsDock->isVisible());
    materialsAction->trigger();
    QVERIFY(!materialsDock->isVisible());
    QVERIFY(!palette->isVisible());
    QCOMPARE(palette->currentRow(), 0);

    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, at(1));
    QVERIFY2(progress->text().contains(QStringLiteral("1 of 60")), qPrintable(progress->text()));
    drag(2, 5); // from an item, which does not move
    QVERIFY2(progress->text().contains(QStringLiteral("5 of 60")), qPrintable(progress->text()));
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::ShiftModifier, at(9));
    QVERIFY2(progress->text().contains(QStringLiteral("9 of 60")), qPrintable(progress->text()));
    QCOMPARE(canvas->size(), mapSize);
    undo->trigger();
    QVERIFY2(progress->text().contains(QStringLiteral("5 of 60")), qPrintable(progress->text()));

    // The next missing item is scrolled into sight.
    drag(0, 50);
    scrollArea->horizontalScrollBar()->setValue(0);
    next->trigger();
    QVERIFY(scrollArea->viewport()->rect().contains(canvas->mapTo(scrollArea->viewport(), at(51))));

    mode->trigger();
    QVERIFY(!bar->isVisible());
    QVERIFY(palette->isVisible());
    while (undo->isEnabled()) {
        undo->trigger();
    }
    QVERIFY(window.close());
}

void TestMainWindow::materialsPanelFollowsTheInventory()
{
    PlannerSession session;
    MaterialsPanel panel(&session);
    auto* table = panel.findChild<QTableWidget*>(QStringLiteral("inventoryTable"));
    auto* materials = panel.findChild<QListWidget*>(QStringLiteral("materialsList"));
    auto* note = panel.findChild<QLabel*>(QStringLiteral("materialsNote"));
    auto* print = panel.findChild<QRadioButton*>(QStringLiteral("printButton"));
    QVERIFY(table && materials && note && print);

    TrackLayout layout;
    for (int x = 0; x < 12; ++x) {
        layout.items.push_back(Item{0, ItemKind::Rail, QPoint(x, 0), 0, 0});
    }
    layout.items.push_back(Item{0, ItemKind::BooBox, QPoint(0, 3), 0, 0});
    QVERIFY(session.loadTrackLayout(layout));
    session.setBuildMode(true);
    QCOMPARE(table->rowCount(), 2); // the box, then the rails
    const auto lines = [&]() {
        QStringList texts;
        for (int row = 0; row < materials->count(); ++row) {
            texts.push_back(materials->item(row)->text());
        }
        return texts;
    };
    QCOMPARE(lines(), (QStringList{QStringLiteral("2 × Iron ingot"), QStringLiteral("2 × Stone")}));
    QVERIFY2(note->text().contains(QStringLiteral("Find or print 1")), qPrintable(note->text()));

    auto* spin = qobject_cast<QSpinBox*>(table->cellWidget(1, 2));
    QVERIFY(spin);
    spin->setValue(5);
    QCOMPARE(table->item(1, 3)->text(), QStringLiteral("7"));
    session.handleRectSelection(0, 0, 1, 0);
    QCOMPARE(table->cellWidget(1, 2), spin); // the field stays while the numbers change
    QCOMPARE(spin->value(), 3);
    QCOMPARE(table->item(1, 1)->text(), QStringLiteral("10"));
    QCOMPARE(table->item(1, 3)->text(), QStringLiteral("7"));

    print->setChecked(true);
    QCOMPARE(lines(), (QStringList{QStringLiteral("7 × Pokémetal"), QStringLiteral("5 × Rare Pokémetal")}));

    session.setInventoryCount(static_cast<int>(ItemKind::Rail), 10);
    session.setInventoryCount(static_cast<int>(ItemKind::BooBox), 1);
    QCOMPARE(materials->count(), 0);
    QCOMPARE(note->text(), QStringLiteral("Nothing is missing."));
}

void TestMainWindow::rotatingTheHandcarTurnsItsArrow()
{
    MainWindow window;
    window.resize(900, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    TrackLayout layout;
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(1, 0), 0, 0},
                    Item{0, ItemKind::Handcar, QPoint(0, 0), 0, 0}};
    QString error;
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));
    GridModel model;
    QVERIFY(buildGridModelFromLayout(layout, &model, &error));
    const QRect bounds = model.visibleBounds(0);
    const QRect cell((0 - bounds.left()) * kCellSize, (0 - bounds.top()) * kCellSize, kCellSize, kCellSize);

    QWidget* canvas = window.findChild<QScrollArea*>()->widget();
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, cell.center());
    auto* direction = window.findChild<QComboBox*>(); // the first one of the toolbar
    QVERIFY(direction);
    QCOMPARE(direction->currentIndex(), directionToRotation(Direction::North));
    const QImage north = canvas->grab(cell).toImage();

    QTest::keyClick(&window, Qt::Key_R);
    QCOMPARE(direction->currentIndex(), directionToRotation(Direction::East));
    const QImage east = canvas->grab(cell).toImage();
    QVERIFY(east != north);

    // The list has the same effect.
    direction->setCurrentIndex(directionToRotation(Direction::North));
    QCOMPARE(canvas->grab(cell).toImage(), north);
}

void TestMainWindow::zoomKeepsThePointUnderThePointer()
{
    MainWindow window;
    window.resize(900, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    TrackLayout layout;
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(60, 40), 0, 0}};
    QString error;
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));

    auto* scrollArea = window.findChild<QScrollArea*>();
    QWidget* viewport = scrollArea->viewport();
    QWidget* canvas = scrollArea->widget();
    auto* level = window.findChild<QToolButton*>(QStringLiteral("zoomLevelButton"));
    auto* zoomIn = window.findChild<QAction*>(QStringLiteral("zoomInAction"));
    auto* zoomOut = window.findChild<QAction*>(QStringLiteral("zoomOutAction"));
    QVERIFY(level && zoomIn && zoomOut);
    QCOMPARE(level->text(), QStringLiteral("100%"));

    const QSize fullSize = canvas->size();
    scrollArea->horizontalScrollBar()->setValue(900);
    scrollArea->verticalScrollBar()->setValue(700);
    const QPoint pointer(300, 200);
    const auto wheel = [&](int delta, Qt::KeyboardModifiers modifiers) {
        // To the viewport: only events of a real mouse go up from the canvas.
        QWheelEvent event(pointer, viewport->mapToGlobal(pointer), QPoint(), QPoint(0, delta), Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(viewport, &event);
    };
    // As a share of the map, which does not depend on the zoom.
    const auto under = [&]() {
        const QPointF pos = canvas->mapFrom(viewport, QPointF(pointer));
        return QPointF(pos.x() / canvas->width(), pos.y() / canvas->height()) * 1000;
    };
    const QPointF before = under();
    for (int delta : {120, 120, 240, -120, -600}) {
        wheel(delta, Qt::ControlModifier);
        const QPointF moved = under() - before;
        QVERIFY2(std::abs(moved.x()) < 1.5 && std::abs(moved.y()) < 1.5, qPrintable(QStringLiteral("%1, %2").arg(moved.x()).arg(moved.y())));
    }
    QVERIFY(canvas->width() < fullSize.width());

    // Without Ctrl, the wheel still scrolls.
    const QSize size = canvas->size();
    const int scrolled = scrollArea->verticalScrollBar()->value();
    wheel(-120, Qt::NoModifier);
    QCOMPARE(canvas->size(), size);
    QVERIFY(scrollArea->verticalScrollBar()->value() > scrolled);

    wheel(100000, Qt::ControlModifier);
    QCOMPARE(level->text(), QStringLiteral("400%"));
    QVERIFY(!zoomIn->isEnabled());
    wheel(-100000, Qt::ControlModifier);
    QCOMPARE(level->text(), QStringLiteral("20%"));
    QVERIFY(!zoomOut->isEnabled());

    level->click();
    QCOMPARE(level->text(), QStringLiteral("100%"));
    QCOMPARE(canvas->size(), fullSize);
    zoomIn->trigger();
    QCOMPARE(level->text(), QStringLiteral("125%"));
    zoomOut->trigger();
    zoomOut->trigger();
    QCOMPARE(level->text(), QStringLiteral("80%"));
}

void TestMainWindow::editingFollowsTheZoom()
{
    TrackLayout layout;
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(20, 0), 0, 0}};
    GridModel model;
    QString error;
    QVERIFY(buildGridModelFromLayout(layout, &model, &error));
    const QRect bounds = model.visibleBounds(0);

    for (int steps : {-3, 3}) {
        MainWindow window;
        window.resize(900, 700);
        window.show();
        QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));
        auto* undo = window.findChild<QAction*>(QStringLiteral("undoAction"));
        auto* zoom = window.findChild<QAction*>(steps < 0 ? QStringLiteral("zoomOutAction") : QStringLiteral("zoomInAction"));
        for (int i = 0; i < std::abs(steps); ++i) {
            zoom->trigger();
        }
        QWidget* canvas = window.findChild<QScrollArea*>()->widget();
        const qreal cellSize = qreal(canvas->width()) / bounds.width();
        QVERIFY(steps < 0 ? cellSize < kCellSize : cellSize > kCellSize);
        const auto at = [&](int x) {
            return QPointF((x - bounds.left() + 0.5) * cellSize, (0 - bounds.top() + 0.5) * cellSize).toPoint();
        };

        // The rail moves one column to the left, and the map grows by it.
        const int width = canvas->width();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, at(0));
        QMouseEvent move(QEvent::MouseMove, at(-1), canvas->mapToGlobal(at(-1)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &move);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, at(-1));
        QVERIFY(undo->isEnabled());
        QVERIFY(std::abs(canvas->width() - width - cellSize) <= 1.5);
        undo->trigger();
        QCOMPARE(canvas->width(), width);
        QVERIFY(window.close());
    }
}

void TestMainWindow::fittingShowsTheWholeTrack()
{
    MainWindow window;
    window.resize(900, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto* fit = window.findChild<QAction*>(QStringLiteral("zoomToFitAction"));
    auto* level = window.findChild<QToolButton*>(QStringLiteral("zoomLevelButton"));
    QVERIFY(fit && level);
    fit->trigger();
    QCOMPARE(level->text(), QStringLiteral("100%")); // nothing to fit

    TrackLayout layout;
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(50, 30), 0, 0}};
    GridModel model;
    QString error;
    QVERIFY(buildGridModelFromLayout(layout, &model, &error));
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));
    fit->trigger();

    auto* scrollArea = window.findChild<QScrollArea*>();
    QWidget* canvas = scrollArea->widget();
    const QRect bounds = model.visibleBounds(0);
    const qreal cellSize = qreal(canvas->width()) / bounds.width();
    const QRect track(((QPointF(0, 0) - bounds.topLeft()) * cellSize).toPoint(), (QSizeF(51, 31) * cellSize).toSize());
    QVERIFY(scrollArea->viewport()->rect().contains(track.translated(canvas->pos())));

    // Too long to fit: starts at the handcar.
    layout.items = {Item{0, ItemKind::Rail, QPoint(0, 0), 0, 0},
                    Item{0, ItemKind::Rail, QPoint(400, 0), 0, 0},
                    Item{0, ItemKind::Handcar, QPoint(400, 0), 0, 0}};
    QVERIFY2(window.loadTrackLayout(layout, &error), qPrintable(error));
    fit->trigger();
    QCOMPARE(level->text(), QStringLiteral("20%"));
    QCOMPARE(scrollArea->horizontalScrollBar()->value(), scrollArea->horizontalScrollBar()->maximum());
}

QTEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
