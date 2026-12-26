// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"
#include "AnnotationListPane.h"
#include "MainWindowState.h"
#include "FavoritesBar.h"
#include "ReadingControls.h"
#include "DocumentSession.h"
#include "SettingsDialog.h"
#include "ThumbnailBrowser.h"
#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QIcon>
#include <QLabel>
#include <QLineF>
#include <QListWidget>
#include <QMenu>
#include <QMetaObject>
#include <QPainter>
#include <QPixmap>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace propernotes {
namespace {
QString workerError()
{
    try { throw; }
    catch (const std::exception& error) { return QString::fromUtf8(error.what()); }
    catch (...) { return QStringLiteral("页面处理失败，文档数据仍保留。"); }
}
qsizetype modelBytes(const PageAnnotations& page)
{
    qsizetype bytes = qsizetype(page.strokes.size()) * sizeof(InkStroke) + qsizetype(page.textBoxes.size()) * sizeof(TextBox);
    bytes += page.textMarkups.size() * qsizetype(sizeof(TextMarkup));
    bytes += page.shapes.size() * qsizetype(sizeof(ShapeAnnotation));
    for (const auto& stroke : page.strokes) bytes += stroke.points.size() * qsizetype(sizeof(InkPoint));
    for (const auto& text : page.textBoxes) bytes += (text.text.size() + text.fontFamily.size()) * 2;
    for (const auto& markup : page.textMarkups) bytes += markup.quads.size() * qsizetype(sizeof(TextMarkupQuad));
    return bytes;
}
bool modelFits(const QMap<int, PageAnnotations>& pages, QString& error)
{
    qsizetype strokes = 0, points = 0, texts = 0, characters = 0, shapes = 0;
    qsizetype markupCount = 0, markupQuads = 0, markupElements = 0;
    QSet<QUuid> ids;
    for (const auto& page : pages) {
        strokes += page.strokes.size(); texts += page.textBoxes.size();
        for (const auto& stroke : page.strokes) {
            if (stroke.id.isNull() || ids.contains(stroke.id) || stroke.points.isEmpty() || stroke.points.size() > 200000) {
                error = QStringLiteral("笔迹标识或采样数量无效，本次编辑未应用。"); return false;
            }
            ids.insert(stroke.id); points += stroke.points.size();
        }
        for (const auto& text : page.textBoxes) {
            if (text.id.isNull() || ids.contains(text.id) || text.text.size() > 100000 || text.text.contains(QChar::Null) ||
                !validTextBoxGeometry(text) || !text.color.isValid() || (text.isNote() && !text.noteFill.alpha()) ||
                text.fontFamily.trimmed().isEmpty() ||
                text.fontFamily.size() > 256 || text.fontFamily.contains(QChar::Null)) {
                error = QStringLiteral("文字框数据超出当前支持范围，本次编辑未应用。"); return false;
            }
            ids.insert(text.id); characters += text.text.size();
        }
        for (const auto& markup : page.textMarkups) {
            if (ids.contains(markup.id) || !validTextMarkup(markup)) {
                error = QStringLiteral("审阅标记的范围或样式无效，本次编辑未应用。");
                return false;
            }
            ids.insert(markup.id);
            ++markupCount;
            markupQuads += markup.quads.size();
            markupElements += textMarkupPathElements(markup);
            if (markupCount > MaxDocumentTextMarkups || markupQuads > MaxDocumentTextMarkupQuads ||
                markupElements > MaxDocumentTextMarkupPathElements) {
                error = QStringLiteral("文档已达到审阅标记上限，本次编辑未应用。");
                return false;
            }
        }
        for (const auto& shape : page.shapes) {
            if (ids.contains(shape.id) || !validShape(shape)) {
                error = QStringLiteral("形状的范围或样式无效，本次编辑未应用。");
                return false;
            }
            ids.insert(shape.id);
        }
        shapes += page.shapes.size();
        if (strokes > 100000 || points > 2000000 || texts > 10000 || characters > 2000000 || shapes > MaxDocumentShapes) {
            error = QStringLiteral("文档已达到当前批注数量或内容上限，本次编辑未应用；原数据保留。"); return false;
        }
    }
    return true;
}
QRectF focusBounds(const PageAnnotations& page, const QUuid& id)
{
    for (const auto& stroke : page.strokes) if (stroke.id == id) return inkStrokeOutline(stroke).boundingRect();
    for (const auto& text : page.textBoxes) if (text.id == id) return textBoxBounds(text);
    for (const auto& markup : page.textMarkups) if (markup.id == id) return textMarkupBounds(markup);
    for (const auto& shape : page.shapes) if (shape.id == id) return shapeBounds(shape);
    return {};
}
QString annotationHistoryDescription(int page, const QString& reason,
                                     const PageAnnotations& before, const PageAnnotations& after)
{
    static const QHash<QString, QString> labels{
        {QStringLiteral("annotation-lock"), QStringLiteral("锁定批注")},
        {QStringLiteral("annotation-unlock"), QStringLiteral("解锁批注")},
        {QStringLiteral("annotation-style"), QStringLiteral("修改批注样式")},
        {QStringLiteral("annotation-cut"), QStringLiteral("剪切批注")},
        {QStringLiteral("annotation-paste"), QStringLiteral("粘贴批注")},
        {QStringLiteral("annotation-scale"), QStringLiteral("缩放批注")},
        {QStringLiteral("annotation-rotate"), QStringLiteral("旋转批注")},
        {QStringLiteral("move"), QStringLiteral("移动批注")},
        {QStringLiteral("erase"), QStringLiteral("擦除批注")},
        {QStringLiteral("delete"), QStringLiteral("删除批注")},
        {QStringLiteral("text-resize"), QStringLiteral("调整文字框大小")},
        {QStringLiteral("text-edit"), QStringLiteral("编辑文字框")},
        {QStringLiteral("note-create"), QStringLiteral("添加便笺")},
        {QStringLiteral("note-edit"), QStringLiteral("编辑便笺")},
        {QStringLiteral("text-create"), QStringLiteral("添加文字框")}
    };
    QString label;
    if ((reason == QStringLiteral("ink") || reason == QStringLiteral("highlighter")) && !after.strokes.isEmpty()) {
        const auto& stroke = after.strokes.back();
        const auto name = stroke.kind == InkStrokeKind::Highlighter ? QStringLiteral("自由荧光笔") : QStringLiteral("手写笔迹");
        label = QStringLiteral("%1 · %2 pt · %3").arg(name).arg(stroke.widthPt, 0, 'g', 5).arg(stroke.color.name());
    } else if (reason == QStringLiteral("text-review") && !after.textMarkups.isEmpty()) {
        label = QStringLiteral("添加正文%1").arg(textMarkupKindName(after.textMarkups.back().kind));
    } else if (reason == QStringLiteral("shape") && !after.shapes.isEmpty()) {
        switch (after.shapes.back().kind) {
        case ShapeKind::Line: label = QStringLiteral("绘制直线"); break;
        case ShapeKind::Arrow: label = QStringLiteral("绘制箭头"); break;
        case ShapeKind::Rectangle: label = QStringLiteral("绘制矩形"); break;
        case ShapeKind::Ellipse: label = QStringLiteral("绘制椭圆"); break;
        }
    } else if (reason == QStringLiteral("note-edit") && after.textBoxes.size() < before.textBoxes.size()) {
        label = QStringLiteral("删除空便笺");
    } else if (reason == QStringLiteral("text-edit") && after.textBoxes.size() < before.textBoxes.size()) {
        label = QStringLiteral("删除空文字框");
    } else {
        label = labels.value(reason, QStringLiteral("编辑批注"));
    }
    return QStringLiteral("第 %1 页 · %2").arg(page + 1).arg(label);
}
QString layoutName(DocumentView::LayoutMode mode)
{
    switch (mode) {
    case DocumentView::LayoutMode::SinglePage: return QStringLiteral("single");
    case DocumentView::LayoutMode::FacingPages: return QStringLiteral("facing");
    case DocumentView::LayoutMode::FacingContinuous: return QStringLiteral("facing-continuous");
    default: return QStringLiteral("single-continuous");
    }
}
bool sameView(const DocumentView::ViewState& a, const DocumentView::ViewState& b)
{
    return a.valid && b.valid && a.page == b.page && a.layout == b.layout && a.zoomMode == b.zoomMode &&
        std::abs(a.zoom - b.zoom) < 1e-6 && QLineF(a.pdfAnchor, b.pdfAnchor).length() < 0.5;
}

void trimViewHistory(QVector<DocumentView::ViewState>& states, int& cursor, int limit)
{
    // The current location does not consume a destination. When the user has
    // gone back, keep the nearest destinations on both sides of it.
    const int capacity = limit + 1;
    const int size = int(states.size());
    if (size <= capacity) return;
    const int first = std::clamp(cursor - capacity / 2, 0, size - capacity);
    if (first > 0) states.remove(0, first);
    states.resize(capacity);
    cursor -= first;
}

QString viewDestinationLabel(const DocumentView::ViewState& view, const PageGeometry& geometry)
{
    QString layout;
    switch (view.layout) {
    case DocumentView::LayoutMode::SinglePage: layout = QStringLiteral("单页"); break;
    case DocumentView::LayoutMode::SingleContinuous: layout = QStringLiteral("单页连续"); break;
    case DocumentView::LayoutMode::FacingPages: layout = QStringLiteral("双页"); break;
    case DocumentView::LayoutMode::FacingContinuous: layout = QStringLiteral("双页连续"); break;
    }
    QString zoom;
    switch (view.zoomMode) {
    case DocumentView::ZoomMode::Free: break;
    case DocumentView::ZoomMode::FitPage: zoom = QStringLiteral("适合页面 "); break;
    case DocumentView::ZoomMode::FitWidth: zoom = QStringLiteral("适合宽度 "); break;
    case DocumentView::ZoomMode::FitHeight: zoom = QStringLiteral("适合高度 "); break;
    }
    zoom += QString::number(view.zoom * 100, 'f', view.zoom < 0.1 ? 2 : 0) + QLatin1Char('%');
    QStringList parts{QStringLiteral("第 %1 页").arg(view.page + 1)};
    if (geometry.displaySize.width() > 0 && geometry.displaySize.height() > 0) {
        // Display coordinates already account for page rotation and crop offsets.
        const QPointF point = geometry.pdfToDisplay.map(view.pdfAnchor);
        const auto percent = [](qreal offset, qreal length) {
            return qRound(std::clamp(offset / length, qreal(0), qreal(1)) * 100);
        };
        parts << QStringLiteral("距左 %1% ／ 距顶 %2%")
                     .arg(percent(point.x(), geometry.displaySize.width()))
                     .arg(percent(point.y(), geometry.displaySize.height()));
    }
    parts << zoom << layout;
    return parts.join(QStringLiteral(" · "));
}
} // namespace

void MainWindow::commitAnnotations(int page, const PageAnnotations& before, const PageAnnotations& after,
                                   const QString& reason, const QUuid& focus)
{
    m_lastCommitAccepted = false;
    if (page < 0 || page >= m_pageCount || m_readOnly || m_fileBusy) {
        if (page >= 0 && page < m_pageCount) m_view->updatePageAnnotations(page, m_pageAnnotations.value(page));
        return;
    }
    const auto authoritative = m_pageAnnotations.value(page);
    if (after == authoritative) return;
    QString error;
    auto candidate = m_pageAnnotations;
    candidate.insert(page, after);
    if (before != authoritative) error = QStringLiteral("页面编辑状态已改变，本次过时操作未应用。");
    if (!error.isEmpty() || !modelFits(candidate, error)) {
        m_view->updatePageAnnotations(page, authoritative);
        QTimer::singleShot(0, this, [this, error] { showError(error); });
        return;
    }
    m_pageAnnotations = std::move(candidate);
    m_annotationList->updatePageAnnotations(page, after);
    m_lastCommitAccepted = true;
    if (m_preferences.editHistoryLimit > 0) {
        const qsizetype bytes = modelBytes(before) + modelBytes(after);
        pushEditHistory({page, before, after, annotationHistoryDescription(page, reason, before, after), focus, bytes, {}});
    }
    refreshDirtyState();
    ++m_contentRevision;
    m_sidebarReady.remove(page);
    if (auto* item = m_pages->item(page)) item->setData(Qt::DecorationRole, {});
    m_sidebarPreviewTimer->start();
    updateUi();
    m_readingControls->revealEdits();
    scheduleWorkspaceSave();
}

void MainWindow::pushEditHistory(EditRecord record)
{
    for (const auto& redo : std::as_const(m_editRedo)) m_historyBytes -= redo.bytes;
    m_editRedo.clear();
    m_historyBytes += record.bytes;
    m_editUndo.append(std::move(record));
    trimEditHistory(m_editUndo, m_editRedo, m_historyBytes);
}

void MainWindow::trimEditHistory(QVector<EditRecord>& undo, QVector<EditRecord>& redo, qsizetype& bytes) const
{
    constexpr qsizetype HistoryBudget = 256 * 1024 * 1024;
    while (undo.size() + redo.size() > m_preferences.editHistoryLimit ||
           (bytes > HistoryBudget && undo.size() + redo.size() > 1)) {
        // Both stacks run from the most distant step to the immediate next one.
        // Retain a contiguous window at the current state, favoring undo on ties.
        auto& farther = undo.size() > redo.size() ? undo : redo;
        bytes -= farther.front().bytes;
        farther.removeFirst();
    }
}

void MainWindow::applyEditHistoryLimit()
{
    trimEditHistory(m_editUndo, m_editRedo, m_historyBytes);
    for (qsizetype index = 0; index < m_tabs.size(); ++index) {
        auto& tab = *m_tabs[index];
        if (index == m_activeTab) {
            tab.undo = m_editUndo;
            tab.redo = m_editRedo;
            tab.historyBytes = m_historyBytes;
        } else {
            trimEditHistory(tab.undo, tab.redo, tab.historyBytes);
        }
    }
}

QStringList MainWindow::editHistoryEntries(bool redo) const
{
    const auto& records = redo ? m_editRedo : m_editUndo;
    QStringList entries;
    entries.reserve(records.size());
    for (auto it = records.crbegin(); it != records.crend(); ++it) {
        entries.append(it->description);
    }
    return entries;
}

void MainWindow::refreshDirtyState()
{
    m_dirty = m_structureRevision != m_savedStructureRevision || m_pageAnnotations != m_savedAnnotations;
}

void MainWindow::editHistory(bool redo, int steps)
{
    if (m_fileBusy || m_readOnly || m_view->isTextEditing() || m_closingAll || m_thumbnailBrowser || m_settingsDialog) return;
    m_view->finishGesture();
    auto& source = redo ? m_editRedo : m_editUndo;
    auto& destination = redo ? m_editUndo : m_editRedo;
    if (steps < 1 || steps > source.size()) return;

    HistoryJump jump;
    jump.redo = redo;
    jump.steps = steps;
    jump.annotations = m_pageAnnotations;
    const StructureEdit* lastStructure = nullptr;
    int pageCount = m_pageCount;
    for (int n = 0; n < steps; ++n) {
        const auto& record = source.at(source.size() - 1 - n);
        if (!m_preferences.canvas.showAnnotations && !record.structure) {
            statusBar()->showMessage(QStringLiteral("请先显示批注, 再撤销或重做批注操作."), 4000);
            return;
        }
        if (record.structure) {
            lastStructure = &*record.structure;
            if (lastStructure->index >= 0) {
                const int delta = redo ? lastStructure->pageDelta : -lastStructure->pageDelta;
                pageCount += delta;
                jump.pageChanges.append(qMakePair(lastStructure->index, delta));
                jump.annotations = redo ? lastStructure->afterAnnotations : lastStructure->beforeAnnotations;
                jump.touchedPages.clear();
                jump.focusPage = std::min(lastStructure->index, pageCount - 1);
            }
        } else {
            jump.annotations.insert(record.page, redo ? record.after : record.before);
            jump.touchedPages.insert(record.page);
            jump.focusPage = record.page;
        }
    }
    if (lastStructure) {
        if (!canEditStructure()) {
            statusBar()->showMessage(QStringLiteral("当前 PDF 正忙，请稍后再操作这段历史。"), 4000);
            return;
        }
        // Each structure snapshot contains the entire PDF structure. Restore
        // the last selected one once, then commit the stack range on success.
        const auto description = source.at(source.size() - steps).description;
        performStructureEdit(*lastStructure, description, {}, std::move(jump));
        return;
    }
    m_pageAnnotations = std::move(jump.annotations);
    for (int n = 0; n < steps; ++n) destination.append(source.takeLast());
    ++m_contentRevision;
    refreshHistoryPages(jump.touchedPages);
    locateHistoryAnnotation(destination.back(), redo);
    refreshDirtyState();
    updateUi();
    scheduleWorkspaceSave();
    m_readingControls->revealEdits();
    if (steps > 1) statusBar()->showMessage((redo ? QStringLiteral("已重做 %1 步") : QStringLiteral("已撤销 %1 步")).arg(steps), 5000);
}

void MainWindow::refreshHistoryPages(const QSet<int>& pages)
{
    for (int page : pages) {
        const auto value = m_pageAnnotations.value(page);
        m_annotationList->updatePageAnnotations(page, value);
        m_view->updatePageAnnotations(page, value);
        m_sidebarReady.remove(page);
        if (auto* item = m_pages->item(page)) item->setData(Qt::DecorationRole, {});
    }
    m_sidebarPreviewTimer->start();
}

void MainWindow::locateHistoryAnnotation(const EditRecord& record, bool redo)
{
    const auto& value = redo ? record.after : record.before;
    auto state = m_view->captureViewState();
    state.page = record.page;
    QRectF focus = focusBounds(value, record.focus);
    if (focus.isEmpty()) focus = focusBounds(redo ? record.before : record.after, record.focus);
    if (focus.isEmpty()) {
        const auto& removed = redo ? record.before : record.after;
        QHash<QUuid, const InkStroke*> currentStrokes;
        for (const auto& stroke : value.strokes) currentStrokes.insert(stroke.id, &stroke);
        for (const auto& stroke : removed.strokes) {
            const auto current = currentStrokes.constFind(stroke.id);
            if (current == currentStrokes.cend() || *current.value() != stroke) {
                focus = inkStrokeOutline(stroke).boundingRect(); break;
            }
        }
        if (focus.isEmpty()) {
            QSet<QUuid> currentText;
            for (const auto& text : value.textBoxes) currentText.insert(text.id);
            for (const auto& text : removed.textBoxes) {
                if (!currentText.contains(text.id)) { focus = textBoxBounds(text); break; }
            }
        }
        if (focus.isEmpty()) {
            QSet<QUuid> currentShapes;
            for (const auto& shape : value.shapes) currentShapes.insert(shape.id);
            for (const auto& shape : removed.shapes) {
                if (!currentShapes.contains(shape.id)) { focus = shapeBounds(shape); break; }
            }
        }
        if (focus.isEmpty()) {
            QSet<QUuid> currentMarkups;
            for (const auto& markup : value.textMarkups) currentMarkups.insert(markup.id);
            for (const auto& markup : removed.textMarkups) {
                if (!currentMarkups.contains(markup.id)) { focus = textMarkupBounds(markup); break; }
            }
        }
    }
    if (focus.isEmpty()) focus = m_geometry.value(record.page).pdfRect;
    state.pdfAnchor = focus.center(); state.viewportAnchor = QPointF(0.5, 0.5); state.valid = true;
    // This locates the result but never turns an edit into a navigation command.
    m_restoringView = true;
    m_view->restoreViewState(state);
    m_restoringView = false;
}

void MainWindow::selectAllPageObjects()
{
    const int page = m_currentPage;
    if (page < 0 || page >= m_pageCount || m_fileBusy || m_closingAll || m_readOnly || m_settingsDialog ||
        m_thumbnailBrowser || !m_preferences.canvas.showAnnotations || m_view->hasActiveGesture()) return;
    const auto objects = m_pageAnnotations.value(page);
    QSet<QUuid> ids;
    const auto collect = [&ids](const auto& items) {
        for (const auto& item : items) ids.insert(item.id);
    };
    collect(objects.strokes);
    collect(objects.shapes);
    collect(objects.textBoxes);
    if (m_preferences.editTextMarkups) collect(objects.textMarkups);
    if (ids.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("本页没有可选的批注."), 3500);
        return;
    }
    chooseTool(InkCanvas::Tool::Select);
    m_view->setFocus(Qt::ShortcutFocusReason);
    m_view->selectPageObjects(page, ids, m_preferences.editTextMarkups);
    statusBar()->showMessage(QStringLiteral("已选择第 %1 页的 %2 条批注. 锁定项将保留.").arg(page + 1).arg(ids.size()), 3500);
}

bool MainWindow::canUseObjectClipboard() const
{
    return m_preferences.canvas.showAnnotations && m_tool == InkCanvas::Tool::Select && m_pageCount > 0 && !m_readOnly && !m_fileBusy &&
        !m_closingAll && !m_thumbnailBrowser && !m_settingsDialog && !m_view->isTextEditing();
}

bool MainWindow::objectClipboardAvailable() const
{
    return (!m_objectClipboard.strokes.isEmpty() || !m_objectClipboard.textBoxes.isEmpty() || !m_objectClipboard.shapes.isEmpty()) &&
        m_activeTab >= 0 && m_activeTab < m_tabs.size() &&
        m_tabs[m_activeTab]->id == m_objectClipboard.tabId &&
        m_objectClipboard.sourcePage >= 0 && m_objectClipboard.sourcePage < m_geometry.size();
}

void MainWindow::updateObjectClipboardUi()
{
    const bool usable = canUseObjectClipboard();
    const bool selected = usable && m_view->hasSelectedObjects();
    m_cutObjectsAction->setEnabled(selected && m_view->hasCuttableObjects());
    m_copyObjectsAction->setEnabled(selected);
    m_deleteSelectionAction->setEnabled(usable && m_view->canDeleteSelection());
    m_pasteObjectsAction->setVisible(m_tool == InkCanvas::Tool::Select);
    m_pasteObjectsAction->setEnabled(usable && objectClipboardAvailable());
}

void MainWindow::copySelectedObjects(bool cut)
{
    if (!canUseObjectClipboard() || m_view->hasActiveGesture() || m_activeTab < 0 || m_activeTab >= m_tabs.size()) return;
    auto selection = m_view->selectedObjects();
    if (cut) {
        const auto locked = [](const auto& object) { return object.locked; };
        selection.strokes.removeIf(locked);
        selection.textBoxes.removeIf(locked);
        selection.shapes.removeIf(locked);
    }
    const qsizetype count = selection.strokes.size() + selection.textBoxes.size() + selection.shapes.size();
    if (!count || selection.page < 0 || selection.page >= m_geometry.size()) return;

    if (cut) {
        const auto before = m_pageAnnotations.value(selection.page);
        QSet<QUuid> ids;
        for (const auto& stroke : std::as_const(selection.strokes)) ids.insert(stroke.id);
        for (const auto& box : std::as_const(selection.textBoxes)) ids.insert(box.id);
        for (const auto& shape : std::as_const(selection.shapes)) ids.insert(shape.id);
        auto after = before;
        const auto isSelected = [&ids](const auto& annotation) { return !annotation.locked && ids.contains(annotation.id); };
        if (after.strokes.removeIf(isSelected) != selection.strokes.size() ||
            after.textBoxes.removeIf(isSelected) != selection.textBoxes.size() ||
            after.shapes.removeIf(isSelected) != selection.shapes.size()) return;
        QUuid focus;
        if (!selection.shapes.isEmpty()) focus = selection.shapes.front().id;
        else if (!selection.textBoxes.isEmpty()) focus = selection.textBoxes.front().id;
        else focus = selection.strokes.front().id;
        commitAnnotations(selection.page, before, after, QStringLiteral("annotation-cut"), focus);
        if (!std::exchange(m_lastCommitAccepted, false)) return;
        m_view->updatePageAnnotations(selection.page, after);
    }

    m_objectClipboard = {m_tabs[m_activeTab]->id, selection.page, std::move(selection.strokes),
        std::move(selection.textBoxes), std::move(selection.shapes)};
    updateObjectClipboardUi();
    statusBar()->showMessage((cut ? QStringLiteral("已剪切 %1 个批注，可粘贴到本 PDF 的其他页。")
        : QStringLiteral("已复制 %1 个批注，可粘贴到本 PDF 的其他页。")).arg(count), 4500);
}

void MainWindow::pasteObjects()
{
    if (!canUseObjectClipboard() || m_view->hasActiveGesture() || !objectClipboardAvailable()) return;
    const int page = m_view->currentPage();
    if (page < 0 || page >= m_geometry.size()) return;
    const auto& target = m_geometry[page];
    const auto& source = m_geometry[m_objectClipboard.sourcePage];
    bool invertible = false;
    const QTransform displayToPdf = target.pdfToDisplay.inverted(&invertible);
    const QRectF paper = target.pdfRect.normalized();
    if (!invertible || !paper.isValid()) return;
    const QTransform sourceToTarget = page == m_objectClipboard.sourcePage
        ? QTransform() : source.pdfToDisplay * displayToPdf;
    // Coordinates, pen widths and font sizes use PDF page user-space units.
    const qreal sizeScale = std::hypot(sourceToTarget.m11(), sourceToTarget.m12());
    const qreal pageRotation = qRadiansToDegrees(std::atan2(sourceToTarget.m12(), sourceToTarget.m11()));

    auto strokes = m_objectClipboard.strokes;
    auto boxes = m_objectClipboard.textBoxes;
    auto shapes = m_objectClipboard.shapes;
    QRectF bounds;
    for (auto& stroke : strokes) {
        stroke.widthPt *= sizeScale;
        if (!(stroke.widthPt >= MinInkStrokeWidthPt && stroke.widthPt <= MaxInkStrokeWidthPt)) {
            statusBar()->showMessage(QStringLiteral("换算后的线宽超出当前页可编辑范围。剪贴板仍保留原批注。"), 6500);
            return;
        }
        for (auto& point : stroke.points) {
            point.position = sourceToTarget.map(point.position);
        }
        bounds = bounds.united(inkStrokeBounds(stroke));
    }
    for (auto& box : boxes) {
        // Keep the text layout dimensions while positioning the center in the destination page.
        const QPointF center = sourceToTarget.map(box.rect.center());
        const QSizeF size = box.rect.size() * sizeScale;
        box.rect = QRectF(center - QPointF(size.width() / 2, size.height() / 2), size);
        box.fontSizePt *= sizeScale;
        box.rotationDegrees = std::remainder(box.rotationDegrees + pageRotation, qreal(360));
        if (!(size.width() >= 0.1 && size.width() <= 100'000 && size.height() >= 0.1 && size.height() <= 100'000 &&
              box.fontSizePt >= 1 && box.fontSizePt <= 1000)) {
            statusBar()->showMessage(QStringLiteral("换算后的文字框尺寸或字号超出当前页可编辑范围。剪贴板仍保留原批注。"), 6500);
            return;
        }
        bounds = bounds.united(textBoxBounds(box));
    }
    for (auto& shape : shapes) {
        const QPointF center = shapeCenter(shape);
        const QPointF targetCenter = sourceToTarget.map(center);
        shape.start = targetCenter + (shape.start - center) * sizeScale;
        shape.end = targetCenter + (shape.end - center) * sizeScale;
        shape.rotationDegrees = std::remainder(shape.rotationDegrees + pageRotation, qreal(360));
        shape.style.widthPt *= sizeScale;
        if (!(shape.style.widthPt >= MinInkStrokeWidthPt && shape.style.widthPt <= MaxInkStrokeWidthPt)) {
            statusBar()->showMessage(QStringLiteral("换算后的形状线宽超出当前页可编辑范围。剪贴板仍保留原批注。"), 6500);
            return;
        }
        bounds = bounds.united(shapeBounds(shape));
    }
    if (!bounds.isValid() || bounds.width() > paper.width() || bounds.height() > paper.height()) {
        statusBar()->showMessage(QStringLiteral("剪贴板中的批注放不进当前页，仍可粘贴到其他页。"), 6500);
        return;
    }
    const QPointF center = m_view->visiblePageCenterPdf(page);
    const qreal right = std::max(paper.left(), paper.right() - bounds.width());
    const qreal bottom = std::max(paper.top(), paper.bottom() - bounds.height());
    const QPointF targetOrigin(
        std::clamp(center.x() - bounds.width() / 2, paper.left(), right),
        std::clamp(center.y() - bounds.height() / 2, paper.top(), bottom));
    const QPointF offset = targetOrigin - bounds.topLeft();
    const auto positionFits = [](const QPointF& point) {
        return std::abs(point.x()) <= MaxInkCoordinate && std::abs(point.y()) <= MaxInkCoordinate;
    };
    QSet<QUuid> ids;
    for (auto& stroke : strokes) {
        stroke.id = QUuid::createUuid();
        stroke.locked = false;
        ids.insert(stroke.id);
        for (auto& point : stroke.points) {
            point.position += offset;
            if (!positionFits(point.position)) {
                statusBar()->showMessage(QStringLiteral("粘贴位置超出 PDF 坐标范围。"), 6500);
                return;
            }
        }
    }
    for (auto& box : boxes) {
        box.rect.translate(offset);
        if (!validTextBoxGeometry(box)) {
            statusBar()->showMessage(QStringLiteral("粘贴位置超出 PDF 坐标范围。"), 6500);
            return;
        }
        box.id = QUuid::createUuid();
        box.locked = false;
        ids.insert(box.id);
    }
    for (auto& shape : shapes) {
        shape.start += offset;
        shape.end += offset;
        if (!validShape(shape)) {
            statusBar()->showMessage(QStringLiteral("换算后的形状超出当前页可编辑范围，剪贴板仍保留原批注。"), 6500);
            return;
        }
        shape.id = QUuid::createUuid();
        shape.locked = false;
        ids.insert(shape.id);
    }

    const auto before = m_pageAnnotations.value(page);
    auto after = before;
    QUuid focus;
    if (!shapes.isEmpty()) focus = shapes.front().id;
    else if (!boxes.isEmpty()) focus = boxes.front().id;
    else focus = strokes.front().id;
    after.strokes.append(strokes);
    after.textBoxes.append(boxes);
    after.shapes.append(shapes);
    commitAnnotations(page, before, after, QStringLiteral("annotation-paste"), focus);
    if (!std::exchange(m_lastCommitAccepted, false)) return;
    m_view->updatePageAnnotations(page, after);
    m_view->selectPageObjects(page, ids);
    statusBar()->showMessage(QStringLiteral("已粘贴 %1 个批注。可拖动新选区。").arg(ids.size()), 4500);
}

bool MainWindow::isSingleUse(InkCanvas::Tool tool) const
{
    if (tool == InkCanvas::Tool::TextSelect) {
        const auto* review = activeReviewTool();
        return review && review->reviewSingleUse;
    }
    const auto preferences=effectiveToolPreferences();
    if (tool == InkCanvas::Tool::Pen) return preferences.penSingleUse;
    if (tool == InkCanvas::Tool::Highlighter) return preferences.highlighterSingleUse;
    if (tool == InkCanvas::Tool::ObjectEraser) return preferences.eraserSingleUse;
    if (tool == InkCanvas::Tool::TextBox) return preferences.textSingleUse;
    if (tool == InkCanvas::Tool::Note) return preferences.note.singleUse;
    if (const auto shape = InkCanvas::shapeKind(tool)) return preferences.shapeToolPreference(*shape).singleUse;
    return false;
}

qreal MainWindow::effectivePenWidth() const
{
    auto tools=m_preferences.tools;auto color=m_preferences.penColor;qreal width=m_preferences.penWidthPt;
    if(m_liveFavorite&&m_liveFavorite->active)propernotes::applyFavorite(*m_liveFavorite->active,tools,color,width);
    return width;
}

void MainWindow::beginPendingDefaultChange()
{
    m_liveFavorite->pendingDefaultChange=true;
}

bool MainWindow::finishPendingDefaultChange(bool success)
{
    const bool pending=std::exchange(m_liveFavorite->pendingDefaultChange,false);
    if(pending&&success&&!activeReviewTool()){clearFavoriteSelection();return true;}
    return false;
}

void MainWindow::rememberPersistentTool()
{
    const auto* review = activeReviewTool();
    if (!m_liveFavorite || (m_tool == InkCanvas::Tool::TextSelect && !review) || isSingleUse(m_tool)) return;
    FavoriteState::RuntimeTool state;
    state.tool=m_tool;
    state.snapshot=review ? *review : captureFavorite(m_tool,effectiveToolPreferences(),m_color,effectivePenWidth(),{},effectiveLassoSelection());
    state.snapshot.id=QUuid(); // Runtime default snapshots are not stored favorites.
    if(m_liveFavorite->active&&m_liveFavorite->active->tool==m_tool&&!m_liveFavorite->active->id.isNull())state.favorite=m_liveFavorite->active;
    auto& history=m_liveFavorite->persistent;
    for(qsizetype index=history.size();index>0;--index){
        const auto& old=history[index-1];
        const bool samePreset=(!old.favorite&&!state.favorite)||(old.favorite&&state.favorite&&old.favorite->id==state.favorite->id);
        if(old.tool==state.tool&&samePreset&&old.snapshot.markupKind==state.snapshot.markupKind&&
            old.snapshot.lassoSelection==state.snapshot.lassoSelection)history.removeAt(index-1);
    }
    history.append(std::move(state));
    if(history.size()>64)history.removeFirst();
}

void MainWindow::chooseTool(InkCanvas::Tool tool, bool userChoice)
{
    if (!m_preferences.canvas.showAnnotations && tool != InkCanvas::Tool::Pan && tool != InkCanvas::Tool::TextSelect) return;
    ++m_toolSerial;
    m_view->finishGesture();
    if (m_review && (m_tool != tool || (userChoice && activeReviewTool()))) m_review->reviewFeedback.clear();
    if(userChoice&&m_liveFavorite->active){clearFavoriteSelection();applyPreferences(m_preferences);}
    m_tool = tool;
    m_view->setTool(tool);
    syncStrokeStyleControls(effectiveToolPreferences(), effectivePenWidth());
    if(userChoice)rememberPersistentTool();
    updateToolUi();
    updateTextReviewUi();
}

void MainWindow::toolCompleted(InkCanvas::Tool tool, const QString&)
{
    const bool accepted = std::exchange(m_lastCommitAccepted, false);
    if (!accepted || m_tool != tool || !isSingleUse(tool)) return;
    const quint64 serial = m_toolSerial;
    QTimer::singleShot(0, this, [this, tool, serial] {
        if (m_toolSerial != serial || m_tool != tool || !isSingleUse(tool)) return;
        const auto* review = activeReviewTool();
        auto current=review ? *review : captureFavorite(m_tool,effectiveToolPreferences(),m_color,effectivePenWidth(),favoriteToolName(m_tool));
        current.id=QUuid();
        const auto activeId=m_liveFavorite->active?m_liveFavorite->active->id:QUuid();
        std::optional<FavoriteState::RuntimeTool> previous;
        for(auto it=m_liveFavorite->persistent.crbegin();it!=m_liveFavorite->persistent.crend();++it){
            const auto presetId=it->favorite?it->favorite->id:QUuid();
            if (it->tool == tool && presetId == activeId) {
                const bool sameTool = review ? it->snapshot.markupKind == review->markupKind
                    : favoriteToolsJson({it->snapshot}) == favoriteToolsJson({current});
                if (sameTool) continue;
            }
            previous=*it;break;
        }
        ++m_toolSerial;m_view->finishGesture();
        if(previous){m_liveFavorite->active=previous->favorite?previous->favorite:std::optional<FavoriteTool>(previous->snapshot);m_tool=previous->tool;}
        else{m_liveFavorite->active.reset();m_tool=InkCanvas::Tool::Pan;}
        if (const auto* restored = activeReviewTool()) m_review->kind = *restored->markupKind;
        applyPreferences(m_preferences);m_view->setTool(m_tool);updateToolUi();updateTextReviewUi();
    });
}

void MainWindow::updateToolUi()
{
    if (!m_lockAction) return;
    const bool wasUpdating = m_updatingUi; m_updatingUi = true;
    m_penAction->setChecked(m_tool == InkCanvas::Tool::Pen);
    m_highlighterAction->setChecked(m_tool == InkCanvas::Tool::Highlighter);
    m_eraserAction->setChecked(m_tool == InkCanvas::Tool::ObjectEraser);
    m_selectAction->setChecked(m_tool == InkCanvas::Tool::Select);
    const bool lasso = effectiveLassoSelection();
    m_selectAction->setText(lasso ? QStringLiteral("套索／移动") : QStringLiteral("框选／移动"));
    m_rectangleSelectAction->setChecked(!lasso);
    m_lassoSelectAction->setChecked(lasso);
    if (m_favoritesBar) m_favoritesBar->setLassoSelection(m_preferences.lassoSelection);
    m_textAction->setChecked(m_tool == InkCanvas::Tool::TextBox);
    m_noteAction->setChecked(m_tool == InkCanvas::Tool::Note);
    m_panAction->setChecked(m_tool == InkCanvas::Tool::Pan);
    const auto shape = InkCanvas::shapeKind(m_tool);
    m_shapeToolButton->setText(shape ? favoriteToolName(m_tool) : QStringLiteral("形状"));
    for (auto* action : m_shapeToolButton->menu()->actions()) action->setChecked(action->data().toInt() == int(m_tool));
    m_followAction->setChecked(m_preferences.tools.inputFollowsTool);
    m_editTextMarkupsAction->setVisible(m_tool == InkCanvas::Tool::Select || m_tool == InkCanvas::Tool::ObjectEraser);
    m_editTextMarkupsAction->setChecked(m_preferences.editTextMarkups);
    m_lockAction->setChecked(!isSingleUse(m_tool));
    const auto* review = activeReviewTool();
    m_view->setTextReviewActive(review != nullptr);
    updateObjectClipboardUi();
    const bool lockableReview = review && m_pageCount > 0 && !m_readOnly && !m_closingAll && !m_thumbnailBrowser && !m_settingsDialog;
    const bool lockableDrawingTool = m_preferencesWritable && (m_tool == InkCanvas::Tool::Pen ||
        m_tool == InkCanvas::Tool::Highlighter || m_tool == InkCanvas::Tool::ObjectEraser ||
        m_tool == InkCanvas::Tool::TextBox || m_tool == InkCanvas::Tool::Note || shape);
    m_lockAction->setEnabled(!m_preferencesBusy && !m_backupBusy && !m_fileBusy && (lockableReview || lockableDrawingTool));
    m_updatingUi = wasUpdating;
    if(m_favoritesBar){
        if (review)
            m_favoritesBar->setCurrentTool(*review);
        else
            m_favoritesBar->setCurrentTool(m_tool,effectiveToolPreferences(),m_color,effectivePenWidth(),lasso);
        m_favoritesBar->setActiveFavoriteId(m_liveFavorite->active&&m_liveFavorite->active->tool==m_tool?m_liveFavorite->active->id:QUuid());
    }
}

void MainWindow::viewChanged(const DocumentView::ViewState& state, const QString& reason)
{
    if (m_restoringView || !state.valid || m_pageCount < 1) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_viewHistoryIndex >= 0 && sameView(m_viewHistory[m_viewHistoryIndex], state)) return;
    ++m_viewHistoryRevision;
    const bool coalesce = m_viewHistoryIndex > 0 && m_viewHistoryIndex == m_viewHistory.size() - 1 &&
        reason == m_lastViewReason && (reason == QStringLiteral("scroll") || reason == QStringLiteral("zoom") ||
                                     reason == QStringLiteral("resize")) && now - m_lastViewChangeMs < 650;
    if (coalesce) m_viewHistory[m_viewHistoryIndex] = state;
    else {
        m_viewHistory.resize(m_viewHistoryIndex + 1);
        m_viewHistory.append(state);
        m_viewHistoryIndex = int(m_viewHistory.size()) - 1;
        trimViewHistory(m_viewHistory, m_viewHistoryIndex, m_preferences.viewHistoryLimit);
    }
    m_lastViewReason = reason; m_lastViewChangeMs = now;
    scheduleWorkspaceSave();
    updateUi();
}

QStringList MainWindow::viewHistoryLabels(int direction) const
{
    QStringList labels;
    if ((direction != -1 && direction != 1) || m_viewHistoryIndex < 0) return labels;
    for (int i = m_viewHistoryIndex + direction; i >= 0 && i < m_viewHistory.size(); i += direction) {
        const auto& destination = m_viewHistory.at(i);
        labels.append(viewDestinationLabel(destination, m_geometry.value(destination.page)));
    }
    return labels;
}

void MainWindow::trimViewHistories()
{
    ++m_viewHistoryRevision;
    trimViewHistory(m_viewHistory, m_viewHistoryIndex, m_preferences.viewHistoryLimit);
    for (const auto& tab : std::as_const(m_tabs))
        trimViewHistory(tab->viewHistory, tab->viewHistoryIndex, m_preferences.viewHistoryLimit);
}

void MainWindow::remapViewHistoryPages(int first, int delta)
{
    ++m_viewHistoryRevision;
    QVector<DocumentView::ViewState> remapped;
    remapped.reserve(m_viewHistory.size());
    int cursor = -1;
    for (int i = 0; i < m_viewHistory.size(); ++i) {
        auto state = m_viewHistory.at(i);
        if (state.page >= first) {
            if (delta < 0 && state.page < first - delta) continue;
            state.page += delta;
        }
        remapped.append(state);
        if (i <= m_viewHistoryIndex) cursor = int(remapped.size()) - 1;
    }
    m_viewHistory = std::move(remapped);
    m_viewHistoryIndex = cursor;
}

void MainWindow::navigateHistory(int direction)
{
    if (m_fileBusy || m_thumbnailBrowser || m_settingsDialog || m_closingAll) return;
    m_view->finishGesture();
    const int next = m_viewHistoryIndex + direction;
    if (next < 0 || next >= m_viewHistory.size()) return;
    ++m_viewHistoryRevision;
    m_viewHistoryIndex = next;
    m_restoringView = true;
    auto state = m_viewHistory[next];
    if (m_preferences.canvas.zoomLocked) {
        state.zoom = m_view->zoom();
        state.zoomMode = m_view->zoomMode();
    }
    m_view->restoreViewState(state);
    m_restoringView = false;
    m_lastViewReason.clear(); updateUi();scheduleWorkspaceSave();
    m_readingControls->revealHistory();
}

void MainWindow::goToPage(int page)
{
    if (!m_fileBusy && page >= 0 && page < m_pageCount) m_view->goToPage(page);
}
void MainWindow::requestRender() { m_view->setRenderingSuspended(false); m_sidebarPreviewTimer->start(); }
void MainWindow::changeZoom(qreal zoom, const QPointF& anchor) { if (!m_fileBusy) m_view->setZoom(zoom, anchor); }
void MainWindow::fitWidth() { if (!m_fileBusy) m_view->setZoomMode(DocumentView::ZoomMode::FitWidth); }

void MainWindow::requestPageRender(int page, qreal scale, quint64 id, int route)
{
    if (m_fileBusy || page < 0 || page >= m_pageCount) return;
    RenderedPage cachedRaster;
    QSize previewSize;
    if (route == 2) {
        const QSizeF display = m_geometry.at(page).displaySize;
        previewSize = QSize(qCeil(display.width() * scale), qCeil(display.height() * scale));
        cachedRaster = m_view->cachedPageRaster(page);
        if (cachedRaster.image.width() < previewSize.width() || cachedRaster.image.height() < previewSize.height())
            cachedRaster = {};
    }
    const QString key = QString::number(route) + QLatin1Char(':') + QString::number(id);
    auto ticket = std::make_shared<std::atomic_bool>(false);
    m_renderTickets.insert(key, ticket);
    const auto epoch = m_renderEpoch; const quint64 generation = epoch->load();
    const auto session = m_session; const QPointer<MainWindow> window(this);
    QMetaObject::invokeMethod(m_workerContext, [session, window, ticket, epoch, generation, page, scale, id, route, key,
                                              cachedRaster = std::move(cachedRaster), previewSize,
                                              showAnnotations = m_preferences.canvas.showAnnotations] {
        if (ticket->load() || epoch->load() != generation) return;
        RenderedPage result;
        try {
            if (cachedRaster && previewSize.isValid()) {
                result.image = cachedRaster.image.scaled(previewSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                if (result) {
                    result.pdfToImage = cachedRaster.pdfToImage * QTransform::fromScale(
                        qreal(previewSize.width()) / cachedRaster.image.width(),
                        qreal(previewSize.height()) / cachedRaster.image.height());
                }
            }
            if (!result) {
                if (session->document) result = session->document->renderPage(page, scale, showAnnotations);
                else result.error = QStringLiteral("文档不可用。");
            }
        } catch (...) { result.error = workerError(); }
        if (!window || ticket->load() || epoch->load() != generation) return;
        QMetaObject::invokeMethod(window.data(), [window, ticket, epoch, generation, page, scale, id, route, key, result = std::move(result)] {
            if (!window || ticket->load() || epoch->load() != generation) return;
            window->m_renderTickets.remove(key);
            if (route == 0) {
                if (result) window->m_view->deliverRenderedPage(page, scale, id, result);
                else window->m_view->deliverRenderFailure(page, id, result.error);
            } else if (route == 1) {
                if (!window->m_thumbnailBrowser) return;
                if (result) window->m_thumbnailBrowser->deliverRenderedPage(page, scale, id, result);
                else window->m_thumbnailBrowser->deliverRenderFailure(page, id, result.error);
            } else if (id == window->m_sidebarRequest && page == window->m_sidebarPendingPage) {
                window->m_sidebarRequestBusy = false;
                window->m_sidebarPendingPage = -1;
                window->m_sidebarReady.insert(page);
                if (result) {
                    QImage image = result.image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
                    QPainter painter(&image); painter.setWorldTransform(result.pdfToImage);
                    const auto annotations = window->m_preferences.canvas.showAnnotations
                        ? window->m_pageAnnotations.value(page) : PageAnnotations{};
                    for (const auto& markup : annotations.textMarkups) paintTextMarkup(painter, markup);
                    for (const auto& stroke : annotations.strokes) paintInkStroke(painter, stroke);
                    for (const auto& shape : annotations.shapes) paintShape(painter, shape);
                    for (const auto& text : annotations.textBoxes) paintTextBox(painter, text);
                    painter.end();
                    if (auto* item = window->m_pages->item(page)) {
                        item->setToolTip({});
                        item->setData(Qt::DecorationRole, QPixmap::fromImage(std::move(image)));
                    }
                    window->m_sidebarIcons.removeAll(page);
                    window->m_sidebarIcons.append(page);
                    qsizetype bytes = 0;
                    const QRect visible = window->m_pages->viewport()->rect();
                    for (qsizetype i = window->m_sidebarIcons.size(); i-- > 0;) {
                        const int candidate = window->m_sidebarIcons[i];
                        auto* item = window->m_pages->item(candidate);
                        if (!item) continue;
                        const auto pixmap = item->data(Qt::DecorationRole).value<QPixmap>();
                        const qsizetype cost = qsizetype(pixmap.width()) * pixmap.height() * 4;
                        if ((bytes + cost > 24 * 1024 * 1024 || window->m_sidebarIcons.size() - i > 128)
                            && !window->m_pages->visualItemRect(item).intersects(visible)) {
                            item->setData(Qt::DecorationRole, {});
                            window->m_sidebarReady.remove(candidate);
                            window->m_sidebarIcons.removeAt(i);
                        } else {
                            bytes += cost;
                        }
                    }
                } else if (auto* item = window->m_pages->item(page)) item->setToolTip(result.error);
                QTimer::singleShot(0, window.data(), [window] {
                    if (window && !window->m_sidebarPreviewTimer->isActive()) window->refreshSidebarPreview();
                });
            }
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void MainWindow::cancelPageRender(quint64 id, int route)
{
    const QString key = QString::number(route) + QLatin1Char(':') + QString::number(id);
    const auto ticket = m_renderTickets.take(key);
    if (ticket) ticket->store(true);
}

void MainWindow::cancelSidebarPreviewRequest()
{
    if (m_sidebarRequestBusy) cancelPageRender(m_sidebarRequest, 2);
    m_sidebarRequestBusy = false;
    m_sidebarPendingPage = -1;
}

void MainWindow::refreshSidebarPreview()
{
    if (m_fileBusy || !pagesPanelVisible() || m_pageCount < 1 || m_thumbnailBrowser) return;
    const QRect viewport = m_pages->viewport()->rect();
    if (viewport.isEmpty()) return;
    const auto rowRect = [this](int page) { return m_pages->visualRect(m_pages->model()->index(page, 0)); };
    if (m_sidebarRequestBusy) {
        if (rowRect(m_sidebarPendingPage).intersects(viewport)) return;
        cancelSidebarPreviewRequest();
    }

    // The flat list stays ordered for pages of different aspect ratios.
    int first = 0;
    int end = m_pageCount;
    while (first < end) {
        const int middle = first + (end - first) / 2;
        if (rowRect(middle).bottom() < viewport.top()) first = middle + 1;
        else end = middle;
    }

    for (int page = first; page < m_pageCount; ++page) {
        const QRect row = rowRect(page);
        if (row.top() > viewport.bottom()) break;
        if (m_sidebarReady.contains(page)) continue;
        if (!row.intersects(viewport)) continue;
        const QSizeF display = m_geometry.at(page).displaySize;
        if (display.width() <= 0 || display.height() <= 0) continue;
        m_sidebarPendingPage = page;
        m_sidebarRequestBusy = true;
        const qreal scale = m_pages->rasterScale(display);
        requestPageRender(page, std::nextafter(scale, qreal(0)), ++m_sidebarRequest, 2);
        return;
    }
}

void MainWindow::openPageOverview()
{
    if (m_fileBusy || m_backupBusy || m_preferencesBusy || m_thumbnailBrowser || m_pageCount < 1) return;
    m_view->finishGesture();
    const auto reading = m_view->captureViewState();
    const bool canAppend = canEditStructure();
    m_view->setRenderingSuspended(true);
    m_backupTimer->stop(); m_sidebarPreviewTimer->stop();
    cancelSidebarPreviewRequest();
    ThumbnailBrowser browser(this); m_thumbnailBrowser = &browser;
    browser.setDocument(m_geometry, m_preferences.canvas.showAnnotations ? m_pageAnnotations : QMap<int, PageAnnotations>{},
                        m_currentPage, canAppend);
    browser.setThumbnailWidth(m_preferences.tools.thumbnailSize);
    int target = -1;
    bool append = false;
    connect(&browser, &ThumbnailBrowser::pageActivated, &browser, [&target](int page) { target = page; });
    connect(&browser, &ThumbnailBrowser::appendPageRequested, &browser, [&append] { append = true; });
    connect(&browser, &ThumbnailBrowser::renderRequested, this, [this](int page, qreal scale, quint64 id) { requestPageRender(page, scale, id, 1); });
    connect(&browser, &ThumbnailBrowser::renderCancelled, this, [this](quint64 id) { cancelPageRender(id, 1); });
    browser.openAtPage(m_currentPage);
    browser.exec();
    const int thumbnailSize = browser.thumbnailWidth();
    m_thumbnailBrowser.clear();
    m_view->setRenderingSuspended(false);
    if (append) insertPaperPage(m_pageCount, m_pageCount - 1);
    else if (target >= 0) goToPage(target);
    else { m_restoringView = true; m_view->restoreViewState(reading); m_restoringView = false; }
    if (thumbnailSize != m_preferences.tools.thumbnailSize && m_preferencesWritable) {
        auto values = m_preferences; values.tools.thumbnailSize = thumbnailSize; persistPreferences(values);
    }
    m_sidebarPreviewTimer->start(); scheduleBackup(); updateUi();
}
} // namespace propernotes
