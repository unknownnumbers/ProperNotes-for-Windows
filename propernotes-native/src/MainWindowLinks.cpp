// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"
#include "DocumentSession.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QUrl>

namespace propernotes {

void MainWindow::requestLinkMenu(int page, const QPointF& pdfPoint, const QPoint& globalPos)
{
    const auto request = ++m_linkRequest;
    if (!m_workerContext || !m_preferences.canvas.showAnnotations || page < 0 || page >= m_pageCount || m_fileBusy || m_closingAll) return;
    const auto session = m_session;
    const auto generation = m_documentGeneration;
    const auto revision = m_structureRevision;
    const auto tool = m_toolSerial;
    const QPointer<MainWindow> window(this);
    QMetaObject::invokeMethod(m_workerContext, [=] {
        if (!window || !session->document) return;
        std::optional<PdfLink> link;
        try {
            link = session->document->linkAt(page, pdfPoint);
        } catch (...) {
            return;
        }
        if (!link || !window) return;
        QMetaObject::invokeMethod(window.data(), [=] {
            if (!window || window->m_session != session || window->m_documentGeneration != generation ||
                window->m_structureRevision != revision || window->m_linkRequest != request ||
                window->m_toolSerial != tool || window->m_fileBusy || window->m_closingAll ||
                !window->isActiveWindow() || window->m_view->hasActiveGesture() ||
                QApplication::activeModalWidget() || QApplication::activePopupWidget()) return;
            window->showLinkMenu(page, *link, globalPos);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void MainWindow::showLinkMenu(int page, const PdfLink& link, const QPoint& globalPos)
{
    const auto generation = m_documentGeneration;
    const auto revision = m_structureRevision;
    const bool internal = link.page >= 0 && link.page < m_pageCount;
    const bool web = isValidWebLink(link.uri);
    QMenu menu(this);
    menu.setToolTipsVisible(true);
    const QString target = internal ? QStringLiteral("本文第 %1 页").arg(link.page + 1) : link.uri;
    if (!target.isEmpty()) {
        QString label = menu.fontMetrics().elidedText(target.simplified(), Qt::ElideMiddle, 360);
        menu.addSection(label.replace('&', QStringLiteral("&&")));
    }
    auto* jump = menu.addAction(internal ? QStringLiteral("跳转到第 %1 页").arg(link.page + 1)
                                         : QStringLiteral("打开网页"));
    jump->setEnabled(internal || web);
    if (web) jump->setToolTip(link.uri.toHtmlEscaped());
    menu.addSeparator();
    auto* copyAddress = link.uri.isEmpty() ? nullptr : menu.addAction(QStringLiteral("复制链接地址"));
    auto* copyText = menu.addAction(QStringLiteral("复制显示文字"));
    menu.addSeparator();
    auto* edit = menu.addAction(QStringLiteral("修正链接…"));
    edit->setEnabled(link.editable && canEditStructure());
    auto* selected = menu.exec(globalPos);
    if (!selected || m_closingAll || m_fileBusy || generation != m_documentGeneration ||
        revision != m_structureRevision) return;
    if (selected == jump && internal) {
        // PDF links carry their own fit/XYZ instruction. A null XYZ zoom
        // retains the current scale regardless of the bookmark preference.
        auto zoom = m_preferences.bookmarkZoom;
        zoom.useDefault = false;
        zoom.includeFitPage = false;
        m_view->followOutline({0, {}, link.page, {}, link.destination}, zoom);
    } else if (selected == jump && web) {
        if (!QDesktopServices::openUrl(QUrl(link.uri, QUrl::StrictMode)))
            statusBar()->showMessage(QStringLiteral("未能打开默认浏览器，可复制链接地址。"), 5000);
    } else if (selected == copyAddress) {
        QApplication::clipboard()->setText(link.uri);
    } else if (selected == copyText) {
        copyLinkText(page, link);
    } else if (selected == edit && canEditStructure()) {
        editLinkTarget(page, link);
    }
}

void MainWindow::copyLinkText(int page, const PdfLink& link)
{
    const auto session = m_session;
    const auto generation = m_documentGeneration;
    const auto request = ++m_linkCopyRequest;
    const auto cached = m_view->cachedTextPage(page);
    const QPointer<MainWindow> window(this);
    QMetaObject::invokeMethod(m_workerContext, [=] {
        if (!window || !session->document) return;
        QString text;
        QString issue;
        try {
            const auto layer = cached ? cached : std::make_shared<const PdfTextPage>(session->document->extractTextPage(page));
            text = link.visibleText(*layer);
            if (text.isEmpty()) issue = layer->error.isEmpty() ? QStringLiteral("这个链接区域没有可复制的文字。") : layer->error;
            else if (layer->truncated) issue = QStringLiteral("已复制可读取的链接文字，本页文字层读取不完整。");
        } catch (...) {
            issue = QStringLiteral("无法读取这个链接的显示文字。");
        }
        if (!window) return;
        QMetaObject::invokeMethod(window.data(), [=] {
            if (!window || window->m_closingAll || session != window->m_session ||
                generation != window->m_documentGeneration || request != window->m_linkCopyRequest) return;
            if (!text.isEmpty()) QApplication::clipboard()->setText(text);
            window->statusBar()->showMessage(issue.isEmpty() ? QStringLiteral("已复制链接的显示文字。") : issue, 4000);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void MainWindow::editLinkTarget(int page, const PdfLink& link)
{
    const auto session = m_session;
    const auto generation = m_documentGeneration;
    const auto revision = m_structureRevision;
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("修正超链接"));
    auto* form = new QFormLayout(&dialog);
    auto* kind = new QComboBox(&dialog);
    kind->addItems({QStringLiteral("网页地址"), QStringLiteral("本文页码")});
    form->addRow(QStringLiteral("跳转到"), kind);
    auto* fields = new QStackedWidget(&dialog);
    auto* address = new QLineEdit(link.uri, fields);
    address->setPlaceholderText(QStringLiteral("https://example.com"));
    address->setAccessibleName(QStringLiteral("网页地址"));
    auto* targetPage = new QSpinBox(fields);
    targetPage->setAccessibleName(QStringLiteral("目标页码"));
    targetPage->setRange(1, m_pageCount);
    targetPage->setValue((link.page >= 0 ? link.page : page) + 1);
    fields->addWidget(address);
    fields->addWidget(targetPage);
    form->addRow(fields);
    auto* hint = new QLabel(&dialog);
    hint->setWordWrap(true);
    form->addRow(hint);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto* apply = buttons->button(QDialogButtonBox::Ok);
    apply->setText(QStringLiteral("应用"));
    form->addRow(buttons);
    const auto refresh = [&] {
        const bool toPage = kind->currentIndex() == 1;
        fields->setCurrentIndex(kind->currentIndex());
        const auto uri = address->text().trimmed();
        const bool valid = toPage || isValidWebLink(uri);
        apply->setEnabled(valid && (toPage ? targetPage->value() - 1 != link.page : uri != link.uri));
        hint->setText(toPage ? QStringLiteral("输入本文中的目标页码。")
                             : QStringLiteral("请输入完整的 http:// 或 https:// 网址。"));
    };
    connect(kind, &QComboBox::currentIndexChanged, &dialog, refresh);
    connect(address, &QLineEdit::textChanged, &dialog, refresh);
    connect(targetPage, &QSpinBox::valueChanged, &dialog, refresh);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    kind->setCurrentIndex(link.page >= 0 ? 1 : 0);
    refresh();
    dialog.resize(420, dialog.sizeHint().height());
    fields->currentWidget()->setFocus();
    if (dialog.exec() != QDialog::Accepted || !apply->isEnabled() || !canEditStructure() ||
        m_session != session || m_documentGeneration != generation || m_structureRevision != revision) return;
    const bool toPage = kind->currentIndex() == 1;
    const auto uri = toPage ? QString() : address->text().trimmed();
    const int destination = toPage ? targetPage->value() - 1 : -1;
    performStructureEdit({}, QStringLiteral("第 %1 页 · 修正超链接").arg(page + 1),
        [=](PdfDocument& document) { return document.setLinkTarget(page, link, uri, destination); });
}

} // namespace propernotes
