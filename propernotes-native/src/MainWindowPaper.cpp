// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"

#include "AnnotationListPane.h"
#include "DocumentSession.h"
#include "MainWindowState.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QMetaObject>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>

#include <exception>
#include <utility>

namespace propernotes {
namespace {

QIcon paperSample(PaperStyle style, qreal density)
{
    const QSize size(34, 26);
    QPixmap image(size * density);
    image.setDevicePixelRatio(density);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.fillRect(QRect(0, 0, size.width(), size.height()), Qt::white);
    painter.setPen(QColor(212, 221, 232));
    if (style == PaperStyle::Ruled || style == PaperStyle::RuledMargin || style == PaperStyle::Grid)
        for (int y = 5; y < 25; y += 5) painter.drawLine(1, y, 32, y);
    if (style == PaperStyle::Vertical || style == PaperStyle::Grid)
        for (int x = 5; x < 33; x += 5) painter.drawLine(x, 1, x, 24);
    if (style == PaperStyle::Dots) {
        painter.setPen(QColor(153, 173, 196));
        for (int y = 5; y < 25; y += 5)
            for (int x = 5; x < 33; x += 5) painter.drawPoint(x, y);
    }
    if (style == PaperStyle::RuledMargin) {
        painter.setPen(QColor(224, 170, 174));
        painter.drawLine(8, 1, 8, 24);
    }
    painter.setPen(QColor(151, 165, 181));
    painter.drawRect(0, 0, size.width() - 1, size.height() - 1);
    painter.end();
    return QIcon(image);
}

} // namespace

bool MainWindow::paperActionsReady() const
{
    return m_preferencesLoaded && m_workspaceLoaded && !m_workspaceLoading && !m_fileBusy &&
           !m_rendering && !m_backupBusy && !m_preferencesBusy && !m_thumbnailBrowser &&
           !m_closingAll && !m_settingsDialog;
}

std::optional<MainWindow::PaperPageOptions> MainWindow::choosePaperOptions(bool inserting, bool editingStyle)
{
    QDialog dialog(this);
    dialog.setWindowTitle(editingStyle ? QStringLiteral("第 %1 页的纸张样式").arg(m_currentPage + 1) :
                          inserting ? QStringLiteral("在第 %1 页后插入空白页").arg(m_currentPage + 1) :
                                      QStringLiteral("新建空白 PDF"));
    auto* form = new QFormLayout(&dialog);
    auto* style = new QComboBox(&dialog);
    style->setIconSize(QSize(34, 26));
    const auto addStyle = [&](PaperStyle value, const QString& label) {
        style->addItem(paperSample(value, dialog.devicePixelRatioF()), label, int(value));
    };
    addStyle(PaperStyle::Blank, QStringLiteral("空白"));
    addStyle(PaperStyle::Ruled, QStringLiteral("横线"));
    addStyle(PaperStyle::RuledMargin, QStringLiteral("横线＋红色页边线"));
    addStyle(PaperStyle::Vertical, QStringLiteral("竖线"));
    addStyle(PaperStyle::Grid, QStringLiteral("方格"));
    addStyle(PaperStyle::Dots, QStringLiteral("点阵"));

    QComboBox* size = nullptr;
    QComboBox* orientation = nullptr;
    QSpinBox* count = nullptr;
    const auto currentSize = m_geometry.value(m_currentPage).displaySize;
    const auto currentStyle = m_paperStyles.value(m_currentPage, PaperStyle::Blank);
    if (editingStyle || inserting)
        style->setCurrentIndex(style->findData(int(currentStyle)));
    if (!editingStyle) {
        size = new QComboBox(&dialog);
        if (inserting && currentSize.width() >= 36 && currentSize.height() >= 36 &&
            currentSize.width() <= 14400 && currentSize.height() <= 14400)
            size->addItem(QStringLiteral("同当前页"));
        constexpr qreal pointsPerMillimeter = 72.0 / 25.4;
        size->addItem(QStringLiteral("A4"), QSizeF(210 * pointsPerMillimeter, 297 * pointsPerMillimeter));
        size->addItem(QStringLiteral("A5"), QSizeF(148 * pointsPerMillimeter, 210 * pointsPerMillimeter));
        size->addItem(QStringLiteral("Letter"), QSizeF(612, 792));
        form->addRow(QStringLiteral("纸张大小"), size);
        orientation = new QComboBox(&dialog);
        orientation->addItems({QStringLiteral("纵向"), QStringLiteral("横向")});
        form->addRow(QStringLiteral("方向"), orientation);
        const auto syncOrientation = [size, orientation, currentSize] {
            const bool useCurrent = !size->currentData().isValid();
            orientation->setEnabled(!useCurrent);
            if (useCurrent) orientation->setCurrentIndex(currentSize.width() > currentSize.height() ? 1 : 0);
        };
        connect(size, &QComboBox::currentIndexChanged, &dialog, syncOrientation);
        syncOrientation();
        count = new QSpinBox(&dialog);
        count->setRange(1, MaxPaperPagesPerOperation);
        form->addRow(QStringLiteral("页数"), count);
    }
    form->addRow(QStringLiteral("纸张样式"), style);
    if (editingStyle) {
        auto* hint = new QLabel(QStringLiteral("样式铺在原页面内容下方。扫描图或不透明的底色可能盖住线条。"), &dialog);
        hint->setWordWrap(true);
        form->addRow(hint);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(editingStyle ? QStringLiteral("应用") :
                                                   inserting ? QStringLiteral("插入") : QStringLiteral("下一步"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted) return {};

    QSizeF dimensions;
    if (size) {
        dimensions = size->currentData().isValid() ? size->currentData().toSizeF() : currentSize;
        if (orientation->isEnabled() && orientation->currentIndex() == 1) dimensions.transpose();
    }
    return PaperPageOptions{dimensions, count ? count->value() : 0, PaperStyle(style->currentData().toInt())};
}

void MainWindow::createPaperPdf()
{
    if (!paperActionsReady()) return;
    if (m_tabs.size() >= WorkspaceStore::MaximumSessionPaths) {
        showError(QStringLiteral("已达到 32 个标签的上限，请先关闭一个标签。"));
        return;
    }
    m_view->finishGesture();
    const auto options = choosePaperOptions(false, false);
    if (!options || !paperActionsReady()) return;
    const QDir folder(m_path.isEmpty() ? QDir::homePath() : QFileInfo(m_path).absolutePath());
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存新建 PDF"),
        folder.filePath(QStringLiteral("空白笔记.pdf")), QStringLiteral("PDF 文件 (*.pdf)"), nullptr,
        QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty() || !paperActionsReady()) return;
    if (m_tabs.size() >= WorkspaceStore::MaximumSessionPaths) {
        showError(QStringLiteral("已达到标签上限，请先关闭一个标签。"));
        return;
    }
    if (!path.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) path += QStringLiteral(".pdf");
    const QFileInfo target(path);
    if (target.exists() || target.isSymLink() || target.isJunction() || targetUsedByOtherTab(path) ||
        (!m_path.isEmpty() && WorkspaceStore::pathKey(path) == WorkspaceStore::pathKey(m_path))) {
        showError(QStringLiteral("新建 PDF 需要一个新的文件名。请选择其他路径。"));
        return;
    }
    m_openingTab = -1;
    beginOpen(path, options);
}

void MainWindow::changePaperPages(bool insert)
{
    if (!paperActionsReady() || m_readOnly || m_currentPage < 0 || m_currentPage >= m_pageCount) return;
    m_view->finishGesture();
    const int page = m_currentPage;
    const auto session = m_session;
    const quint64 generation = m_documentGeneration;
    const auto options = choosePaperOptions(insert, !insert);
    if (!options || !paperActionsReady() || m_readOnly || session != m_session || generation != m_documentGeneration) return;
    if (!insert && options->style == m_paperStyles.value(page, PaperStyle::Blank)) return;
    const int index = insert ? page + 1 : page;
    const auto view = m_view->captureViewState();
    const auto annotations = m_pageAnnotations;
    const QPointer<MainWindow> window(this);
    m_fileBusy = true;
    resetTextSearch(false);
    cancelActiveRenders();
    updateUi();
    statusBar()->showMessage(insert ? QStringLiteral("正在插入页面…") : QStringLiteral("正在设置纸张样式…"));
    QMetaObject::invokeMethod(m_workerContext, [window, session, annotations, view, options = *options, index, insert] {
        QString error;
        QVector<PageGeometry> inserted;
        bool ok = false;
        try {
            auto* document = session->document.get();
            if (!document) error = QStringLiteral("文档已不可用。");
            else {
                for (auto it = annotations.cbegin(); it != annotations.cend(); ++it) {
                    if (document->annotations(it.key()) != it.value() && !document->setAnnotations(it.key(), it.value())) {
                        error = document->lastError();
                        break;
                    }
                }
                if (error.isEmpty()) {
                    if (insert) inserted.reserve(options.count);
                    ok = insert ? document->insertBlankPages(index, options.size, options.count, options.style)
                                : document->setPaperStyle(index, options.style);
                    if (!ok) error = document->lastError();
                    if (ok && insert) {
                        for (int p = index; p < index + options.count; ++p)
                            inserted.append({document->pageRect(p), document->pageSize(p), document->pageToDisplayTransform(p)});
                    }
                }
            }
        } catch (const std::exception& exception) {
            ok = false;
            error = QString::fromUtf8(exception.what());
        } catch (...) {
            ok = false;
            error = QStringLiteral("无法完成纸张操作。");
        }
        if (!window) return;
        QMetaObject::invokeMethod(window.data(),
            [window, view = view, options, index, insert, inserted = std::move(inserted), ok, error]() mutable {
                if (!window) return;
                if (!ok) {
                    window->finishFileOperation();
                    window->statusBar()->clearMessage();
                    window->showError(error.isEmpty() ? QStringLiteral("纸张操作失败，当前页面仍保留。") : error);
                    return;
                }
                if (insert) {
                    const int count = options.count;
                    const auto shifted = [index, count](int pageIndex) { return pageIndex < index ? pageIndex : pageIndex + count; };
                    const auto shiftAnnotationPages = [index, count, &shifted](QMap<int, PageAnnotations>& pages) {
                        QMap<int, PageAnnotations> remapped;
                        for (auto it = pages.cbegin(); it != pages.cend(); ++it) remapped.insert(shifted(it.key()), it.value());
                        for (int p = index; p < index + count; ++p) remapped.insert(p, {});
                        pages = std::move(remapped);
                    };
                    shiftAnnotationPages(window->m_pageAnnotations);
                    shiftAnnotationPages(window->m_savedAnnotations);
                    for (auto& record : window->m_editUndo) record.page = shifted(record.page);
                    for (auto& record : window->m_editRedo) record.page = shifted(record.page);
                    for (auto& state : window->m_viewHistory) state.page = shifted(state.page);
                    if (window->m_activeTab >= 0 && window->m_objectClipboard.tabId == window->m_tabs[window->m_activeTab]->id)
                        window->m_objectClipboard.sourcePage = shifted(window->m_objectClipboard.sourcePage);
                    for (int p = 0; p < count; ++p) {
                        window->m_geometry.insert(index + p, inserted[p]);
                        window->m_paperStyles.insert(index + p, options.style);
                    }
                    view.page = index;
                    view.pdfAnchor = inserted.front().pdfRect.center();
                    view.viewportAnchor = QPointF(0.5, 0.5);
                    view.valid = true;
                } else {
                    window->m_paperStyles[index] = options.style;
                }
                window->m_pageCount = int(window->m_geometry.size());
                window->m_paperDirty = window->m_dirty = true;
                ++window->m_documentGeneration;
                ++window->m_contentRevision;
                window->m_sidebarReady.clear();
                window->m_sidebarIcons.clear();
                window->m_restoringView = true;
                window->populateSidebarPages();
                window->m_view->setDocument(window->m_geometry, window->m_pageAnnotations);
                window->m_view->restoreViewState(view);
                window->m_currentPage = window->m_targetPage = window->m_view->currentPage();
                window->m_annotationList->setDocument(window->m_pageAnnotations, window->m_currentPage);
                window->m_restoringView = false;
                window->viewChanged(window->m_view->captureViewState(), QStringLiteral("paper"));
                window->stashActiveTab();
                window->finishFileOperation();
                window->scheduleWorkspaceSave();
                window->scheduleBackup();
                window->statusBar()->showMessage(insert ? QStringLiteral("已插入 %1 页。保存 PDF 后写入文件。").arg(options.count)
                                                       : QStringLiteral("已应用纸张样式。保存 PDF 后写入文件。"), 5000);
            }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

} // namespace propernotes
