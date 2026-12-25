// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "WebFileBridge.h"

#include "MidiImportController.h"
#include "PlannerSession.h"
#include "web/WebFiles.h"

#include <QtCore/QUrl>

WebFileBridge::WebFileBridge(PlannerSession* session, MidiImportController* midiImport, QObject* parent)
    : QObject(parent)
    , m_session(session)
    , m_midiImport(midiImport)
{
}

void WebFileBridge::openLayout()
{
    WebFiles::open(QStringLiteral("JSON (*.json)"), [this](const QString& path) {
        m_session->loadLayoutFromPath(path);
    });
}

void WebFileBridge::saveLayout()
{
    const QString path = WebFiles::temporaryPath(QStringLiteral("track.pktrack.json"));
    if (m_session->saveLayoutToPath(path)) {
        WebFiles::download(path);
    }
}

void WebFileBridge::openMidi()
{
    WebFiles::open(QStringLiteral("MIDI (*.mid *.midi)"), [this](const QString& path) {
        if (m_midiImport->loadMidiUrl(QUrl::fromLocalFile(path))) {
            emit midiLoaded();
        }
    });
}
