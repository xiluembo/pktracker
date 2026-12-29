// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "share/ShareDialog.h"

#include "QrCodePainter.h"
#include "ShareLink.h"
#include "share/QrCode.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QPainter>
#include <QtGui/QScreen>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kDialogWidth = 480;

struct ShareDialog {
    Q_DECLARE_TR_FUNCTIONS(ShareDialog)
};

class QrCodeWidget : public QWidget {
public:
    using QWidget::QWidget;

    void setCode(const QImage& code)
    {
        m_code = code;
        // Large codes need room to be told apart by a camera, as far as the
        // browser window allows.
        const QSize available = screen()->availableSize() - QSize(60, 330);
        const int side = std::min(std::max(260, 3 * code.width()),
                                  std::max(200, std::min(available.width(), available.height())));
        setMinimumWidth(side);
        setFixedHeight(side);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        paintQrCode(painter, rect(), m_code, devicePixelRatioF());
    }

private:
    QImage m_code;
};

QLabel* createLabel(const QString& text = {})
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}

} // namespace

void showShareDialog(QWidget* parent, const QString& site, const TrackLayout& layout)
{
    auto* dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(QStringLiteral("shareDialog"));
    dialog->setWindowTitle(ShareDialog::tr("Share Map"));

    auto* linkEdit = new QLineEdit;
    linkEdit->setReadOnly(true);
    linkEdit->setAccessibleName(ShareDialog::tr("Link"));
    auto* copyButton = new QPushButton(ShareDialog::tr("Copy Link"));
    copyButton->setObjectName(QStringLiteral("copyLinkButton"));
    copyButton->setDefault(true);
    auto* linkRow = new QHBoxLayout;
    linkRow->addWidget(linkEdit, 1);
    linkRow->addWidget(copyButton);

    QLabel* linkNote = createLabel();
    linkNote->setObjectName(QStringLiteral("linkNote"));
    auto* code = new QrCodeWidget;
    code->setObjectName(QStringLiteral("qrCode"));
    code->setAccessibleName(ShareDialog::tr("QR code of the link"));
    QLabel* codeNote = createLabel();
    codeNote->setObjectName(QStringLiteral("codeNote"));
    auto* progressCheck = new QCheckBox(ShareDialog::tr("Include my marks and inventory"));

    auto* content = new QVBoxLayout(dialog);
    const auto update = [=]() {
        const ShareLink link =
            makeShareLink(site, progressCheck->isChecked() ? layout : withoutBuildProgress(layout));
        linkEdit->setText(link.url);
        linkEdit->setCursorPosition(0);
        copyButton->setText(ShareDialog::tr("Copy Link"));
        copyButton->setEnabled(!link.url.isEmpty());
        linkNote->setText(shareLinkNote(link));
        linkNote->setVisible(!linkNote->text().isEmpty());

        const QImage image = makeQrCode(link);
        code->setCode(image);
        code->setVisible(!image.isNull());
        codeNote->setText(image.isNull() ? ShareDialog::tr("This map is too large for a QR code.")
                                         : ShareDialog::tr("Point the camera of a phone or tablet at the code to open the map there."));
        codeNote->setVisible(!link.url.isEmpty());

        // The size hint does not account for the wrapped lines.
        content->activate();
        const int width = std::max(kDialogWidth, content->totalMinimumSize().width());
        dialog->resize(QSize(width, content->totalHeightForWidth(width))
                           .boundedTo(dialog->screen()->availableSize()));
    };
    QObject::connect(progressCheck, &QCheckBox::toggled, dialog, update);
    QObject::connect(copyButton, &QPushButton::clicked, dialog, [linkEdit, copyButton]() {
        QGuiApplication::clipboard()->setText(linkEdit->text());
        copyButton->setText(ShareDialog::tr("Copied"));
    });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

    content->addWidget(createLabel(ShareDialog::tr(
        "Whoever has the link can open a copy of the map in the browser. Later changes are not included.")));
    content->addLayout(linkRow);
    content->addWidget(linkNote);
    content->addWidget(progressCheck);
    progressCheck->setVisible(hasBuildProgress(layout));
    content->addWidget(code);
    content->addWidget(codeNote);
    content->addWidget(buttons);

    update();
    dialog->open();
}
