// SPDX-License-Identifier: GPL-3.0-only
#include "AnnotationListPane.h"

#include <QAction>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace propernotes {

AnnotationListPane::AnnotationListPane(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    layout->setContentsMargins(0, 0, 0, 0);
    m_filters = new QWidget(this);
    auto* filters = new QFormLayout(m_filters);
    filters->setContentsMargins(0, 0, 0, 0);
    filters->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_scope = new QComboBox;
    m_scope->addItem(QStringLiteral("整份 PDF"));
    m_scope->addItem(QStringLiteral("当前页"));
    m_scope->setAccessibleName(QStringLiteral("批注页面范围"));
    filters->addRow(QStringLiteral("范围"), m_scope);
    m_kind = new QComboBox;
    m_kind->addItem(QStringLiteral("全部类型"), -1);
    for (const Kind kind : {Kind::Pen, Kind::Highlighter, Kind::TextBox, Kind::Note, Kind::Highlight,
                           Kind::Underline, Kind::Squiggly, Kind::StrikeOut, Kind::Line,
                           Kind::Arrow, Kind::Rectangle, Kind::Ellipse})
        m_kind->addItem(kindName(kind), int(kind));
    m_kind->setAccessibleName(QStringLiteral("批注类型"));
    filters->addRow(QStringLiteral("类型"), m_kind);
    m_lockFilter = new QComboBox;
    m_lockFilter->addItems({QStringLiteral("全部状态"), QStringLiteral("已锁定"), QStringLiteral("未锁定")});
    m_lockFilter->setAccessibleName(QStringLiteral("批注锁定状态"));
    filters->addRow(QStringLiteral("锁定"), m_lockFilter);
    layout->addWidget(m_filters);
    m_compactMenu = new QToolButton(this);
    m_compactMenu->setText(QStringLiteral("筛选"));
    m_compactMenu->setAccessibleName(QStringLiteral("批注筛选和翻组"));
    m_compactMenu->setPopupMode(QToolButton::InstantPopup);
    m_compactMenu->setStyleSheet(QStringLiteral("QToolButton{padding:2px 4px;}"));
    m_compactMenu->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    auto* menu = new QMenu(m_compactMenu);
    m_compactMenu->setMenu(menu);
    layout->addWidget(m_compactMenu);
    m_compactMenu->hide();
    m_count = new QLabel;
    m_count->setTextFormat(Qt::PlainText);
    m_count->setWordWrap(true);
    m_count->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(m_count);
    m_list = new QListWidget;
    m_list->setAccessibleName(QStringLiteral("可定位的批注"));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    layout->addWidget(m_list, 1);
    m_empty = new QLabel;
    m_empty->setTextFormat(Qt::PlainText);
    m_empty->setWordWrap(true);
    m_empty->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_empty->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    layout->addWidget(m_empty, 1);
    m_paging = new QWidget(this);
    auto* paging = new QHBoxLayout(m_paging);
    paging->setContentsMargins(0, 0, 0, 0);
    m_previous = new QPushButton(QStringLiteral("上一组"));
    m_next = new QPushButton(QStringLiteral("下一组"));
    paging->addWidget(m_previous);
    paging->addWidget(m_next);
    layout->addWidget(m_paging);
    setupCompactMenu();

    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(120);
    connect(&m_refreshTimer, &QTimer::timeout, this, [this] {
        if (m_presented && isVisible()) rebuildRows(true);
    });
    const auto filterChanged = [this] {
        m_offset = 0;
        rebuildRows(false);
    };
    connect(m_scope, &QComboBox::currentIndexChanged, this, filterChanged);
    connect(m_kind, &QComboBox::currentIndexChanged, this, filterChanged);
    connect(m_lockFilter, &QComboBox::currentIndexChanged, this, filterChanged);
    connect(m_previous, &QPushButton::clicked, this, [this] {
        m_offset = std::max<qsizetype>(0, m_offset - EntriesPerGroup);
        rebuildRows(false);
    });
    connect(m_next, &QPushButton::clicked, this, [this] {
        if (m_offset + EntriesPerGroup < m_filtered.size()) m_offset += EntriesPerGroup;
        rebuildRows(false);
    });
    connect(m_list, &QListWidget::itemClicked, this,
        [this](QListWidgetItem* item) { activateRow(m_list->row(item)); });
    connect(m_list, &QListWidget::itemActivated, this,
        [this](QListWidgetItem* item) { activateRow(m_list->row(item)); });
    clearDocument();
}

QSize AnnotationListPane::minimumSizeHint() const
{
    return {48, m_compactMenu->sizeHint().height() + fontMetrics().height() + 8};
}

void AnnotationListPane::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const int fullWidth = std::max({180, m_filters->sizeHint().width(), m_paging->sizeHint().width()});
    const bool compact = width() < fullWidth || height() < std::max(220, m_filters->sizeHint().height() + 120);
    if (compact == m_compact) return;
    m_compact = compact;
    m_filters->setVisible(!compact);
    m_paging->setVisible(!compact);
    m_count->setVisible(!compact);
    m_compactMenu->setVisible(compact);
    m_list->setStyleSheet(compact ? QStringLiteral("QListWidget{padding:1px;} QListWidget::item{padding:3px 1px;margin:0;}") : QString());
    updateRowLabels();
    updateMessages();
}

void AnnotationListPane::setupCompactMenu()
{
    auto* menu = m_compactMenu->menu();
    const auto addChoices = [menu](const QString& label, QComboBox* combo) {
        auto* choices = menu->addMenu(label);
        for (int index = 0; index < combo->count(); ++index) {
            auto* action = choices->addAction(combo->itemText(index));
            action->setCheckable(true);
            QObject::connect(action, &QAction::triggered, combo, [combo, index] { combo->setCurrentIndex(index); });
        }
        QObject::connect(menu, &QMenu::aboutToShow, choices, [choices, label, combo] {
            choices->setTitle(QStringLiteral("%1 · %2").arg(label, combo->currentText()));
            const auto actions = choices->actions();
            for (int index = 0; index < actions.size(); ++index)
                actions.at(index)->setChecked(index == combo->currentIndex());
        });
    };
    addChoices(QStringLiteral("范围"), m_scope);
    addChoices(QStringLiteral("类型"), m_kind);
    addChoices(QStringLiteral("锁定"), m_lockFilter);
    menu->addSeparator();
    auto* count = menu->addAction(QString());
    count->setEnabled(false);
    connect(menu, &QMenu::aboutToShow, count, [this, count] { count->setText(m_count->text()); });
    for (auto* button : {m_previous, m_next}) {
        auto* action = menu->addAction(button->text());
        connect(menu, &QMenu::aboutToShow, action, [action, button] { action->setEnabled(button->isEnabled()); });
        connect(action, &QAction::triggered, button, &QPushButton::click);
    }
}

QString AnnotationListPane::kindName(Kind kind)
{
    switch (kind) {
    case Kind::Pen: return QStringLiteral("笔迹");
    case Kind::Highlighter: return QStringLiteral("自由荧光笔");
    case Kind::TextBox: return QStringLiteral("文字框");
    case Kind::Note: return QStringLiteral("便笺");
    case Kind::Highlight: return QStringLiteral("正文高亮");
    case Kind::Underline: return QStringLiteral("下划线");
    case Kind::Squiggly: return QStringLiteral("波浪线");
    case Kind::StrikeOut: return QStringLiteral("删除线");
    case Kind::Line: return QStringLiteral("直线");
    case Kind::Arrow: return QStringLiteral("箭头");
    case Kind::Rectangle: return QStringLiteral("矩形");
    case Kind::Ellipse: return QStringLiteral("椭圆");
    }
    return {};
}

QVector<AnnotationListPane::Entry> AnnotationListPane::pageEntries(int page, const PageAnnotations& annotations)
{
    QVector<Entry> entries;
    entries.reserve(annotations.strokes.size() + annotations.textBoxes.size()
        + annotations.textMarkups.size() + annotations.shapes.size());
    for (const auto& markup : annotations.textMarkups) {
        Kind kind = Kind::Highlight;
        switch (markup.kind) {
        case TextMarkupKind::Highlight: kind = Kind::Highlight; break;
        case TextMarkupKind::Underline: kind = Kind::Underline; break;
        case TextMarkupKind::Squiggly: kind = Kind::Squiggly; break;
        case TextMarkupKind::StrikeOut: kind = Kind::StrikeOut; break;
        }
        entries.append({page, markup.id, kind, {}, markup.locked});
    }
    for (const auto& stroke : annotations.strokes)
        entries.append({page, stroke.id, stroke.kind == InkStrokeKind::Highlighter ? Kind::Highlighter : Kind::Pen,
                        {}, stroke.locked});
    for (const auto& shape : annotations.shapes) {
        Kind kind = Kind::Line;
        switch (shape.kind) {
        case ShapeKind::Line: kind = Kind::Line; break;
        case ShapeKind::Arrow: kind = Kind::Arrow; break;
        case ShapeKind::Rectangle: kind = Kind::Rectangle; break;
        case ShapeKind::Ellipse: kind = Kind::Ellipse; break;
        }
        entries.append({page, shape.id, kind, {}, shape.locked});
    }
    for (const auto& box : annotations.textBoxes) {
        QString snippet = box.text.left(120).simplified();
        if (!snippet.isEmpty() && snippet.at(snippet.size() - 1).isHighSurrogate()) snippet.chop(1);
        if (box.text.size() > 120) snippet.append(QChar(0x2026));
        entries.append({page, box.id, box.isNote() ? Kind::Note : Kind::TextBox, std::move(snippet), box.locked});
    }
    return entries;
}

void AnnotationListPane::setDocument(const QMap<int, PageAnnotations>& annotations, int currentPage)
{
    m_refreshTimer.stop();
    m_entriesByPage.clear();
    for (auto it = annotations.cbegin(); it != annotations.cend(); ++it)
        m_entriesByPage.insert(it.key(), pageEntries(it.key(), it.value()));
    m_currentPage = currentPage;
    m_selectedPage = -1;
    m_selectedId = {};
    m_offset = 0;
    m_hasDocument = true;
    m_filtered.clear();
    {
        const QSignalBlocker blocked(m_list);
        m_list->clear();
    }
    m_count->clear();
    m_compactMenu->setEnabled(true);
    m_compactMenu->setToolTip(QStringLiteral("正在整理批注…"));
    m_empty->setText(QStringLiteral("正在整理批注…"));
    m_empty->setToolTip(m_empty->text());
    m_empty->show();
    m_list->hide();
    m_previous->setEnabled(false);
    m_next->setEnabled(false);
    scheduleRefresh();
}

void AnnotationListPane::updatePageAnnotations(int page, const PageAnnotations& annotations)
{
    if (!m_hasDocument || page < 0) return;
    m_entriesByPage.insert(page, pageEntries(page, annotations));
    if (m_scope->currentIndex() == 0 || page == m_currentPage) scheduleRefresh();
}

void AnnotationListPane::setCurrentPage(int page)
{
    if (m_currentPage == page) return;
    m_currentPage = page;
    if (m_scope->currentIndex() == 1) {
        m_offset = 0;
        scheduleRefresh();
    }
}

void AnnotationListPane::clearDocument()
{
    m_refreshTimer.stop();
    m_entriesByPage.clear();
    m_filtered.clear();
    m_currentPage = m_selectedPage = -1;
    m_selectedId = {};
    m_offset = 0;
    m_hasDocument = false;
    rebuildRows(false);
}

void AnnotationListPane::scheduleRefresh()
{
    m_dirty = true;
    if (m_presented && isVisible()) m_refreshTimer.start();
}

void AnnotationListPane::setAnnotationsVisible(bool visible)
{
    if (visible == m_annotationsVisible) return;
    m_annotationsVisible = visible;
    rebuildRows(false);
}

void AnnotationListPane::setPanelPresented(bool presented)
{
    m_presented = presented;
    if (!presented) m_refreshTimer.stop();
    else if (m_dirty) m_refreshTimer.start();
}

void AnnotationListPane::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_presented && m_dirty) rebuildRows(true);
}

void AnnotationListPane::rebuildRows(bool locateSelection)
{
    m_refreshTimer.stop();
    m_dirty = false;
    m_filtered.clear();
    const int kind = m_kind->currentData().toInt();
    const int lock = m_lockFilter->currentIndex();
    auto firstPage = m_entriesByPage.cbegin();
    auto endPage = m_entriesByPage.cend();
    if (m_scope->currentIndex() == 1) {
        firstPage = m_entriesByPage.constFind(m_currentPage);
        endPage = firstPage;
        if (endPage != m_entriesByPage.cend()) ++endPage;
    }
    for (auto it = firstPage; m_annotationsVisible && it != endPage; ++it) {
        for (const auto& entry : it.value()) {
            if (lock != 0 && entry.locked != (lock == 1)) continue;
            if (kind < 0 || kind == int(entry.kind)) m_filtered.append(entry);
        }
    }
    qsizetype selected = -1;
    for (qsizetype index = 0; index < m_filtered.size(); ++index) {
        const auto& entry = m_filtered[index];
        if (entry.page == m_selectedPage && entry.id == m_selectedId) {
            selected = index;
            break;
        }
    }
    if (locateSelection && selected >= 0) m_offset = selected / EntriesPerGroup * EntriesPerGroup;
    if (selected < 0) {
        m_selectedId = {};
        m_selectedPage = -1;
    }
    const qsizetype lastOffset = m_filtered.isEmpty() ? 0 : (m_filtered.size() - 1) / EntriesPerGroup * EntriesPerGroup;
    m_offset = std::clamp(m_offset, qsizetype(0), lastOffset);
    const qsizetype end = std::min(m_offset + EntriesPerGroup, m_filtered.size());
    const QSignalBlocker blocked(m_list);
    m_list->clear();
    for (qsizetype index = m_offset; index < end; ++index) {
        auto* item = new QListWidgetItem(m_list);
        if (index == selected) m_list->setCurrentItem(item);
    }
    updateRowLabels();
    m_scope->setEnabled(m_hasDocument);
    m_kind->setEnabled(m_hasDocument);
    m_lockFilter->setEnabled(m_hasDocument);
    m_compactMenu->setEnabled(m_hasDocument);
    m_previous->setEnabled(m_offset > 0);
    m_next->setEnabled(end < m_filtered.size());
    m_count->setText(m_filtered.isEmpty() ? QStringLiteral("0 条批注")
        : QStringLiteral("%1–%2 / %3 条批注").arg(m_offset + 1).arg(end).arg(m_filtered.size()));
    updateMessages();
    m_empty->setVisible(m_filtered.isEmpty());
    m_list->setVisible(!m_filtered.isEmpty());
}

void AnnotationListPane::updateRowLabels()
{
    for (int row = 0; row < m_list->count() && m_offset + row < m_filtered.size(); ++row) {
        const auto& entry = m_filtered.at(m_offset + row);
        const QString name = kindName(entry.kind);
        QString full = QStringLiteral("第 %1 页 · %2").arg(entry.page + 1).arg(name);
        if (entry.locked) full.append(QStringLiteral(" · 已锁定"));
        if (!entry.snippet.isEmpty()) full += QLatin1Char('\n') + entry.snippet;
        auto* item = m_list->item(row);
        item->setText(m_compact ? QStringLiteral("%1\n%2 页").arg(name).arg(entry.page + 1) : full);
        const QString html = full.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
        item->setToolTip(QStringLiteral("<qt>%1</qt>").arg(html));
        item->setData(Qt::AccessibleTextRole, full);
    }
}

void AnnotationListPane::updateMessages()
{
    const QString full = !m_hasDocument ? QStringLiteral("打开 PDF 后可查看批注。")
        : !m_annotationsVisible ? QStringLiteral("批注已隐藏. 可在阅读菜单恢复显示.")
        : m_count->text().isEmpty() ? QStringLiteral("正在整理批注…")
        : m_scope->currentIndex() == 1 ? QStringLiteral("当前页没有符合条件的批注。")
                                       : QStringLiteral("此 PDF 没有符合条件的批注。");
    m_empty->setToolTip(full);
    m_empty->setAccessibleDescription(full);
    if (!m_annotationsVisible || !m_compact || m_count->text().isEmpty()) m_empty->setText(full);
    else m_empty->setText(m_hasDocument ? QStringLiteral("无匹配批注") : QStringLiteral("请打开 PDF"));
    const QString status = QStringLiteral("%1 · %2 · %3\n%4").arg(m_scope->currentText(), m_kind->currentText(),
        m_lockFilter->currentText(), m_count->text());
    m_compactMenu->setToolTip(status);
    m_compactMenu->setAccessibleDescription(status);
}

void AnnotationListPane::activateRow(int row)
{
    const qsizetype index = m_offset + row;
    if (row < 0 || index < 0 || index >= m_filtered.size()) return;
    const auto entry = m_filtered[index];
    m_selectedPage = entry.page;
    m_selectedId = entry.id;
    Q_EMIT annotationActivated(entry.page, entry.id);
}

} // namespace propernotes
