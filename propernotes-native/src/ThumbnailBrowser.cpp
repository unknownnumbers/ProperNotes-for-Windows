// SPDX-License-Identifier: GPL-3.0-only
#include "ThumbnailBrowser.h"
#include "ToolIcon.h"

#include <QAbstractTableModel>
#include <QHideEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QTableView>
#include <QHeaderView>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QScroller>
#include <QShowEvent>
#include <QSlider>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace propernotes {
namespace {
constexpr qint64 ThumbnailCacheBytes = 24LL * 1024 * 1024;
constexpr int MaximumThumbnails = 1024;
constexpr int AppendTopGap = 32;
constexpr int AppendBottomGap = 20;

QFont thumbnailCaptionFont(QFont font)
{
    if (font.pointSizeF() > 0) font.setPointSizeF(std::max(7.0, font.pointSizeF() * 0.85));
    else if (font.pixelSize() > 0) font.setPixelSize(std::max(9, qRound(font.pixelSize() * 0.85)));
    return font;
}
}

class ThumbnailPageModel final : public QAbstractTableModel {
public:
    explicit ThumbnailPageModel(ThumbnailBrowser* browser) : QAbstractTableModel(browser), m_browser(browser) {}

    int rowCount(const QModelIndex& parent = {}) const override
    {
        const int pages = int(m_browser->m_pages.size());
        return parent.isValid() || !pages ? 0 : (pages + m_columns - 1) / m_columns + 1;
    }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : m_columns; }
    int pageFor(const QModelIndex& idx) const
    {
        if (!idx.isValid()) return -1;
        const int page = idx.row() * m_columns + idx.column();
        return page < m_browser->m_pages.size() ? page : -1;
    }
    QModelIndex pageIndex(int page) const { return index(page / m_columns, page % m_columns); }
    Qt::ItemFlags flags(const QModelIndex& idx) const override
    {
        if (pageFor(idx) >= 0) return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
        if (idx.isValid() && idx.row() == rowCount() - 1 && idx.column() == 0) return Qt::ItemIsEnabled;
        return Qt::NoItemFlags;
    }
    QVariant data(const QModelIndex& idx, int role) const override
    {
        const int page = pageFor(idx);
        if (page < 0) return {};
        if (role == Qt::DisplayRole) return QString::number(page + 1);
        if (role == Qt::AccessibleTextRole) return QStringLiteral("第 %1 页").arg(page + 1);
        return {};
    }
    void setColumns(int columns)
    {
        beginResetModel();
        m_columns = columns;
        endResetModel();
    }
    void replacePages(const QVector<PageGeometry>& pages, const QMap<int, PageAnnotations>& annotations)
    {
        beginResetModel();
        m_browser->m_pages = pages;
        m_browser->m_annotations = annotations;
        endResetModel();
    }
    void imageChanged(int page)
    {
        if (page >= 0 && page < m_browser->m_pages.size()) Q_EMIT dataChanged(pageIndex(page), pageIndex(page));
    }
private:
    ThumbnailBrowser* m_browser;
    int m_columns = 1;
};

class ThumbnailDelegate final : public QStyledItemDelegate {
public:
    explicit ThumbnailDelegate(ThumbnailBrowser* browser) : QStyledItemDelegate(browser), m_browser(browser) {}
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    { return m_browser->cellSize(); }
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const int page = m_browser->m_model->pageFor(index);
        if (page < 0 || page >= m_browser->m_pages.size())
            return;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QRectF cell = QRectF(option.rect).adjusted(8, 8, -8, -8);
        if (option.state.testFlag(QStyle::State_Selected)) {
            painter->setPen(QPen(option.palette.highlight().color(), 2));
            painter->setBrush(option.palette.highlight().color().lighter(180));
            painter->drawRoundedRect(cell, 6, 6);
        }
        const int caption = m_browser->captionHeight();
        const QRectF available = cell.adjusted(8, 8, -8, -(caption + 8));
        const QSizeF points = m_browser->m_pages[page].displaySize;
        const qreal ratio = std::min(std::min(available.width(), qreal(m_browser->m_thumbnailWidth)) / std::max(qreal(1), points.width()),
                                    available.height() / std::max(qreal(1), points.height()));
        const QSizeF paperSize = points * ratio;
        const QRectF paper(QPointF(available.center().x() - paperSize.width() / 2,
                                  available.center().y() - paperSize.height() / 2), paperSize);
        painter->setPen(QColor("#b6bdc7"));
        painter->setBrush(Qt::white);
        painter->drawRect(paper);
        const auto cached = m_browser->m_cache.constFind(page);
        if (cached != m_browser->m_cache.cend() && cached->page) {
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->drawImage(paper, cached->page.image);
            painter->save();
            painter->setClipRect(paper);
            painter->translate(paper.topLeft());
            painter->scale(paper.width() / cached->page.image.width(), paper.height() / cached->page.image.height());
            painter->setWorldTransform(cached->page.pdfToImage, true);
            const auto annotations = m_browser->m_annotations.constFind(page);
            if (annotations != m_browser->m_annotations.cend()) {
                for (const auto& markup : annotations->textMarkups)
                    paintTextMarkup(*painter, markup);
                for (const auto& stroke : annotations->strokes)
                    paintInkStroke(*painter, stroke);
                for (const auto& shape : annotations->shapes)
                    paintShape(*painter, shape);
                for (const auto& text : annotations->textBoxes)
                    paintTextBox(*painter, text);
            }
            painter->restore();
        } else {
            painter->setPen(QColor("#737d8a"));
            painter->drawText(paper, Qt::AlignCenter,
                m_browser->m_failed.contains(page) ? QStringLiteral("Unavailable") : QStringLiteral("..."));
        }
        painter->setFont(thumbnailCaptionFont(option.font));
        painter->setPen(option.palette.text().color());
        painter->drawText(QRectF(cell.left(), cell.bottom() - caption - 4, cell.width(), caption), Qt::AlignCenter,
                          QStringLiteral("%1").arg(page + 1));
        painter->restore();
    }
private:
    ThumbnailBrowser* m_browser;
};

ThumbnailBrowser::ThumbnailBrowser(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("ProperNotes - All pages"));
    setModal(true);
    auto* layout = new QVBoxLayout(this);
    auto* controls = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("All pages"), this);
    controls->addWidget(title);
    controls->addStretch();
    controls->addWidget(new QLabel(QStringLiteral("Thumbnail size"), this));
    m_slider = new QSlider(Qt::Horizontal, this);
    m_slider->setRange(80, 280);
    m_slider->setValue(m_thumbnailWidth);
    m_slider->setFixedWidth(220);
    m_slider->setAccessibleName(QStringLiteral("Thumbnail size"));
    controls->addWidget(m_slider);
    m_sizeLabel = new QLabel(QStringLiteral("%1 px").arg(m_thumbnailWidth), this);
    m_sizeLabel->setMinimumWidth(55);
    controls->addWidget(m_sizeLabel);
    auto* close = new QPushButton(QStringLiteral("Return (Esc)"), this);
    controls->addWidget(close);
    layout->addLayout(controls);
    m_list = new QTableView(this);
    m_list->setShowGrid(false);
    m_list->setTabKeyNavigation(false);
    m_list->horizontalHeader()->hide();
    m_list->verticalHeader()->hide();
    m_list->horizontalHeader()->setMinimumSectionSize(1);
    m_list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_list->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->verticalHeader()->setDefaultSectionSize(cellSize().height());
    m_model = new ThumbnailPageModel(this);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new ThumbnailDelegate(this));
    m_list->viewport()->installEventFilter(this);
    QScroller::grabGesture(m_list->viewport(), QScroller::TouchGesture);
    layout->addWidget(m_list, 1);
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(25);
    connect(&m_refreshTimer, &QTimer::timeout, this, &ThumbnailBrowser::refreshVisible);
    connect(m_slider, &QSlider::valueChanged, this, &ThumbnailBrowser::setThumbnailWidth);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_list->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { m_refreshTimer.start(); });
    const auto activate = [this](const QModelIndex& index) {
        const int page = m_model->pageFor(index);
        if (isVisible() && page >= 0) {
            Q_EMIT pageActivated(page);
            accept();
        }
    };
    connect(m_list, &QTableView::clicked, this, activate);
    connect(m_list, &QTableView::activated, this, activate);
}

void ThumbnailBrowser::installAppendRow()
{
    const int row = m_model->rowCount() - 1;
    if (row < 0) return;
    if (m_model->columnCount() > 1) m_list->setSpan(row, 0, 1, m_model->columnCount());
    auto* footer = new QWidget;
    auto* layout = new QHBoxLayout(footer);
    layout->setContentsMargins(4, AppendTopGap, 4, AppendBottomGap);
    m_append = new QPushButton(uiIcon(QStringLiteral("plus"), palette()), QStringLiteral("添加空白页"), footer);
    m_append->setIconSize(QSize(20, 20));
    m_append->setMinimumHeight(44);
    m_append->setAutoDefault(false);
    m_append->setToolTip(QStringLiteral("在文档末尾插入空白页"));
    m_append->setEnabled(m_canAppend);
    layout->addWidget(m_append, 0, Qt::AlignCenter);
    m_list->setIndexWidget(m_model->index(row, 0), footer);
    m_list->setRowHeight(row, footer->sizeHint().height());
    m_append->installEventFilter(this);
    QWidget::setTabOrder(m_list, m_append);
    connect(m_append, &QPushButton::clicked, this, [this] {
        Q_EMIT appendPageRequested();
        accept();
    });
}

void ThumbnailBrowser::layoutGrid(bool force)
{
    const int columns = std::max(1, m_list->viewport()->width() / cellSize().width());
    if (!force && columns == m_model->columnCount() &&
        m_list->verticalHeader()->defaultSectionSize() == cellSize().height()) return;
    const int selected = m_model->pageFor(m_list->currentIndex());
    auto* scroll = m_list->verticalScrollBar();
    const bool atEnd = scroll->maximum() && scroll->value() == scroll->maximum();
    const int top = std::max(0, m_list->rowAt(0)) * m_model->columnCount();
    m_list->clearSpans();
    const int previousFooter = m_model->rowCount() - 1;
    if (previousFooter >= 0)
        m_list->setRowHeight(previousFooter, m_list->verticalHeader()->defaultSectionSize());
    if (columns != m_model->columnCount()) m_model->setColumns(columns);
    m_list->verticalHeader()->setDefaultSectionSize(cellSize().height());
    if (!m_pages.isEmpty()) {
        installAppendRow();
        if (selected >= 0) m_list->setCurrentIndex(m_model->pageIndex(selected));
        m_list->doItemsLayout();
        if (atEnd) scroll->setValue(scroll->maximum());
        else if (top < m_pages.size()) m_list->scrollTo(m_model->pageIndex(top), QAbstractItemView::PositionAtTop);
    }
}

QSize ThumbnailBrowser::cellSize() const
{ return {m_thumbnailWidth + 32, int(std::ceil(m_thumbnailWidth * 1.42)) + 36 + captionHeight()}; }

int ThumbnailBrowser::captionHeight() const
{ return QFontMetrics(thumbnailCaptionFont(font())).height() + 8; }

void ThumbnailBrowser::setDocument(const QVector<PageGeometry>& pages, const QMap<int, PageAnnotations>& annotations,
                                   int currentPage, bool canAppend)
{
    cancelRequest();
    m_cache.clear();
    m_failed.clear();
    m_wanted.clear();
    m_canAppend = canAppend;
    if (const int oldFooter = m_model->rowCount() - 1; oldFooter >= 0)
        m_list->setRowHeight(oldFooter, m_list->verticalHeader()->defaultSectionSize());
    m_model->replacePages(pages, annotations);
    layoutGrid(true);
    if (currentPage >= 0 && currentPage < pages.size())
        m_list->setCurrentIndex(m_model->pageIndex(currentPage));
    m_refreshTimer.start(0);
}

void ThumbnailBrowser::openAtPage(int page)
{
    if (page >= 0 && page < m_pages.size())
        m_list->setCurrentIndex(m_model->pageIndex(page));
    showFullScreen();
    QTimer::singleShot(0, this, [this] {
        layoutGrid();
        m_list->scrollTo(m_list->currentIndex(), QAbstractItemView::PositionAtCenter);
        refreshVisible();
        m_list->setFocus();
    });
}

void ThumbnailBrowser::setThumbnailWidth(int width)
{
    width = std::clamp(width, 80, 280);
    if (width == m_thumbnailWidth)
        return;
    m_thumbnailWidth = width;
    m_slider->setValue(width);
    m_sizeLabel->setText(QStringLiteral("%1 px").arg(width));
    cancelRequest();
    m_failed.clear();
    layoutGrid(true);
    m_refreshTimer.start(0);
    Q_EMIT thumbnailWidthChanged(width);
}

qreal ThumbnailBrowser::rasterScaleFor(int page) const
{
    const QSizeF points = m_pages[page].displaySize;
    return std::max(qreal(0.00001), std::min({
        m_thumbnailWidth * devicePixelRatioF() / std::max(qreal(1), points.width()),
        m_thumbnailWidth * 1.42 * devicePixelRatioF() / std::max(qreal(1), points.height()),
        std::sqrt(std::min(350000.0, qreal(ThumbnailCacheBytes) * 0.85
            / (4 * std::max(1, int(m_wanted.size())))) / std::max(qreal(1), points.width() * points.height()))}));
}

void ThumbnailBrowser::refreshVisible()
{
    if (!isVisible() || m_pages.isEmpty())
        return;
    const QSize grid = cellSize();
    layoutGrid();
    const int count = int(m_pages.size());
    const int columns = m_model->columnCount();
    const int offset = m_list->verticalScrollBar()->value();
    const int firstRow = std::max(0, offset / grid.height() - 1);
    const int rowCount = m_list->viewport()->height() / grid.height() + 4;
    const int first = std::min(count, firstRow * columns);
    const int last = std::min(count, (firstRow + rowCount) * columns);
    const int centerRow = (offset + m_list->viewport()->height() / 2) / grid.height();
    m_priorityPage = qBound(first, centerRow * columns + columns / 2, std::max(first, last - 1));
    m_wanted.clear();
    // Model rows are lightweight; only visible and adjacent images are requested.
    for (int page = first; page < last; ++page)
        m_wanted.insert(page);
    if (m_wanted.size() > MaximumThumbnails) {
        QVector<int> candidates(m_wanted.cbegin(), m_wanted.cend());
        std::sort(candidates.begin(), candidates.end(), [this](int a, int b) {
            return std::abs(a - m_priorityPage) < std::abs(b - m_priorityPage);
        });
        m_wanted.clear();
        for (int i = 0; i < MaximumThumbnails; ++i)
            m_wanted.insert(candidates[i]);
    }
    for (int page : std::as_const(m_wanted))
        if (auto cached = m_cache.find(page); cached != m_cache.end())
            cached->used = ++m_clock;
    if (m_requestId && !m_wanted.contains(m_requestPage))
        cancelRequest();
    trimCache();
    requestNext();
}

void ThumbnailBrowser::requestNext()
{
    if (!isVisible() || m_requestId || m_wanted.isEmpty())
        return;
    int next = -1;
    int nearest = std::numeric_limits<int>::max();
    for (int page : m_wanted) {
        const auto cached = m_cache.constFind(page);
        const qreal scale = rasterScaleFor(page);
        if (m_failed.contains(page) || (cached != m_cache.cend() && cached->scale >= scale * 0.90 && cached->scale <= scale * 1.6))
            continue;
        if (std::abs(page - m_priorityPage) < nearest) {
            nearest = std::abs(page - m_priorityPage);
            next = page;
        }
    }
    if (next >= 0) {
        m_requestPage = next;
        m_requestScale = rasterScaleFor(next);
        m_requestId = ++m_nextRequest;
        Q_EMIT renderRequested(next, m_requestScale, m_requestId);
    }
}

void ThumbnailBrowser::cancelRequest()
{
    if (m_requestId) {
        const quint64 id = m_requestId;
        m_requestId = 0;
        m_requestPage = -1;
        Q_EMIT renderCancelled(id);
    }
}

void ThumbnailBrowser::deliverRenderedPage(int page, qreal scale, quint64 requestId, const RenderedPage& result)
{
    if (!requestId || requestId != m_requestId || page != m_requestPage || page < 0 || page >= m_pages.size())
        return;
    if (!result || result.image.sizeInBytes() > ThumbnailCacheBytes || !std::isfinite(scale) || scale <= 0
        || !qFuzzyCompare(scale, m_requestScale)) {
        deliverRenderFailure(page, requestId, result.error);
        return;
    }
    m_requestId = 0;
    m_requestPage = -1;
    m_cache[page] = {result, scale, ++m_clock};
    m_failed.remove(page);
    m_model->imageChanged(page);
    trimCache();
    requestNext();
}

void ThumbnailBrowser::deliverRenderFailure(int page, quint64 requestId, const QString&)
{
    if (!requestId || requestId != m_requestId || page != m_requestPage)
        return;
    m_requestId = 0;
    m_requestPage = -1;
    m_failed.insert(page);
    m_model->imageChanged(page);
    requestNext();
}

void ThumbnailBrowser::trimCache()
{
    qint64 bytes = 0;
    for (const auto& cached : std::as_const(m_cache))
        bytes += cached.page.image.sizeInBytes();
    while (bytes > ThumbnailCacheBytes || m_cache.size() > MaximumThumbnails) {
        int victim = -1;
        bool victimWanted = true;
        quint64 oldest = std::numeric_limits<quint64>::max();
        for (auto it = m_cache.cbegin(); it != m_cache.cend(); ++it) {
            const bool wanted = m_wanted.contains(it.key());
            if (victim < 0 || (victimWanted && !wanted) || (victimWanted == wanted && it->used < oldest)) {
                victim = it.key(); victimWanted = wanted; oldest = it->used;
            }
        }
        if (victim < 0)
            break;
        bytes -= m_cache[victim].page.image.sizeInBytes();
        m_cache.remove(victim);
        m_model->imageChanged(victim);
    }
}

bool ThumbnailBrowser::eventFilter(QObject* watched, QEvent* event)
{
    if (m_append && watched == m_append && event->type() == QEvent::FocusIn)
        m_list->scrollTo(m_model->index(m_model->rowCount() - 1, 0), QAbstractItemView::EnsureVisible);
    if (watched != m_list->viewport()) return QDialog::eventFilter(watched, event);
    if (event->type() == QEvent::Resize) {
        m_refreshTimer.start(0);
    } else if (event->type() == QEvent::Wheel) {
        auto* wheel = static_cast<QWheelEvent*>(event);
        if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
            const int delta = wheel->angleDelta().y() != 0 ? wheel->angleDelta().y() : wheel->pixelDelta().y();
            setThumbnailWidth(m_thumbnailWidth + (delta > 0 ? 12 : delta < 0 ? -12 : 0));
            wheel->accept();
            return true;
        }
        const QPoint pixels = wheel->pixelDelta();
        if (pixels.y() != 0 && std::abs(pixels.y()) >= std::abs(pixels.x())) {
            auto* scroll = m_list->verticalScrollBar();
            const qint64 position = qint64(scroll->value()) - pixels.y();
            scroll->setValue(int(std::clamp<qint64>(position, scroll->minimum(), scroll->maximum())));
            wheel->accept();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void ThumbnailBrowser::changeEvent(QEvent* event)
{
    QDialog::changeEvent(event);
    if (m_model && (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange)) {
        layoutGrid(true);
        m_refreshTimer.start(0);
    }
    if (m_append && (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange))
        m_append->setIcon(uiIcon(QStringLiteral("plus"), palette()));
}

void ThumbnailBrowser::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    m_refreshTimer.start(0);
}
void ThumbnailBrowser::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    m_refreshTimer.start(0);
}
void ThumbnailBrowser::hideEvent(QHideEvent* event)
{
    cancelRequest();
    m_refreshTimer.stop();
    QDialog::hideEvent(event);
}
} // namespace propernotes
