// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutDialogs.h"

#include "AboutInfo.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontMetrics>
#include <QtGui/QPixmap>
#include <QtGui/QScreen>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QVBoxLayout>

namespace {

constexpr int kAboutWidth = 580;

struct AboutDialogs {
    Q_DECLARE_TR_FUNCTIONS(AboutDialogs)
};

QDialog* createDialog(QWidget* parent, const QString& objectName, const QString& title)
{
    auto* dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(objectName);
    dialog->setWindowTitle(title);
    return dialog;
}

QDialogButtonBox* createCloseButton(QDialog* dialog)
{
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    return buttons;
}

QLabel* createLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

QLabel* createLinkLabel()
{
    auto* label = new QLabel;
    label->setTextFormat(Qt::RichText);
    label->setWordWrap(true);
    label->setOpenExternalLinks(true);
    label->setTextInteractionFlags(Qt::TextBrowserInteraction);
    return label;
}

QString sourceCodeLink(const QString& url)
{
    return AboutDialogs::tr("Source code: %1")
        .arg(QStringLiteral("<a href=\"%1\">%1</a>").arg(url.toHtmlEscaped()));
}

QPlainTextEdit* createLicenseView()
{
    auto* view = new QPlainTextEdit;
    view->setReadOnly(true);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    return view;
}

// The texts are wrapped at 80 columns.
int licenseViewWidth(const QPlainTextEdit* view)
{
    return view->fontMetrics().horizontalAdvance(QLatin1Char('m')) * 82
        + view->verticalScrollBar()->sizeHint().width();
}

// The browser window can be smaller than the dialog.
void openWithSize(QDialog* dialog, const QSize& size)
{
    dialog->resize(size.boundedTo(dialog->screen()->availableSize() * 0.9));
    dialog->open();
}

void showLicenseDialog(QWidget* parent)
{
    QDialog* dialog = createDialog(parent, QStringLiteral("licenseDialog"),
                                   AboutDialogs::tr("GNU General Public License"));
    auto* layout = new QVBoxLayout(dialog);
    QPlainTextEdit* view = createLicenseView();
    view->setPlainText(AboutInfo::licenseText(AboutInfo::licenseFile()));
    layout->addWidget(view);
    layout->addWidget(createCloseButton(dialog));
    openWithSize(dialog, QSize(licenseViewWidth(view) + 40, 520));
}

} // namespace

void showAboutDialog(QWidget* parent)
{
    QDialog* dialog = createDialog(parent, QStringLiteral("aboutDialog"),
                                   AboutDialogs::tr("About Railtune"));

    auto* icon = new QLabel;
    QPixmap pixmap(QStringLiteral(":/icons/railtune.png"));
    pixmap.setDevicePixelRatio(2);
    icon->setPixmap(pixmap);

    QLabel* title = createLabel(AboutInfo::name() + QLatin1Char(' ') + AboutInfo::version());
    QFont titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
    titleFont.setBold(true);
    title->setFont(titleFont);

    QLabel* source = createLinkLabel();
    source->setText(sourceCodeLink(AboutInfo::sourceUrl()));

    auto* text = new QVBoxLayout;
    text->setSpacing(12);
    text->addWidget(title);
    text->addWidget(createLabel(AboutInfo::description()));
    text->addWidget(createLabel(AboutInfo::copyright()));
    text->addWidget(createLabel(AboutInfo::licenseNotice()));
    text->addWidget(source);
    text->addWidget(createLabel(AboutInfo::disclaimer()));
    text->addStretch();

    auto* content = new QHBoxLayout;
    content->setSpacing(20);
    content->addWidget(icon, 0, Qt::AlignTop);
    content->addLayout(text, 1);

    QDialogButtonBox* buttons = createCloseButton(dialog);
    QPushButton* license = buttons->addButton(AboutDialogs::tr("License"), QDialogButtonBox::ActionRole);
    QObject::connect(license, &QPushButton::clicked, dialog, [dialog]() { showLicenseDialog(dialog); });
    QPushButton* thirdParty =
        buttons->addButton(AboutDialogs::tr("Third-Party Software"), QDialogButtonBox::ActionRole);
    QObject::connect(thirdParty, &QPushButton::clicked, dialog, [dialog]() { showThirdPartyDialog(dialog); });

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(20, 20, 20, 16);
    layout->setSpacing(16);
    layout->addLayout(content);
    layout->addWidget(buttons);
    // The size hint does not account for the wrapped lines.
    openWithSize(dialog, QSize(kAboutWidth, layout->totalHeightForWidth(kAboutWidth)));
}

void showThirdPartyDialog(QWidget* parent)
{
    QDialog* dialog = createDialog(parent, QStringLiteral("thirdPartyDialog"),
                                   AboutDialogs::tr("Third-Party Software"));
    const QList<ThirdPartyComponent> components = AboutInfo::components();

    auto* list = new QListWidget;
    for (const ThirdPartyComponent& component : components) {
        list->addItem(component.name);
    }
    list->setFixedWidth(list->sizeHintForColumn(0) + 4 * list->frameWidth() + 24);

    QLabel* details = createLabel(QString());
    QLabel* source = createLinkLabel();
    QPlainTextEdit* license = createLicenseView();
    QObject::connect(list, &QListWidget::currentRowChanged, dialog,
                     [components, details, source, license](int row) {
        if (row < 0) {
            return;
        }
        const ThirdPartyComponent& component = components.at(row);
        details->setText(QStringList{
            component.version.isEmpty() ? component.name
                                        : component.name + QLatin1Char(' ') + component.version,
            component.description,
            component.copyright,
            AboutDialogs::tr("License: %1").arg(component.license),
        }.join(QLatin1Char('\n')));
        source->setText(sourceCodeLink(component.url));
        license->setPlainText(AboutInfo::licenseText(component.licenseFile));
    });
    list->setCurrentRow(0);

    auto* right = new QVBoxLayout;
    right->addWidget(details);
    right->addWidget(source);
    right->addWidget(license, 1);
    auto* content = new QHBoxLayout;
    content->addWidget(list);
    content->addLayout(right, 1);

    auto* layout = new QVBoxLayout(dialog);
    layout->addWidget(createLabel(AboutDialogs::tr("Railtune is built with the software below.")));
    layout->addLayout(content, 1);
    layout->addWidget(createCloseButton(dialog));
    openWithSize(dialog, QSize(list->width() + licenseViewWidth(license) + 50, 560));
}
