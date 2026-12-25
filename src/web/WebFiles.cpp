// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "web/WebFiles.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>
#include <QtWidgets/QFileDialog>

#include <emscripten.h>

EM_JS_DEPS(pktracks_web_files, "$UTF8ToString");

// A plain download, on purpose. QFileDialog::saveFileContent() opens a "save
// as" picker in some browsers and does not report a cancelled one, so the app
// would consider an unsaved layout saved.
EM_JS(void, pktracks_download, (const char* name, const char* data, int size), {
    // slice() copies out of the shared heap, which Blob does not accept.
    const url = URL.createObjectURL(new Blob([HEAPU8.slice(data, data + size)]));
    const link = document.createElement("a");
    link.href = url;
    link.download = UTF8ToString(name);
    document.body.appendChild(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 60000);
});

EM_JS(void, pktracks_set_unsaved_changes, (int unsaved), {
    window.onbeforeunload = unsaved ? (event) => {
        event.preventDefault();
        event.returnValue = "";
    } : null;
});

// Tablets, and phones asked for the desktop site, hide "Android" and claim to be
// Linux. There the touch screen as the main pointer tells them from a computer.
EM_JS(int, pktracks_is_android, (), {
    const agent = navigator.userAgent;
    return /Android/.test(agent)
        || (/Linux/.test(agent) && window.matchMedia("(pointer: coarse)").matches) ? 1 : 0;
});

namespace WebFiles {

QString temporaryPath(const QString& fileName)
{
    // fileName() drops any directory part of a name chosen outside the app.
    return QStringLiteral("/tmp/") + QFileInfo(fileName).fileName();
}

void open(const QString& nameFilter, std::function<void(const QString& path)> onOpened)
{
    // Android's picker filters by MIME type, not by extension, and Qt declares
    // every filter as application/octet-stream. A .mid file (audio/midi) could
    // then not be selected, while files of unknown types could. Show all files
    // there; the loaders report the ones they cannot read.
    QFileDialog::getOpenFileContent(
        pktracks_is_android() ? QString() : nameFilter,
        [onOpened = std::move(onOpened)](const QString& fileName, const QByteArray& content) {
            if (fileName.isEmpty()) {
                return;
            }
            const QString path = temporaryPath(fileName);
            QFile file(path);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(content);
                file.close();
            }
            // Deferred: the loader may open a modal dialog, which must not
            // happen inside the browser's file-reading callback. A failed copy
            // is reported by the loader, which cannot open the file.
            QTimer::singleShot(0, qApp, [onOpened, path]() { onOpened(path); });
        });
}

bool download(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray content = file.readAll();
    pktracks_download(QFileInfo(path).fileName().toUtf8().constData(), content.constData(),
                      static_cast<int>(content.size()));
    return true;
}

void setUnsavedChanges(bool unsaved)
{
    pktracks_set_unsaved_changes(unsaved ? 1 : 0);
}

} // namespace WebFiles
