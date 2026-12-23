#include "MainWindow.h"

#include "AppConstants.h"

#include <QtTest/QtTest>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollArea>

class TestMainWindow : public QObject {
    Q_OBJECT

private slots:
    void closingAsksAboutUnsavedChanges();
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

QTEST_MAIN(TestMainWindow)
#include "tst_main_window.moc"
