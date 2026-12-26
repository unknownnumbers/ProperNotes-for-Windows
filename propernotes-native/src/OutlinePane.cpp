// SPDX-License-Identifier: GPL-3.0-only
#include "OutlinePane.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDropEvent>
#include <QFontMetrics>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace propernotes {
namespace {

constexpr int IdRole = Qt::UserRole;

quint64 itemId(const QTreeWidgetItem* item)
{
    return item ? item->data(0, IdRole).toULongLong() : 0;
}

QString replacementWarning(OutlineTargetKind kind)
{
    switch (kind) {
    case OutlineTargetKind::WholePage:
    case OutlineTargetKind::Unset:
        return {};
    case OutlineTargetKind::View:
        return QStringLiteral("原来的页内位置、缩放或布局将由整页跳转取代.");
    case OutlineTargetKind::Named:
        return QStringLiteral("此书签将不再跟随原命名目标. 其他引用该目标的书签和链接不变.");
    case OutlineTargetKind::Action:
        return QStringLiteral("此书签的原动作及后续动作将被替换. 其他书签和链接不变.");
    case OutlineTargetKind::Unknown:
        break;
    }
    return QStringLiteral("无法识别原目标. 替换后此书签只会跳转到指定页面.");
}

struct EntryLocation {
    OutlineTree* siblings = nullptr;
    qsizetype index = 0;
};

EntryLocation locate(OutlineTree& entries, quint64 id)
{
    for (qsizetype index = 0; index < entries.size(); ++index) {
        auto& entry = entries[index];
        if (entry.id == id) return {&entries, index};
        const auto nested = locate(entry.children, id);
        if (nested.siblings) return nested;
    }
    return {};
}

void buildItems(QTreeWidgetItem* parent, const OutlineTree& entries, const QHash<quint64, bool>& expanded,
                quint64 selectedId, QTreeWidgetItem*& selected)
{
    for (const auto& entry : entries) {
        auto* item = new QTreeWidgetItem(parent);
        const QString displayTitle = entry.title.isEmpty() ? QStringLiteral("未命名目录项") : entry.title;
        item->setText(0, displayTitle);
        item->setData(0, IdRole, entry.id);
        QString destination = entry.page >= 0 ? QStringLiteral("第 %1 页").arg(entry.page + 1) :
            QStringLiteral("此条目没有本 PDF 的页面跳转。");
        if (entry.destination && entry.destination->viewport)
            destination += QStringLiteral(" · 已记录视角");
        item->setToolTip(0, QStringLiteral("<p>%1<br>%2</p>").arg(displayTitle.toHtmlEscaped(), destination));
        buildItems(item, entry.children, expanded, selectedId, selected);
        item->setExpanded(expanded.value(entry.id, false));
        if (entry.id == selectedId) selected = item;
    }
}

} // namespace

class OutlinePane::TreeWidget final : public QTreeWidget {
public:
    explicit TreeWidget(OutlinePane* pane) : QTreeWidget(pane), m_pane(pane) {}

protected:
    void startDrag(Qt::DropActions supportedActions) override
    {
        m_draggedId = itemId(currentItem());
        m_dragGeneration = m_pane->m_generation;
        QTreeWidget::startDrag(supportedActions);
    }

    void dropEvent(QDropEvent* event) override
    {
        if (event->source() != this || dragDropMode() != InternalMove ||
            !(event->possibleActions() & Qt::MoveAction)) {
            event->ignore();
            return;
        }

        const auto* target = itemAt(event->position().toPoint());
        const quint64 targetId = itemId(target);
        DropPlace place = DropPlace::Root;
        if (target && dropIndicatorPosition() != OnViewport) {
            place = dropIndicatorPosition() == AboveItem ? DropPlace::Before :
                    dropIndicatorPosition() == BelowItem ? DropPlace::After : DropPlace::Child;
        }

        // Qt skips its own move for an accepted event and clears its drag state.
        // Only the worker's accepted PDF tree should change the visible items.
        event->setDropAction(Qt::MoveAction);
        event->accept();
        QTreeWidget::dropEvent(event);
        if (m_dragGeneration == m_pane->m_generation)
            m_pane->offerMove(m_draggedId, targetId, place);
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        if (event->key() == Qt::Key_F10 && event->modifiers() == Qt::ShiftModifier &&
            currentItem() && m_pane->m_writable) {
            event->accept();
            scrollToItem(currentItem());
            const auto visible = visualItemRect(currentItem()).intersected(viewport()->rect());
            if (!visible.isEmpty()) m_pane->openItemMenu(visible.center());
            return;
        }
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && currentItem()) {
            m_pane->activateEntry(itemId(currentItem()));
            event->accept();
            return;
        }
        QTreeWidget::keyPressEvent(event);
    }

private:
    OutlinePane* m_pane;
    quint64 m_draggedId = 0;
    quint64 m_dragGeneration = 0;
};

OutlinePane::OutlinePane(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    layout->setContentsMargins(4, 4, 4, 4);
    m_add = new QPushButton(QStringLiteral("添加目录项"), this);
    m_add->setAccessibleName(QStringLiteral("添加目录项"));
    m_add->setToolTip(QStringLiteral("添加目录项：记录当前页面、页内位置、缩放和布局"));
    m_add->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    layout->addWidget(m_add);

    m_tree = new TreeWidget(this);
    m_tree->setAccessibleName(QStringLiteral("PDF 目录"));
    m_tree->setHeaderHidden(true);
    m_tree->setRootIsDecorated(true);
    m_tree->setIndentation(14);
    m_tree->setUniformRowHeights(true);
    m_tree->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_tree->setStyleSheet(QStringLiteral("QTreeWidget::item{min-height:32px;}"));
    m_tree->header()->setMinimumSectionSize(1);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    m_tree->header()->setResizeContentsPrecision(80);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tree->setTextElideMode(Qt::ElideRight);
    m_tree->setAutoExpandDelay(650);
    m_tree->setDragDropOverwriteMode(false);
    m_tree->setDefaultDropAction(Qt::MoveAction);
    m_tree->setDropIndicatorShown(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(m_tree, 1);

    m_empty = new QLabel(this);
    m_empty->setTextFormat(Qt::PlainText);
    m_empty->setWordWrap(true);
    m_empty->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_empty->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    layout->addWidget(m_empty, 1);

    connect(m_add, &QPushButton::clicked, this, &OutlinePane::addRequested);
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        activateEntry(itemId(item));
    });
    connect(m_tree, &QWidget::customContextMenuRequested, this, &OutlinePane::openItemMenu);
    clearOutline();
}

QSize OutlinePane::minimumSizeHint() const
{
    return {48, m_add->sizeHint().height() + fontMetrics().height() + 12};
}

void OutlinePane::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const bool compact = width() < 150 || height() < 120;
    if (compact == m_compact) return;
    m_compact = compact;
    m_add->setText(compact ? QStringLiteral("添加") : QStringLiteral("添加目录项"));
    m_tree->setIndentation(compact ? 9 : 14);
    m_tree->setStyleSheet(compact ? QStringLiteral("QTreeWidget{padding:1px;} QTreeWidget::item{min-height:24px;}") :
                                    QStringLiteral("QTreeWidget::item{min-height:32px;}"));
    m_tree->header()->setSectionResizeMode(0, compact ? QHeaderView::ResizeToContents : QHeaderView::Stretch);
    m_tree->setHorizontalScrollBarPolicy(compact ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    updateEmptyMessage();
}

void OutlinePane::updateEmptyMessage()
{
    const QString full = m_hasDocument ? QStringLiteral("本 PDF 没有目录项。") : QStringLiteral("打开 PDF 后可查看目录。");
    m_empty->setText(m_compact ? (m_hasDocument ? QStringLiteral("目录为空") : QStringLiteral("请打开 PDF")) : full);
    m_empty->setToolTip(full);
    m_empty->setAccessibleDescription(full);
}

void OutlinePane::activateEntry(quint64 id)
{
    const auto location = locate(m_outline, id);
    if (!location.siblings) return;
    const auto& entry = location.siblings->at(location.index);
    if (entry.page >= 0) Q_EMIT entryActivated(entry);
}

void OutlinePane::setOutline(const OutlineTree& outline, bool writable)
{
    ++m_generation;
    m_outline = outline;
    m_hasDocument = true;
    const quint64 selectedId = itemId(m_tree->currentItem());
    const int scrollValue = m_tree->verticalScrollBar()->value();
    QHash<quint64, bool> expanded;
    for (QTreeWidgetItemIterator it(m_tree); *it; ++it) expanded.insert(itemId(*it), (*it)->isExpanded());

    const QSignalBlocker blocked(m_tree);
    m_tree->clear();
    QTreeWidgetItem* selected = nullptr;
    buildItems(m_tree->invisibleRootItem(), m_outline, expanded, selectedId, selected);
    if (selected) m_tree->setCurrentItem(selected);
    m_tree->verticalScrollBar()->setValue(scrollValue);
    m_tree->setVisible(!m_outline.isEmpty());
    m_empty->setVisible(m_outline.isEmpty());
    updateEmptyMessage();
    setWritable(writable);
}

void OutlinePane::clearOutline()
{
    ++m_generation;
    m_outline.clear();
    m_hasDocument = false;
    const QSignalBlocker blocked(m_tree);
    m_tree->clear();
    m_tree->hide();
    updateEmptyMessage();
    m_empty->show();
    setWritable(false);
}

void OutlinePane::setWritable(bool writable)
{
    m_writable = writable && m_hasDocument;
    m_add->setEnabled(m_writable);
    const auto mode = m_writable ? QAbstractItemView::InternalMove : QAbstractItemView::NoDragDrop;
    if (m_tree->dragDropMode() != mode) m_tree->setDragDropMode(mode);
}

void OutlinePane::openItemMenu(const QPoint& position)
{
    if (!m_writable) return;
    auto* item = m_tree->itemAt(position);
    if (!item) return;
    m_tree->setCurrentItem(item);
    const quint64 id = itemId(item);
    const quint64 generation = m_generation;
    QMenu menu(this);
    auto* rename = menu.addAction(QStringLiteral("重命名…"));
    auto* retarget = menu.addAction(QStringLiteral("修改目标页..."));
    auto* remove = menu.addAction(item->childCount() == 0 ? QStringLiteral("删除目录项") :
                                                             QStringLiteral("删除此项及子项"));
    const auto* chosen = menu.exec(m_tree->viewport()->mapToGlobal(position));
    if (!chosen || !m_writable || generation != m_generation) return;

    OutlineTree proposed = m_outline;
    const auto entry = locate(proposed, id);
    if (!entry.siblings) return;
    QString description;
    if (chosen == rename) {
        auto& title = (*entry.siblings)[entry.index].title;
        bool ok = false;
        const QString replacement = QInputDialog::getText(this, QStringLiteral("重命名目录项"), QStringLiteral("标题"),
            QLineEdit::Normal, title, &ok).trimmed();
        if (!ok || title == replacement || !m_writable || generation != m_generation) return;
        if (replacement.isEmpty() || replacement.size() > MaxOutlineTitleLength) {
            QMessageBox::information(this, QStringLiteral("重命名目录项"),
                QStringLiteral("请输入标题，最多 %1 个字符。").arg(MaxOutlineTitleLength));
            return;
        }
        title = replacement;
        description = QStringLiteral("将目录项重命名为“%1”").arg(title.simplified());
    } else if (chosen == retarget) {
        Q_EMIT targetChangeRequested(entry.siblings->at(entry.index));
        return;
    } else if (chosen == remove) {
        description = QStringLiteral("删除目录项“%1”").arg((*entry.siblings)[entry.index].title.simplified());
        entry.siblings->removeAt(entry.index);
    }
    Q_EMIT outlineEdited(proposed, description);
}

std::optional<int> OutlinePane::chooseTargetPage(const OutlineEntry& entry, int currentPage, int pageCount)
{
    if (!m_writable || !entry.id || pageCount < 1) return {};
    const auto generation = m_generation;
    const bool local = entry.page >= 0 && entry.page < pageCount;
    const bool hasCurrent = currentPage >= 0 && currentPage < pageCount;
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("修改书签目标页"));
    auto* form = new QFormLayout(&dialog);
    const auto plainLabel = [&](const QString& text) {
        auto* label = new QLabel(&dialog);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        label->setText(text);
        return label;
    };
    const QString title = entry.title.isEmpty() ? QStringLiteral("未命名目录项") : entry.title.simplified();
    auto* name = plainLabel(dialog.fontMetrics().elidedText(title, Qt::ElideMiddle, 290));
    name->setAccessibleName(title);
    form->addRow(QStringLiteral("书签"), name);
    form->addRow(QStringLiteral("原目标"), plainLabel(local ? QStringLiteral("第 %1 页").arg(entry.page + 1)
                                                          : QStringLiteral("没有可定位的本文页码")));

    // Validate the entire input. A spin box may silently restore or clamp an
    // invalid number on focus loss before the user presses Apply.
    auto* page = new QLineEdit(&dialog);
    page->setAccessibleName(QStringLiteral("目标页码"));
    page->setInputMethodHints(Qt::ImhDigitsOnly);
    page->setPlaceholderText(QStringLiteral("1 至 %1").arg(pageCount));
    if (local || hasCurrent) page->setText(QString::number((local ? entry.page : currentPage) + 1));
    auto* pageRow = new QHBoxLayout;
    pageRow->addWidget(page, 1);
    pageRow->addWidget(plainLabel(QStringLiteral("共 %1 页").arg(pageCount)));
    if (hasCurrent) {
        auto* useCurrent = new QPushButton(QStringLiteral("使用当前页 (%1)").arg(currentPage + 1), &dialog);
        useCurrent->setAutoDefault(false);
        pageRow->addWidget(useCurrent);
        connect(useCurrent, &QPushButton::clicked, &dialog, [page, currentPage] {
            page->setText(QString::number(currentPage + 1));
            page->setFocus();
            page->selectAll();
        });
    }
    form->addRow(QStringLiteral("目标页"), pageRow);
    auto* hint = plainLabel(QString());
    form->addRow(hint);
    QCheckBox* confirm = nullptr;
    const auto warning = replacementWarning(entry.targetKind);
    if (!warning.isEmpty()) {
        form->addRow(plainLabel(warning));
        confirm = new QCheckBox(QStringLiteral("确认替换此书签的原目标"), &dialog);
        confirm->setAccessibleDescription(warning);
        form->addRow(confirm);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto* apply = buttons->button(QDialogButtonBox::Ok);
    apply->setText(QStringLiteral("应用"));
    apply->setDefault(true);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    form->addRow(buttons);

    const auto targetPage = [page, pageCount] {
        const auto value = page->text().trimmed();
        if (value.isEmpty() || !std::all_of(value.cbegin(), value.cend(), [](QChar c) {
                return c >= QLatin1Char('0') && c <= QLatin1Char('9');
            })) return -1;
        bool ok = false;
        const int number = value.toInt(&ok);
        return ok && number > 0 && number <= pageCount ? number - 1 : -1;
    };
    const auto refresh = [&] {
        const int target = targetPage();
        const bool unchanged = target == entry.page && entry.targetKind == OutlineTargetKind::WholePage;
        if (target < 0) hint->setText(QStringLiteral("请输入 1 至 %1 之间的整数.").arg(pageCount));
        else if (unchanged) hint->setText(QStringLiteral("书签已指向该页的整页视图."));
        else hint->setText(QStringLiteral("将此书签改为跳转到第 %1 页的整页视图.").arg(target + 1));
        apply->setEnabled(target >= 0 && !unchanged && (!confirm || confirm->isChecked()));
    };
    connect(page, &QLineEdit::textChanged, &dialog, refresh);
    if (confirm) connect(confirm, &QCheckBox::toggled, &dialog, refresh);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    refresh();
    dialog.resize(420, dialog.sizeHint().height());
    page->setFocus();
    page->selectAll();
    if (dialog.exec() != QDialog::Accepted || !apply->isEnabled() || !m_writable || generation != m_generation)
        return {};
    return targetPage();
}

void OutlinePane::offerMove(quint64 sourceId, quint64 targetId, DropPlace place)
{
    if (!m_writable || sourceId == 0) return;
    OutlineTree proposed = m_outline;
    const auto source = locate(proposed, sourceId);
    if (!source.siblings) return;
    auto moved = source.siblings->takeAt(source.index);
    const QString description = QStringLiteral("移动目录项“%1”").arg(moved.title.simplified());
    if (place == DropPlace::Root) {
        proposed.append(std::move(moved));
    } else {
        // Looking up the destination after removing the source rejects drops
        // onto the dragged subtree and gives the shifted sibling index.
        const auto target = locate(proposed, targetId);
        if (!target.siblings) return;
        if (place == DropPlace::Child)
            (*target.siblings)[target.index].children.append(std::move(moved));
        else
            target.siblings->insert(target.index + (place == DropPlace::After ? 1 : 0), std::move(moved));
    }
    if (proposed != m_outline) Q_EMIT outlineEdited(proposed, description);
}

} // namespace propernotes
