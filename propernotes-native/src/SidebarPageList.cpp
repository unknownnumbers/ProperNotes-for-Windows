// SPDX-License-Identifier: GPL-3.0-only
#include "SidebarPageList.h"
#include <QEvent>
#include <QHBoxLayout>
#include <QPainter>
#include <QScrollBar>
#include <QScroller>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <algorithm>
#include <cmath>

namespace propernotes {
namespace {
constexpr int PageSizeRole = Qt::UserRole;
constexpr int Margin = 8;

QFont captionFont(QFont font)
{
    if (font.pointSizeF() > 0) font.setPointSizeF(std::max(7.0, font.pointSizeF() * 0.85));
    else if (font.pixelSize() > 0) font.setPixelSize(std::max(9, qRound(font.pixelSize() * 0.85)));
    return font;
}

class PageDelegate final : public QStyledItemDelegate {
public:
    explicit PageDelegate(SidebarPageList* list) : QStyledItemDelegate(list), m_list(list) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QSizeF points = index.data(PageSizeRole).toSizeF();
        const int width = m_list->viewport()->width();
        if (points.isEmpty()) {
            const auto* row = m_list->indexWidget(index);
            return {width, row ? row->sizeHint().height() : 76};
        }
        const int caption = QFontMetrics(captionFont(option.font)).height();
        return {width, m_list->paperSize(points).height() + caption + Margin * 2 + 4};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto points = index.data(PageSizeRole).toSizeF();
        if (points.isEmpty()) return;
        painter->save();
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        if (selected) painter->fillRect(option.rect, option.palette.highlight());
        const QSize size = m_list->paperSize(points);
        const QRect paper(option.rect.center().x() - size.width() / 2, option.rect.top() + Margin,
                          size.width(), size.height());
        painter->fillRect(paper, Qt::white);
        const QPixmap pixmap = qvariant_cast<QPixmap>(index.data(Qt::DecorationRole));
        if (!pixmap.isNull()) {
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->drawPixmap(paper, pixmap);
        }
        painter->setPen(option.palette.mid().color());
        painter->drawRect(paper.adjusted(0, 0, -1, -1));
        painter->setFont(captionFont(option.font));
        painter->setPen(selected ? option.palette.highlightedText().color() : option.palette.text().color());
        painter->drawText(QRect(option.rect.left(), paper.bottom() + 4, option.rect.width(), painter->fontMetrics().height()),
                          Qt::AlignCenter, index.data().toString());
        painter->restore();
    }
private:
    SidebarPageList* m_list;
};
}

SidebarPageList::SidebarPageList(QWidget* parent) : QListWidget(parent)
{
    // The delegate supplies the paper gutters. Keep the narrow viewport available for the image.
    setStyleSheet(QStringLiteral("QListWidget{padding:2px;}"));
    setItemDelegate(new PageDelegate(this));
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    QScroller::grabGesture(viewport(), QScroller::TouchGesture);
    m_resizeTimer.setSingleShot(true);
    m_resizeTimer.setInterval(70);
    connect(&m_resizeTimer, &QTimer::timeout, this, [this] {
        if (count()) {
            if (auto* row = itemWidget(item(count() - 1))) {
                if (auto* button = row->findChild<QToolButton*>()) {
                    const int textWidth = button->fontMetrics().horizontalAdvance(button->text());
                    button->setToolButtonStyle(viewport()->width() >= textWidth + button->iconSize().width() + 36
                        ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
                }
            }
        }
        doItemsLayout();
        if (m_keepBottom) verticalScrollBar()->setValue(verticalScrollBar()->maximum());
        else if (m_topIndex.isValid()) {
            scrollTo(m_topIndex, QAbstractItemView::PositionAtTop);
            const auto rect = visualRect(m_topIndex);
            auto* bar = verticalScrollBar();
            bar->setValue(bar->value() + rect.top() + qRound(rect.height() * m_topFraction));
        }
        m_topIndex = QModelIndex{};
        m_keepBottom = false;
        Q_EMIT previewSizeChanged();
    });
}

void SidebarPageList::addPage(int number, QSizeF points)
{
    auto* page = new QListWidgetItem(QString::number(number));
    page->setData(PageSizeRole, points);
    page->setData(Qt::AccessibleTextRole, QStringLiteral("第 %1 页").arg(number));
    addItem(page);
}

QSize SidebarPageList::minimumSizeHint() const
{
    // Thumbnails and the footer are scrollable; their content width does not set the dock minimum.
    return QSize(40, 32);
}

QSize SidebarPageList::paperSize(QSizeF points) const
{
    const int sideMargin = std::min(Margin, viewport()->width() / 12);
    const int width = std::max(1, viewport()->width() - 2 * sideMargin);
    const int height = std::min(qRound(width * 1.6), std::max(144, viewport()->height() - 58));
    return points.scaled(width, height, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1));
}

qreal SidebarPageList::rasterScale(QSizeF points) const
{
    const QSize size = paperSize(points);
    const qreal fit = std::min(size.width() / points.width(), size.height() / points.height());
    return std::min(fit * viewport()->devicePixelRatioF(), std::sqrt(524288.0 / (points.width() * points.height())));
}

QToolButton* SidebarPageList::addAppendRow(const QIcon& icon)
{
    auto* footer = new QListWidgetItem(this);
    footer->setFlags(Qt::ItemIsEnabled);
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(4, 14, 4, 18);
    auto* button = new QToolButton(row);
    button->setText(QStringLiteral("空白页"));
    button->setAccessibleName(QStringLiteral("在文档末尾插入空白页"));
    button->setToolTip(button->accessibleName());
    button->setIcon(icon);
    button->setIconSize(QSize(20, 20));
    button->setMinimumHeight(44);
    button->setStyleSheet(QStringLiteral("QToolButton{padding:0 3px;}"));
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    layout->addWidget(button, 0, Qt::AlignCenter);
    button->installEventFilter(this);
    setItemWidget(footer, row);
    m_keepBottom = false;
    m_topIndex = QModelIndex{};
    m_resizeTimer.start();
    return button;
}

bool SidebarPageList::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::FocusIn && qobject_cast<QToolButton*>(watched) && count())
        scrollToItem(item(count() - 1), QAbstractItemView::EnsureVisible);
    return QListWidget::eventFilter(watched, event);
}

void SidebarPageList::scheduleLayout()
{
    auto* bar = verticalScrollBar();
    if (!m_resizeTimer.isActive()) {
        m_resizeTimer.start();
        m_keepBottom = bar->maximum() > 0 && bar->value() == bar->maximum();
        m_topIndex = indexAt(QPoint(viewport()->width() / 2, 0));
        const auto rect = visualRect(m_topIndex);
        m_topFraction = rect.height() > 0 ? std::clamp(-qreal(rect.top()) / rect.height(), 0.0, 1.0) : 0.0;
    }
    m_resizeTimer.start();
}

bool SidebarPageList::viewportEvent(QEvent* event)
{
    if (event->type() == QEvent::Resize || event->type() == QEvent::DevicePixelRatioChange)
        scheduleLayout();
    return QListWidget::viewportEvent(event);
}

void SidebarPageList::changeEvent(QEvent* event)
{
    QListWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange ||
        event->type() == QEvent::DevicePixelRatioChange) scheduleLayout();
}
} // namespace propernotes
