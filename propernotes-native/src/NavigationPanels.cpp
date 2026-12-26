// SPDX-License-Identifier: GPL-3.0-only
#include "NavigationPanels.h"
#include "NavigationPanelMenu.h"
#include "ToolIcon.h"
#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QRegion>
#include <QResizeEvent>
#include <QScopedValueRollback>
#include <QScreen>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <algorithm>
#include <functional>
#include <utility>

namespace propernotes {
namespace {

int headerControlSize(const QFontMetrics& metrics)
{
    return std::max(32, metrics.height() + 10);
}

class HeaderTabs final : public QTabBar {
public:
    using QTabBar::QTabBar;

    void setCurrentOnly(bool currentOnly)
    {
        if (m_currentOnly == currentOnly) return;
        m_currentOnly = currentOnly;
        setUsesScrollButtons(!currentOnly);
        updateGeometry();
        update();
    }

    int visibleTabAt(QPoint point) const
    {
        if (!rect().contains(point)) return -1;
        return m_currentOnly ? currentIndex() : tabAt(point);
    }

    QRect displayedTabRect(int index) const
    {
        QRect cell = m_currentOnly ? rect() : tabRect(index);
        cell.setTop(0);
        cell.setBottom(height() - 1);
        return cell;
    }

    void paintDetachedTab(QPainter& painter) const
    {
        painter.fillRect(rect(), palette().brush(QPalette::Base));
        painter.setFont(font());
        auto cell = displayedTabRect(currentIndex());
        cell.moveLeft(0);
        drawTab(painter, currentIndex(), cell, false);
    }

    QSize minimumSizeHint() const override
    {
        if (m_currentOnly) return {1, headerControlSize(fontMetrics())};
        return QTabBar::minimumSizeHint();
    }

protected:
    QSize tabSizeHint(int index) const override
    {
        return {fontMetrics().horizontalAdvance(tabText(index)) + 24, headerControlSize(fontMetrics())};
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        // Native scroll buttons occupy part of the bar at narrow widths.
        QRegion tabArea(rect());
        for (auto* button : findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (button->isVisible()) tabArea -= button->geometry();
        }
        painter.setClipRegion(tabArea);
        const int hovered = underMouse() ? visibleTabAt(mapFromGlobal(QCursor::pos())) : -1;
        for (int i = 0; i < count(); ++i) {
            if (!isTabVisible(i) || (m_currentOnly && i != currentIndex())) continue;
            drawTab(painter, i, displayedTabRect(i), i == hovered);
        }
    }
private:
    void drawTab(QPainter& painter, int index, const QRect& cell, bool hovered) const
    {
        const auto face = cell.adjusted(1, 2, -1, -2);
        const bool selected = index == currentIndex();
        if (selected || hovered) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(palette().color(selected ? QPalette::Highlight : QPalette::Window));
            painter.drawRoundedRect(face, 4, 4);
        }
        painter.setPen(palette().color(selected ? QPalette::HighlightedText : QPalette::Text));
        painter.drawText(cell, Qt::AlignCenter, fontMetrics().elidedText(
            tabText(index), elideMode(), std::max(0, cell.width() - (m_currentOnly ? 2 : 12))));
        if (selected && hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(palette().color(QPalette::Text), 1, Qt::DotLine));
            painter.drawRoundedRect(face.adjusted(1, 1, -1, -1), 3, 3);
        }
    }
    bool m_currentOnly = false;
};

class PanelHeader final : public QWidget {
public:
    PanelHeader(NavigationPanels* host, std::function<NavigationPanels::Panel()> currentPanel, QDockWidget* dock)
        : QWidget(dock)
    {
        // Floating titles belong to separate windows and do not propagate their
        // context-menu events to the navigation host.
        setContextMenuPolicy(Qt::CustomContextMenu);
        connect(this, &QWidget::customContextMenuRequested, this, [this, host](const QPoint& pos) {
            auto* popup = host->createPopupMenu();
            popup->setAttribute(Qt::WA_DeleteOnClose);
            popup->popup(mapToGlobal(pos));
        });
        auto* row = new QHBoxLayout(this);
        row->setSizeConstraint(QLayout::SetNoConstraint);
        row->setContentsMargins(4, 2, 4, 3);
        row->setSpacing(0);
        tabs = new HeaderTabs(this);
        tabs->setObjectName(QStringLiteral("navigationHeaderTabs"));
        tabs->setExpanding(false);
        tabs->setDrawBase(false);
        tabs->setUsesScrollButtons(true);
        tabs->setElideMode(Qt::ElideRight);
        tabs->setMouseTracking(true);
        tabs->setAttribute(Qt::WA_Hover);
        tabs->setFocusPolicy(Qt::StrongFocus);
        tabs->setAccessibleName(QStringLiteral("导航栏目"));
        tabs->setToolTip(QStringLiteral("点选切换栏目，拖动标签移动栏目，拖动空白处移动整组。"));
        tabs->setStyleSheet(QStringLiteral("QTabBar QToolButton{padding:0;background:palette(base);}"));
        row->addWidget(tabs);

        handle = new QWidget(this);
        handle->setMinimumWidth(20);
        handle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        handle->setCursor(Qt::OpenHandCursor);
        handle->setAccessibleName(QStringLiteral("移动整组栏目"));
        handle->setToolTip(QStringLiteral("拖动空白处可移动整组，拖到其他栏目可合并为标签。"));
        row->addWidget(handle, 1);

        menu = createPanelMergeButton(host, std::move(currentPanel), this);
        toggle = new QToolButton(this);
        closeTab = new QToolButton(this);
        toggle->setToolTip(QStringLiteral("切换悬浮／停靠"));
        closeTab->setToolTip(QStringLiteral("关闭当前栏目"));
        const QString buttonStyle = QStringLiteral(
            "QToolButton{background:transparent;border:1px solid transparent;border-radius:4px;padding:0;margin:0;}"
            "QToolButton:hover,QToolButton:pressed{background:palette(highlight);}"
            "QToolButton:focus{border-color:palette(window-text);}"
            "QToolButton::menu-indicator{width:0;height:0;image:none;}");
        for (auto* button : {menu, toggle, closeTab}) {
            button->setAutoRaise(true);
            button->setFocusPolicy(Qt::StrongFocus);
            button->setToolButtonStyle(Qt::ToolButtonIconOnly);
            if (button != menu) button->setAccessibleName(button->toolTip());
            button->setStyleSheet(buttonStyle);
            row->addWidget(button, 0, Qt::AlignVCenter);
        }
        connect(menu->menu(), &QMenu::aboutToShow, this, [this, dock] {
            // createPanelMergeButton repopulates its menu on every opening.
            if (!m_compact || tabs->currentIndex() < 0 || !tabs->isTabVisible(tabs->currentIndex())) return;
            auto* popup = menu->menu();
            popup->addSeparator();
            if (m_currentOnly) {
                popup->addSection(QStringLiteral("切换栏目"));
                for (int i = 0; i < tabs->count(); ++i) {
                    if (!tabs->isTabVisible(i)) continue;
                    auto* choice = popup->addAction(tabs->tabText(i));
                    choice->setCheckable(true);
                    choice->setChecked(i == tabs->currentIndex());
                    const auto id = tabs->tabData(i);
                    connect(choice, &QAction::triggered, this, [this, id] {
                        for (int tab = 0; tab < tabs->count(); ++tab) {
                            if (tabs->tabData(tab) == id && tabs->isTabVisible(tab)) {
                                tabs->setCurrentIndex(tab);
                                break;
                            }
                        }
                    });
                }
                popup->addSeparator();
            }
            auto* placement = popup->addAction(dock->isFloating() ? QStringLiteral("停靠整组栏目")
                                                                  : QStringLiteral("悬浮整组栏目"));
            connect(placement, &QAction::triggered, toggle, &QToolButton::click, Qt::QueuedConnection);
            auto* close = popup->addAction(closeTab->toolTip());
            connect(close, &QAction::triggered, closeTab, &QToolButton::click, Qt::QueuedConnection);
        });
        refresh();
    }

    QSize minimumSizeHint() const override
    {
        // One active tab, the menu, a small grip and the layout margins. The
        // dock must advertise this limit even while showing its full header.
        return {headerControlSize(fontMetrics()) + 48, sizeHint().height()};
    }

    HeaderTabs* tabs = nullptr;
    QWidget* handle = nullptr;
    QToolButton* toggle = nullptr;
    QToolButton* closeTab = nullptr;

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        fitControls();
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().brush(QPalette::Base));
        auto separator = palette().color(QPalette::Text);
        separator.setAlpha(45);
        painter.fillRect(0, height() - 1, width(), 1, separator);
    }

    void changeEvent(QEvent* event) override
    {
        QWidget::changeEvent(event);
        if (closeTab && (event->type() == QEvent::PaletteChange || event->type() == QEvent::FontChange ||
                         event->type() == QEvent::StyleChange))
            refresh();
    }

private:
    void fitControls()
    {
        if (!closeTab) return;
        const int extent = headerControlSize(fontMetrics());
        m_compact = width() < 3 * extent + 112;
        m_currentOnly = width() < extent + 100;
        toggle->setVisible(!m_compact);
        closeTab->setVisible(!m_compact);
        tabs->setCurrentOnly(m_currentOnly);
        handle->setMinimumWidth(m_compact ? 8 : 20);
        auto* row = static_cast<QHBoxLayout*>(layout());
        row->setStretch(0, m_currentOnly ? 1 : 0);
        row->setStretch(1, m_currentOnly ? 0 : 1);
    }

    void refresh()
    {
        const int extent = headerControlSize(fontMetrics());
        tabs->setFixedHeight(extent);
        for (auto* button : {menu, toggle, closeTab}) {
            button->setFixedSize(extent, extent);
            button->setIconSize(QSize(18, 18));
        }
        menu->setIcon(uiIcon(QStringLiteral("ellipsis"), palette()));
        toggle->setIcon(uiIcon(QStringLiteral("panel-float"), palette()));
        closeTab->setIcon(uiIcon(QStringLiteral("panel-close"), palette()));
        fitControls();
        updateGeometry();
        update();
    }

    QToolButton* menu = nullptr;
    bool m_compact = false;
    bool m_currentOnly = false;
};
}

NavigationPanels::NavigationPanels(QWidget* outline, QWidget* pages, QWidget* annotations, QWidget* parent)
    : QMainWindow(parent), m_contents{outline, pages, annotations}
{
    setWindowFlags(Qt::Widget);
    setObjectName(QStringLiteral("navigationDockHost"));
    // Tabs belong to their movable carrier. Qt handles the dock splits and saves their geometry.
    setDockOptions(AllowNestedDocks);
    const QString titles[Count]{QStringLiteral("目录"), QStringLiteral("页面"), QStringLiteral("批注")};
    const QString names[Count]{QStringLiteral("pdfOutlineDock"), QStringLiteral("pdfPagesDock"),
                               QStringLiteral("pdfAnnotationsDock")};
    for (int i = 0; i < Count; ++i) {
        auto& g = m_groups[i];
        auto* dock = g.dock = new QDockWidget(titles[i], this);
        dock->setObjectName(names[i]);
        dock->setAllowedAreas(Qt::AllDockWidgetAreas);
        dock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
        auto* entry = m_actions[i] = new QAction(titles[i], this);
        entry->setCheckable(true);
        entry->setToolTip(QStringLiteral("显示或收起%1面板").arg(titles[i]));
        connect(entry, &QAction::triggered, this, [this, i](bool open) { openPanel(Panel(i), open); });

        g.pages = new QStackedWidget(dock);
        g.pages->setFrameShape(QFrame::NoFrame);
        g.pages->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        dock->setWidget(g.pages);
        auto* header = new PanelHeader(this, [this, i] { return currentPanel(i); }, dock);
        g.header = header;
        g.bar = header->tabs;
        g.handle = header->handle;
        dock->setTitleBarWidget(header);
        connect(header->toggle, &QToolButton::clicked, dock, [dock] {
            dock->setFloating(!dock->isFloating());
            dock->show();
        });
        connect(header->closeTab, &QToolButton::clicked, this, [this, i] {
            const auto panel = currentPanel(i);
            if (panel != Count) openPanel(panel, false);
        });
        connect(g.bar, &QTabBar::currentChanged, this, [this, i](int index) {
            const Panel panel = panelAt(i, index);
            if (panel != Count) m_groups[i].pages->setCurrentWidget(m_contents[panel]);
            syncGroups();
        });
        connect(dock, &QDockWidget::visibilityChanged, this, [this] { syncGroups(); });
        connect(dock, &QDockWidget::dockLocationChanged, this, &NavigationPanels::layoutEdited);
        connect(dock, &QDockWidget::topLevelChanged, this, &NavigationPanels::layoutEdited);
    }
    resetLayout();
    // Floating carriers are separate windows. One filter per reader identifies only its own handles.
    qApp->installEventFilter(this);
}

NavigationPanels::~NavigationPanels()
{
    qApp->removeEventFilter(this);
    stopDrag();
    m_changing = true;
    for (auto& g : m_groups) {
        disconnect(g.bar, nullptr, this, nullptr);
        disconnect(g.dock, nullptr, this, nullptr);
    }
}

void NavigationPanels::prepareForHostClose()
{
    // The owner has already saved the logical panel layout. Hiding its
    // auxiliary windows on exit must not be recorded as closing their tabs.
    m_changing = true;
    qApp->removeEventFilter(this);
    stopDrag();
    for (const auto& group : m_groups) group.dock->hide();
}

int NavigationPanels::groupOf(Panel panel) const
{
    if (panel >= 0 && panel < Count) {
        for (int i = 0; i < Count; ++i)
            if (tabIndex(i, panel) >= 0) return i;
    }
    return -1;
}

NavigationPanels::Panel NavigationPanels::panelAt(int group, int index) const
{
    bool ok = false;
    const int id = m_groups[group].bar->tabData(index).toInt(&ok);
    return ok && id >= 0 && id < Count ? Panel(id) : Count;
}

int NavigationPanels::tabIndex(int group, Panel panel) const
{
    for (int i = 0; i < m_groups[group].bar->count(); ++i)
        if (panelAt(group, i) == panel) return i;
    return -1;
}

int NavigationPanels::tabAtGlobal(int group, const QPoint& global) const
{
    const auto* bar = static_cast<const HeaderTabs*>(m_groups[group].bar);
    return bar->visibleTabAt(bar->mapFromGlobal(global));
}

QRect NavigationPanels::displayedTabRect(int group, int tab) const
{
    return static_cast<HeaderTabs*>(m_groups[group].bar)->displayedTabRect(tab);
}

QPixmap NavigationPanels::dragImage(int group) const
{
    const auto& g = m_groups[group];
    QPixmap image = g.dock->grab();
    if (!m_drag.whole && !image.isNull()) {
        // The detached panel has just one tab. Paint it at the location it will
        // occupy when it floats, keeping the press inside that same tab.
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(g.bar->mapTo(g.dock, QPoint()));
        painter.setClipRect(g.bar->rect());
        static_cast<HeaderTabs*>(g.bar)->paintDetachedTab(painter);
    }
    return image;
}

void NavigationPanels::clearTabs(int group)
{
    auto& g = m_groups[group];
    while (g.bar->count()) g.bar->removeTab(0);
    while (g.pages->count()) g.pages->removeWidget(g.pages->widget(0));
}

void NavigationPanels::selectPanel(int group, Panel panel)
{
    const int index = tabIndex(group, panel);
    if (index < 0 || panel == Count) return;
    auto& g = m_groups[group];
    g.bar->setCurrentIndex(index);
    g.pages->setCurrentWidget(m_contents[panel]);
}

NavigationPanels::Panel NavigationPanels::currentPanel(int group) const
{
    return panelAt(group, m_groups[group].bar->currentIndex());
}

QString NavigationPanels::groupTitle(int group) const
{
    const auto* tabs = m_groups[group].bar;
    QStringList names;
    for (int i = 0; i < tabs->count(); ++i) if (tabs->isTabVisible(i)) names.append(tabs->tabText(i));
    return names.join(QStringLiteral("、"));
}

void NavigationPanels::syncGroups(bool restoreVisibility)
{
    if (m_changing) return;
    QScopedValueRollback guard(m_changing, true);
    for (int i = 0; i < Count; ++i) {
        auto& g = m_groups[i];
        const QString title = groupTitle(i);
        g.dock->setWindowTitle(title);
        // Empty carriers stay registered so they can accept a future split. Qt
        // can show one independently of our tabs, including via an old layout.
        if (title.isEmpty()) {
            if (!g.dock->isHidden()) g.dock->hide();
            continue;
        }
        const Panel current = currentPanel(i);
        if (current == Count || !m_open[current]) {
            for (int tab = 0; tab < g.bar->count(); ++tab) {
                if (!g.bar->isTabVisible(tab)) continue;
                selectPanel(i, panelAt(i, tab));
                break;
            }
        }
        if (restoreVisibility && g.dock->isHidden()) g.dock->show();
    }
    for (int i = 0; i < Count; ++i) {
        const int group = groupOf(Panel(i));
        const bool visible = group >= 0 && m_open[i] && m_groups[group].dock->isVisible() &&
                             currentPanel(group) == Panel(i);
        m_actions[i]->setChecked(visible);
        if (m_presented[i] == visible) continue;
        m_presented[i] = visible;
        Q_EMIT panelPresentationChanged(Panel(i), visible);
    }
    Q_EMIT layoutEdited();
}

void NavigationPanels::moveTab(Panel panel, int group)
{
    const int previous = groupOf(panel);
    if (previous == group) return;
    if (previous >= 0) {
        auto& old = m_groups[previous];
        old.bar->removeTab(tabIndex(previous, panel));
        old.pages->removeWidget(m_contents[panel]);
        if (groupTitle(previous).isEmpty()) m_groups[previous].dock->hide();
    }
    auto& g = m_groups[group];
    g.pages->addWidget(m_contents[panel]);
    const int index = g.bar->addTab(m_actions[panel]->text());
    g.bar->setTabData(index, int(panel));
    g.bar->setTabVisible(index, m_open[panel]);
    // The first addTab can become current before its stable panel ID is assigned.
    if (currentPanel(group) == panel) g.pages->setCurrentWidget(m_contents[panel]);
}

void NavigationPanels::activate(Panel panel)
{
    const int i = groupOf(panel);
    if (i < 0) return;
    auto& g = m_groups[i];
    m_open[panel] = true;
    g.bar->setTabVisible(tabIndex(i, panel), true);
    selectPanel(i, panel);
    g.dock->show();
    g.dock->raise();
    if (g.dock->isFloating()) g.dock->activateWindow();
}

void NavigationPanels::openPanel(Panel panel, bool open)
{
    const int i = groupOf(panel);
    if (i < 0) return;
    {
        QScopedValueRollback guard(m_changing, true);
        if (open) activate(panel);
        else {
            m_open[panel] = false;
            m_groups[i].bar->setTabVisible(tabIndex(i, panel), false);
            if (groupTitle(i).isEmpty()) m_groups[i].dock->hide();
        }
    }
    syncGroups();
}

bool NavigationPanels::anyOpen() const
{
    return std::any_of(m_open.begin(), m_open.end(), [](bool open) { return open; });
}

bool NavigationPanels::panelsShareGroup(Panel a, Panel b) const
{
    const int group = groupOf(a);
    return group >= 0 && group == groupOf(b);
}

bool NavigationPanels::canMergePanels(Panel source, Panel target) const
{
    return groupOf(source) >= 0 && groupOf(target) >= 0 && m_open[target] && !panelsShareGroup(source, target);
}

void NavigationPanels::mergePanels(Panel source, Panel target)
{
    if (!canMergePanels(source, target)) return;
    {
        QScopedValueRollback guard(m_changing, true);
        moveTab(source, groupOf(target));
        activate(source);
    }
    syncGroups();
}

bool NavigationPanels::canFloatPanel(Panel panel) const
{
    const int group = groupOf(panel);
    return group >= 0 && (!m_groups[group].dock->isFloating() || m_groups[group].bar->count() > 1);
}

int NavigationPanels::takeAsGroup(Panel panel, bool whole)
{
    const int old = groupOf(panel);
    if (old < 0 || whole || m_groups[old].bar->count() == 1) return old;
    for (int i = 0; i < Count; ++i) {
        if (m_groups[i].bar->count() == 0) {
            moveTab(panel, i);
            return i;
        }
    }
    return -1;
}

void NavigationPanels::reposition(QDockWidget* dock, QPoint pos, QSize size, bool pointerAnchored)
{
    if (!dock->isFloating()) dock->setFloating(true);
    auto* screen = QGuiApplication::screenAt(pos + QPoint(20, 12));
    if (!screen) screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen) screen = dock->screen();
    if (screen && !pointerAnchored) {
        const QRect work = screen->availableGeometry();
        size = size.boundedTo(work.size());
        // Keep both ends of the header reachable when a saved monitor disappears.
        pos.setX(std::clamp(pos.x(), work.left(), std::max(work.left(), work.right() - size.width() + 1)));
        pos.setY(std::clamp(pos.y(), work.top(), std::max(work.top(), work.bottom() - 35)));
    }
    dock->resize(size);
    dock->show();
    // A dragged preview is positioned by its client origin. QWidget::move on a
    // top-level widget takes its frame origin, including any native border.
    if (pointerAnchored) pos -= dock->mapToGlobal(QPoint()) - dock->frameGeometry().topLeft();
    dock->move(pos);
    dock->raise();
}

void NavigationPanels::floatPanel(Panel panel)
{
    if (!canFloatPanel(panel)) return;
    {
        QScopedValueRollback guard(m_changing, true);
        const auto* origin = m_groups[groupOf(panel)].dock;
        const QPoint pos = origin->mapToGlobal(QPoint(28, 28));
        const QSize size = origin->size();
        const int group = takeAsGroup(panel, false);
        if (group >= 0) { reposition(m_groups[group].dock, pos, size); activate(panel); }
    }
    syncGroups();
}

void NavigationPanels::setReadingFocus(bool focused)
{
    if (focused == !m_layoutBeforeFocus.isEmpty()) return;
    stopDrag();
    if (focused) m_layoutBeforeFocus = layoutState();
    {
        QScopedValueRollback guard(m_changing, true);
        for (int i = 0; i < Count; ++i) {
            auto* dock = m_groups[i].dock;
            if (focused) m_visibleBeforeFocus[i] = !dock->isHidden();
            dock->setVisible(!focused && m_visibleBeforeFocus[i]);
        }
    }
    if (!focused) m_layoutBeforeFocus.clear();
    syncGroups();
}

void NavigationPanels::setAllOpen(bool open)
{
    {
        QScopedValueRollback guard(m_changing, true);
        m_open.fill(open);
        for (auto& g : m_groups) {
            for (int i = 0; i < g.bar->count(); ++i) g.bar->setTabVisible(i, open);
            g.dock->setVisible(open && g.bar->count() > 0);
        }
        if (open) activate(Pages);
    }
    syncGroups();
}

void NavigationPanels::setDockWidths(int width)
{
    QList<QDockWidget*> docks;
    QList<int> widths;
    for (auto& g : m_groups) {
        if (!g.bar->count() || g.dock->isHidden() || g.dock->isFloating()) continue;
        const auto area = dockWidgetArea(g.dock);
        if (area != Qt::LeftDockWidgetArea && area != Qt::RightDockWidgetArea) continue;
        docks.append(g.dock);
        widths.append(width);
    }
    if (!docks.isEmpty()) resizeDocks(docks, widths, Qt::Horizontal);
}
}
