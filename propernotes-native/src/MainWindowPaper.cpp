// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"

#include "AnnotationListPane.h"
#include "DocumentSession.h"
#include "MainWindowState.h"
#include "OutlinePane.h"
#include "ReadingControls.h"

#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMetaObject>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>

#include <algorithm>
#include <exception>
#include <utility>

namespace propernotes {
namespace {

constexpr qreal PointsPerMillimeter = 72.0 / 25.4;
constexpr QSizeF A4Paper(210 * PointsPerMillimeter, 297 * PointsPerMillimeter);

bool supportedPaperSize(const QSizeF& size)
{
    return size.width() >= 36 && size.height() >= 36 && size.width() <= 14400 && size.height() <= 14400;
}

struct StructureResult {
    QString error;
    OutlineTree outline;
    bool outlineEditable = false;
    QUuid revision;
    QVector<PageGeometry> geometry;
    QVector<PaperStyle> paperStyles;
    QMap<int, PageAnnotations> annotations;
    qsizetype historyBytes = 0;
};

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

bool MainWindow::canEditStructure() const
{
    return paperActionsReady() && m_pageCount > 0 && !m_readOnly;
}

void MainWindow::refreshOutlinePane()
{
    m_outlinePane->setOutline(m_outline, m_outlineEditable && canEditStructure());
}

std::optional<MainWindow::PaperPageOptions> MainWindow::choosePaperOptions(bool inserting, bool editingStyle, int referencePage)
{
    QDialog dialog(this);
    dialog.setWindowTitle(editingStyle ? QStringLiteral("第 %1 页的纸张样式").arg(referencePage + 1) :
                          inserting ? QStringLiteral("在第 %1 页后插入空白页").arg(referencePage + 1) :
                                      QStringLiteral("新建空白 PDF"));
    auto* form = new QFormLayout(&dialog);
    auto* style = new QComboBox(&dialog);
    style->setIconSize(QSize(34, 26));
    for (const auto& choice : PaperStyleChoices)
        style->addItem(paperSample(choice.style, dialog.devicePixelRatioF()), QString::fromUtf8(choice.label), int(choice.style));

    QComboBox* size = nullptr;
    QComboBox* orientation = nullptr;
    QSpinBox* count = nullptr;
    const auto currentSize = m_geometry.value(referencePage).displaySize;
    const auto initialStyle = editingStyle ? m_paperStyles.value(referencePage, PaperStyle::Blank) : m_preferences.defaultPaperStyle;
    style->setCurrentIndex(style->findData(int(initialStyle)));
    if (!editingStyle) {
        size = new QComboBox(&dialog);
        if (inserting && supportedPaperSize(currentSize)) size->addItem(QStringLiteral("同当前页"));
        size->addItem(QStringLiteral("A4"), A4Paper);
        size->addItem(QStringLiteral("A5"), QSizeF(148 * PointsPerMillimeter, 210 * PointsPerMillimeter));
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

void MainWindow::changePaperPages(bool insert, int page)
{
    if (!canEditStructure() || page < 0 || page >= m_pageCount) return;
    m_view->finishGesture();
    const auto session = m_session;
    const quint64 generation = m_documentGeneration;
    const auto options = choosePaperOptions(insert, !insert, page);
    if (!options || !canEditStructure() || session != m_session || generation != m_documentGeneration) return;
    if (insert) {
        const auto description = QStringLiteral("从第 %1 页起插入 %2 页空白页").arg(page + 2).arg(options->count);
        performStructureEdit({{}, {}, page + 1, options->count}, description,
            [index = page + 1, options = *options](PdfDocument& document) {
                return document.insertBlankPages(index, options.size, options.count, options.style);
            });
    } else if (options->style != m_paperStyles.value(page, PaperStyle::Blank)) {
        const auto description = QStringLiteral("第 %1 页 · 更改纸张样式").arg(page + 1);
        performStructureEdit({{}, {}, page, 0}, description,
            [page, style = options->style](PdfDocument& document) { return document.setPaperStyle(page, style); });
    }
}

void MainWindow::insertPaperPage(int index, int referencePage)
{
    if (!canEditStructure() || index < 0 || index > m_pageCount) return;
    const auto referenceSize = m_geometry.value(referencePage).displaySize;
    const auto size = supportedPaperSize(referenceSize) ? referenceSize : A4Paper;
    performStructureEdit({{}, {}, index, 1}, QStringLiteral("插入第 %1 页（空白页）").arg(index + 1),
        [index, size, style = m_preferences.defaultPaperStyle](PdfDocument& document) {
            return document.insertBlankPages(index, size, 1, style);
        });
}

void MainWindow::showPageActions(const QPoint& position)
{
    if (!canEditStructure()) return;
    const auto* item = m_pages->itemAt(position);
    if (!item) return;
    const int page = m_pages->row(item);
    if (page < 0 || page >= m_pageCount) return;
    const auto session = m_session;
    const quint64 generation = m_documentGeneration;
    QMenu menu(this);
    auto* style = menu.addAction(QStringLiteral("更改纸张样式…"));
    menu.addSeparator();
    auto* before = menu.addAction(QStringLiteral("在前面插入空白页"));
    auto* after = menu.addAction(QStringLiteral("在后面插入空白页"));
    menu.addSeparator();
    auto* remove = menu.addAction(QStringLiteral("删除此页"));
    remove->setEnabled(m_pageCount > 1);
    const auto* choice = menu.exec(m_pages->viewport()->mapToGlobal(position));
    if (!choice || !canEditStructure() || session != m_session || generation != m_documentGeneration) return;
    if (choice == style) changePaperPages(false, page);
    else if (choice == before) insertPaperPage(page, page);
    else if (choice == after) insertPaperPage(page + 1, page);
    else if (choice == remove) {
        performStructureEdit({{}, {}, page, -1}, QStringLiteral("删除第 %1 页").arg(page + 1),
            [page](PdfDocument& document) { return document.deletePage(page); });
    }
}

void MainWindow::addOutlineEntry()
{
    if (!canEditStructure() || !m_outlineEditable || m_currentPage < 0 || m_currentPage >= m_pageCount) return;
    const auto session = m_session;
    const quint64 generation = m_documentGeneration;
    const int page = m_currentPage;
    const auto destination = m_view->captureOutlineDestination(page);
    if (!destination) {
        showError(QStringLiteral("无法读取当前页的可见位置。请移到要记录的位置后再添加目录项。"));
        return;
    }
    bool accepted = false;
    const QString title = QInputDialog::getText(this, QStringLiteral("添加目录项"), QStringLiteral("标题"),
        QLineEdit::Normal, QStringLiteral("第 %1 页").arg(page + 1), &accepted).trimmed();
    if (!accepted || title.isEmpty() || !canEditStructure() || session != m_session || generation != m_documentGeneration) return;
    if (title.size() > MaxOutlineTitleLength) {
        showError(QStringLiteral("目录标题最多 %1 个字符。").arg(MaxOutlineTitleLength));
        return;
    }
    auto outline = m_outline;
    outline.append(OutlineEntry{0, title, page, {}, destination});
    editOutline(outline, QStringLiteral("第 %1 页 · 添加目录项“%2”").arg(page + 1).arg(title.simplified()));
}

void MainWindow::changeOutlineTarget(const OutlineEntry& entry)
{
    if (!canEditStructure() || !m_outlineEditable) return;
    const auto session = m_session;
    const auto generation = m_documentGeneration;
    const auto revision = m_structureRevision;
    const auto page = m_outlinePane->chooseTargetPage(entry, m_currentPage, m_pageCount);
    if (!page || !canEditStructure() || !m_outlineEditable || session != m_session ||
        generation != m_documentGeneration || revision != m_structureRevision) return;

    const auto title = entry.title.isEmpty() ? QStringLiteral("未命名目录项") : entry.title.simplified();
    const auto reason = QStringLiteral("修改书签目标页为第 %1 页 - %2").arg(*page + 1).arg(title);
    performStructureEdit({}, reason, [entry, target = *page, revision](PdfDocument& document) {
        return document.setOutlineTarget(entry, target, revision);
    });
}

void MainWindow::editOutline(const OutlineTree& outline, const QString& description)
{
    if (!canEditStructure() || !m_outlineEditable || outline == m_outline) return;
    performStructureEdit({}, description,
        [outline](PdfDocument& document) { return document.setOutline(outline); });
}

void MainWindow::performStructureEdit(StructureEdit edit, const QString& reason,
                                      std::function<bool(PdfDocument&)> operation, std::optional<HistoryJump> history)
{
    if (!canEditStructure()) return;
    m_view->finishGesture();
    const auto view = m_view->captureViewState();
    const auto annotations = m_pageAnnotations;
    const auto session = m_session;
    const bool changesPages = history ? !history->pageChanges.isEmpty() : edit.index >= 0;
    const bool recordHistory = !history && m_preferences.editHistoryLimit > 0;
    const QPointer<MainWindow> window(this);
    m_fileBusy = true;
    if (changesPages) resetTextSearch(false);
    cancelActiveRenders();
    updateUi();
    statusBar()->showMessage(QStringLiteral("正在更新 PDF…"));
    QMetaObject::invokeMethod(m_workerContext,
        [window, session, annotations, view, edit = std::move(edit), reason, operation = std::move(operation),
         history = std::move(history), changesPages, recordHistory]() mutable {
            StructureResult result;
            PdfDocument::StructureState rollback;
            auto* document = session->document.get();
            bool changed = false;
            try {
                if (!document) result.error = QStringLiteral("文档已不可用。");
                else {
                    // Keep annotations authored on the GUI thread with the page
                    // tree snapshot so undo restores deleted pages and their ink.
                    const auto syncAnnotations = [&](const QMap<int, PageAnnotations>& pages) {
                        QVector<int> changedPages;
                        for (auto it = pages.cbegin(); it != pages.cend(); ++it) {
                            if (document->annotations(it.key()) != it.value()) changedPages.append(it.key());
                        }
                        // A bulk jump may remove objects from one page and add them to
                        // another. Free the old IDs and budget before filling either page.
                        if (history && changedPages.size() > 1) {
                            for (int page : std::as_const(changedPages)) {
                                if (!document->setAnnotations(page, PageAnnotations{})) {
                                    result.error = document->lastError();
                                    return;
                                }
                            }
                        }
                        for (int page : std::as_const(changedPages)) {
                            if (!document->setAnnotations(page, pages.value(page))) {
                                result.error = document->lastError();
                                return;
                            }
                        }
                    };
                    if (!history) syncAnnotations(annotations);
                    if (result.error.isEmpty()) {
                        rollback = document->captureStructure();
                        changed = history ? document->restoreStructure(history->redo ? edit.after : edit.before) : operation(*document);
                        if (!changed) result.error = document->lastError();
                        else if (history) syncAnnotations(history->annotations);
                    }
                    if (changed && result.error.isEmpty()) {
                        if (recordHistory) {
                            edit.before = rollback;
                            edit.after = document->captureStructure();
                            result.historyBytes = document->structureSnapshotBytes(edit.before) + document->structureSnapshotBytes(edit.after);
                        }
                        result.revision = document->structureRevision();
                        result.outline = document->outline();
                        result.outlineEditable = document->outlineEditable();
                        if (changesPages) {
                            // Retain the GUI values as well as the worker's PDF
                            // snapshots, which normalize colors for storage.
                            if (!history) {
                                if (recordHistory) edit.beforeAnnotations = annotations;
                                if (edit.pageDelta == 0) edit.afterAnnotations = annotations;
                                else {
                                    for (int page = 0; page < document->pageCount(); ++page) {
                                        const int from = page < edit.index ? page : page - edit.pageDelta;
                                        const bool blank = edit.pageDelta > 0 && page >= edit.index && from < edit.index;
                                        edit.afterAnnotations.insert(page, blank ? PageAnnotations{} : annotations.value(from));
                                    }
                                }
                            }
                            result.annotations = history ? history->annotations : edit.afterAnnotations;
                            for (int page = 0; page < document->pageCount(); ++page) {
                                result.geometry.append({document->pageRect(page), document->pageSize(page), document->pageToDisplayTransform(page)});
                                result.paperStyles.append(document->paperStyle(page));
                            }
                        }
                    }
                }
            } catch (const std::exception& exception) {
                result.error = QString::fromUtf8(exception.what());
            } catch (...) {
                result.error = QStringLiteral("无法完成 PDF 编辑。");
            }
            const bool ok = changed && result.error.isEmpty();
            if (!ok && changed) document->restoreStructure(rollback);
            if (!window) return;
            QMetaObject::invokeMethod(window.data(),
                [window, view = view, edit = std::move(edit), reason, history = std::move(history),
                 changesPages, recordHistory, ok, result = std::move(result)]() mutable {
                    if (!window) return;
                    if (!ok) {
                        window->finishFileOperation();
                        window->statusBar()->clearMessage();
                        window->showError(result.error.isEmpty() ? QStringLiteral("PDF 编辑未完成，当前文档仍保留。") : result.error);
                        return;
                    }
                    const int index = edit.index;
                    QVector<QPair<int, int>> pageChanges;
                    if (history) pageChanges = history->pageChanges;
                    else if (changesPages) pageChanges.append(qMakePair(index, edit.pageDelta));
                    if (history) {
                        auto& source = history->redo ? window->m_editRedo : window->m_editUndo;
                        auto& destination = history->redo ? window->m_editUndo : window->m_editRedo;
                        for (int step = 0; step < history->steps; ++step) destination.append(source.takeLast());
                    } else if (recordHistory) {
                        window->pushEditHistory({-1, {}, {}, reason, {}, result.historyBytes, std::move(edit)});
                    }
                    window->m_structureRevision = result.revision;
                    window->m_outline = std::move(result.outline);
                    window->m_outlineEditable = result.outlineEditable;
                    window->refreshOutlinePane();
                    ++window->m_contentRevision;
                    if (changesPages) {
                        window->m_geometry = std::move(result.geometry);
                        window->m_paperStyles = std::move(result.paperStyles);
                        window->m_pageAnnotations = std::move(result.annotations);
                        window->m_pageCount = int(window->m_geometry.size());
                        bool topologyChanged = false;
                        for (const auto& [first, delta] : std::as_const(pageChanges)) {
                            if (delta == 0) continue;
                            topologyChanged = true;
                            window->remapViewHistoryPages(first, delta);
                            auto& clipboard = window->m_objectClipboard;
                            if (window->m_activeTab >= 0 && clipboard.tabId == window->m_tabs[window->m_activeTab]->id) {
                                if (delta < 0 && clipboard.sourcePage >= first && clipboard.sourcePage < first - delta) clipboard = {};
                                else if (clipboard.sourcePage >= first) clipboard.sourcePage += delta;
                            }
                        }
                        const int nearest = std::clamp(history ? history->focusPage : index, 0, window->m_pageCount - 1);
                        if (topologyChanged || !view.valid || view.page != nearest) {
                            view.page = nearest;
                            view.pdfAnchor = window->m_geometry[nearest].pdfRect.center();
                            view.viewportAnchor = QPointF(0.5, 0.5);
                            view.valid = true;
                        }
                        ++window->m_documentGeneration;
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
                    } else if (history && !history->touchedPages.isEmpty()) {
                        window->m_pageAnnotations = std::move(history->annotations);
                        window->refreshHistoryPages(history->touchedPages);
                    }
                    if (history) {
                        const auto& boundary = history->redo ? window->m_editUndo.back() : window->m_editRedo.back();
                        if (!boundary.structure) window->locateHistoryAnnotation(boundary, history->redo);
                    }
                    window->refreshDirtyState();
                    window->stashActiveTab();
                    window->finishFileOperation();
                    window->m_readingControls->revealEdits();
                    window->scheduleWorkspaceSave();
                    window->scheduleBackup();
                    const QString message = !history ? reason + QStringLiteral(" · 保存 PDF 后写入文件")
                        : (history->redo ? QStringLiteral("已重做 %1 步 · %2") : QStringLiteral("已撤销 %1 步 · %2"))
                            .arg(history->steps).arg(reason);
                    window->statusBar()->showMessage(message, 5000);
                }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
}

} // namespace propernotes
