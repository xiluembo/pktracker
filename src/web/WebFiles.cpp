// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "web/WebFiles.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>
#include <QtCore/QStringList>
#include <QtCore/QTimer>

#include <cstdlib>

#include <emscripten.h>

EM_JS_DEPS(pktracks_web_files, "$UTF8ToString,$stringToNewUTF8,$FS");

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

// A file input, on purpose. QFileDialog::getOpenFileContent() uses
// showOpenFilePicker() in Chromium and declares every filter as
// application/octet-stream, so the picker also offers the extensions the system
// gives that type (*.com, *.exe and *.bin on Windows). An input takes extensions
// alone.
EM_JS(void, pktracks_pick_file, (const char* accept), {
    const input = document.createElement("input");
    input.type = "file";
    input.accept = UTF8ToString(accept);
    input.style.display = "none";
    input.addEventListener("cancel", () => input.remove());
    input.addEventListener("change", async () => {
        input.remove();
        const file = input.files[0];
        if (!file) {
            return;
        }
        // An unreadable file becomes an empty one, which the loader reports.
        const content = await file.arrayBuffer().catch(() => new ArrayBuffer(0));
        const path = "/tmp/" + file.name;
        FS.writeFile(path, new Uint8Array(content));
        _pktracks_file_picked(stringToNewUTF8(path));
    });
    document.body.appendChild(input);
    input.click();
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

namespace {

std::function<void(const QString& path)> s_onOpened;

// "MIDI (*.mid *.midi);;All files (*)" -> ".mid,.midi". Only the last suffix is
// kept (*.pktrack.json -> .json), as not every system matches compound ones. The
// browsers add an "all files" choice themselves.
QString acceptedExtensions(const QString& nameFilter)
{
    static const QRegularExpression pattern(QStringLiteral("\\*[^\\s();]*(\\.\\w+)"));
    QStringList extensions;
    for (const QRegularExpressionMatch& match : pattern.globalMatch(nameFilter)) {
        extensions << match.captured(1);
    }
    extensions.removeDuplicates();
    return extensions.join(u',');
}

} // namespace

// Called by pktracks_pick_file(), which hands over the ownership of the string.
extern "C" EMSCRIPTEN_KEEPALIVE void pktracks_file_picked(char* utf8Path)
{
    const QString path = QString::fromUtf8(utf8Path);
    std::free(utf8Path);
    // Deferred: the loader may open a modal dialog, which must not happen inside
    // a browser callback.
    QTimer::singleShot(0, qApp, [onOpened = s_onOpened, path]() { onOpened(path); });
}

namespace WebFiles {

QString temporaryPath(const QString& fileName)
{
    // fileName() drops any directory part of a name chosen outside the app.
    return QStringLiteral("/tmp/") + QFileInfo(fileName).fileName();
}

void open(const QString& nameFilter, std::function<void(const QString& path)> onOpened)
{
    s_onOpened = std::move(onOpened);
    // Android's picker filters by MIME type, not by extension, and browsers do
    // not know the type of every extension. Show all files there; the loaders
    // report the ones they cannot read.
    const QString accept = pktracks_is_android() ? QString() : acceptedExtensions(nameFilter);
    pktracks_pick_file(accept.toUtf8().constData());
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
