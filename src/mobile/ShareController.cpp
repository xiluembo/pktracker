// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShareController.h"

#include "PlannerSession.h"
#include "share/QrCode.h"

#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

ShareController::ShareController(PlannerSession* session, const QString& site, QObject* parent)
    : QObject(parent)
    , m_session(session)
    , m_site(site)
{
}

QString ShareController::link() const
{
    return m_link.url;
}

QString ShareController::note() const
{
    return shareLinkNote(m_link);
}

QImage ShareController::qrCode() const
{
    return m_qrCode;
}

bool ShareController::hasQrCode() const
{
    return !m_qrCode.isNull();
}

bool ShareController::hasProgress() const
{
    return m_hasProgress;
}

void ShareController::update(bool includeProgress)
{
    const TrackLayout layout = m_session->currentLayout();
    m_hasProgress = hasBuildProgress(layout);
    m_link = makeShareLink(m_site, includeProgress ? layout : withoutBuildProgress(layout));
    m_qrCode = makeQrCode(m_link);
    emit linkChanged();
}

void ShareController::copyLink() const
{
    QGuiApplication::clipboard()->setText(m_link.url);
}
