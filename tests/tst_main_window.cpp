// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MainWindow.h"

#include "AppConstants.h"

#include <QtGui/QAction>
#include <QtTest/QtTest>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QScrollArea>

class TestMainWindow : public QObject {
    Q_OBJECT

private slots:
    void closingAsksAboutUnsavedChanges();
    void draggingPastTheEdgeDoesNotRunAway();
    void helpMenuOpensTheAboutDialogs();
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

QTEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
