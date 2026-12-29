// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ShareLink.h"

#include <QtCore/QObject>
#include <QtGui/QImage>

class PlannerSession;

// A link and a QR code that open the current map in the browser.
class ShareController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString link READ link NOTIFY linkChanged)
    Q_PROPERTY(QString note READ note NOTIFY linkChanged)
    Q_PROPERTY(QImage qrCode READ qrCode NOTIFY linkChanged)
    Q_PROPERTY(bool hasQrCode READ hasQrCode NOTIFY linkChanged)
    Q_PROPERTY(bool hasProgress READ hasProgress NOTIFY linkChanged)

public:
    ShareController(PlannerSession* session, const QString& site, QObject* parent = nullptr);

    QString link() const;
    QString note() const;
    QImage qrCode() const;
    bool hasQrCode() const;
    bool hasProgress() const;

    Q_INVOKABLE void update(bool includeProgress);
    Q_INVOKABLE void copyLink() const;

signals:
    void linkChanged();

private:
    PlannerSession* m_session;
    QString m_site;
    ShareLink m_link;
    QImage m_qrCode;
    bool m_hasProgress = false;
};
