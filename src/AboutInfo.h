// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>

// Third-party software distributed with the app.
struct ThirdPartyComponent {
    Q_GADGET
    Q_PROPERTY(QString name MEMBER name CONSTANT)
    Q_PROPERTY(QString version MEMBER version CONSTANT)
    Q_PROPERTY(QString description MEMBER description CONSTANT)
    Q_PROPERTY(QString copyright MEMBER copyright CONSTANT)
    Q_PROPERTY(QString license MEMBER license CONSTANT)
    Q_PROPERTY(QString url MEMBER url CONSTANT)
    Q_PROPERTY(QString licenseFile MEMBER licenseFile CONSTANT)

public:
    QString name;
    QString version; // may be empty
    QString description;
    QString copyright;
    QString license; // SPDX expression
    QString url;     // where to get the source code
    QString licenseFile;
};

// What the about screens of both interfaces show. The license texts are
// embedded in the app.
class AboutInfo : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString description READ description CONSTANT)
    Q_PROPERTY(QString copyright READ copyright CONSTANT)
    Q_PROPERTY(QString licenseNotice READ licenseNotice CONSTANT)
    Q_PROPERTY(QString disclaimer READ disclaimer CONSTANT)
    Q_PROPERTY(QString sourceUrl READ sourceUrl CONSTANT)
    Q_PROPERTY(QString licenseFile READ licenseFile CONSTANT)
    Q_PROPERTY(QList<ThirdPartyComponent> components READ components CONSTANT)

public:
    using QObject::QObject;

    static QString name();
    static QString version();
    static QString description();
    static QString copyright();
    static QString licenseNotice();
    static QString disclaimer();
    static QString sourceUrl();
    static QString licenseFile();
    static QList<ThirdPartyComponent> components();

    // Verbatim text of a license file, wrapped at about 80 columns.
    static QString licenseText(const QString& licenseFile);
    // The same text split into paragraphs without their line breaks, for
    // screens too narrow for 80 columns.
    Q_INVOKABLE static QStringList licenseParagraphs(const QString& licenseFile);
};
