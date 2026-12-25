// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MainWindow.h"
#include "Translations.h"

#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    installTranslations(app);
    MainWindow window;
    window.show();

    const QStringList arguments = QApplication::arguments();
    if (arguments.size() > 1) {
        QString error;
        if (!window.loadLayoutFromPath(arguments.at(1), &error)) {
            QMessageBox::warning(&window, MainWindow::tr("Open Failed"), error);
        }
    }

    return app.exec();
}
