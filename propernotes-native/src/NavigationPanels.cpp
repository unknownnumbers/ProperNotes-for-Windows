// SPDX-License-Identifier: GPL-3.0-only
#include "NavigationPanels.h"
#include "NavigationPanelMenu.h"
#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QScopedValueRollback>
#include <QScreen>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <algorithm>

namespace propernotes {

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

        // The real page tabs and their corner controls form the dock's only header.
        // Qt uses the custom title widget's layout sizeHint even when it is hidden.
        auto* emptyTitle = new QWidget(dock);
        auto* emptyLayout = new QHBoxLayout(emptyTitle);
        emptyLayout->setContentsMargins(0, 0, 0, 0);
        dock->setTitleBarWidget(emptyTitle);

        auto* tabs = g.tabs = new QTabWidget(dock);
        tabs->setDocumentMode(true);
        tabs->setTabBarAutoHide(false);
        tabs->setUsesScrollButtons(true);
        tabs->setElideMode(Qt::ElideRight);
        auto* bar = tabs->tabBar();
        bar->setObjectName(QStringLiteral("navigationHeaderTabs"));
        bar->setExpanding(false);
        bar->setFocusPolicy(Qt::StrongFocus);
        bar->setAccessibleName(QStringLiteral("导航栏目"));
        bar->setToolTip(QStringLiteral("点选切换栏目，拖动标签移动栏目，拖动空白处移动整组。"));
        // QTabWidget caps the height of a corner widget to the tab size hint.
        // Leave enough room for the menu button and the native tab base.
        bar->setStyleSheet(QStringLiteral("QTabBar#navigationHeaderTabs::tab{min-height:36px;}"
                                          "QTabBar#navigationHeaderTabs QToolButton{padding:0;}"));
        dock->setWidget(tabs);

        auto* controls = new QWidget(tabs);
        auto* row = new QHBoxLayout(controls);
        row->setContentsMargins(0, 0, 2, 0);
        row->setSpacing(0);
        g.handle = new QWidget(controls);
        g.handle->setFixedWidth(24);
        g.handle->setCursor(Qt::OpenHandCursor);
        g.handle->setAccessibleName(QStringLiteral("移动整组栏目"));
        g.handle->setToolTip(QStringLiteral("拖动空白处可移动整组，拖到其他栏目可合并为标签。"));
        row->addWidget(g.handle);
        auto* menu = createPanelMergeButton(this, [this, i] { return currentPanel(i); }, controls);
        menu->setStyleSheet(QStringLiteral("QToolButton{padding:0;}QToolButton::menu-indicator{width:0;height:0;}"));
        row->addWidget(menu);
        const auto titleButton = [this, row, controls](QStyle::StandardPixmap icon, const QString& label) {
            auto* button = new QToolButton(controls);
            button->setIcon(style()->standardIcon(icon));
            button->setToolTip(label);
            button->setAccessibleName(label);
            button->setAutoRaise(true);
            button->setFixedSize(27, 30);
            button->setStyleSheet(QStringLiteral("QToolButton{padding:2px;}"));
            row->addWidget(button);
            return button;
        };
        auto* toggle = titleButton(QStyle::SP_TitleBarNormalButton, QStringLiteral("切换悬浮／停靠"));
        connect(toggle, &QToolButton::clicked, dock, [dock] { dock->setFloating(!dock->isFloating()); dock->show(); });
        auto* close = titleButton(QStyle::SP_TitleBarCloseButton, QStringLiteral("关闭当前栏目"));
        connect(close, &QToolButton::clicked, this, [this, i] {
            const auto panel = currentPanel(i);
            if (panel != Count) openPanel(panel, false);
        });
        tabs->setCornerWidget(controls, Qt::TopRightCorner);
        connect(g.tabs, &QTabWidget::currentChanged, this, [this] { syncGroups(); });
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
        disconnect(g.tabs, nullptr, this, nullptr);
        disconnect(g.dock, nullptr, this, nullptr);
    }
}

int NavigationPanels::groupOf(Panel panel) const
{
    if (panel >= 0 && panel < Count) {
        for (int i = 0; i < Count; ++i)
            if (m_groups[i].tabs->indexOf(m_contents[panel]) >= 0) return i;
    }
    return -1;
}

NavigationPanels::Panel NavigationPanels::currentPanel(int group) const
{
    const auto* widget = m_groups[group].tabs->currentWidget();
    for (int i = 0; i < Count; ++i) if (widget == m_contents[i]) return Panel(i);
    return Count;
}

QString NavigationPanels::groupTitle(int group) const
{
    const auto* tabs = m_groups[group].tabs;
    QStringList names;
    for (int i = 0; i < tabs->count(); ++i) if (tabs->isTabVisible(i)) names.append(tabs->tabText(i));
    return names.join(QStringLiteral("、"));
}

void NavigationPanels::syncGroups()
{
    if (m_changing) return;
    QScopedValueRollback guard(m_changing, true);
    for (int i = 0; i < Count; ++i) {
        auto& g = m_groups[i];
        g.dock->setWindowTitle(groupTitle(i));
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
        auto* tabs = m_groups[previous].tabs;
        tabs->removeTab(tabs->indexOf(m_contents[panel]));
        if (groupTitle(previous).isEmpty()) m_groups[previous].dock->hide();
    }
    auto* tabs = m_groups[group].tabs;
    const int index = tabs->addTab(m_contents[panel], m_actions[panel]->text());
    tabs->setTabVisible(index, m_open[panel]);
}

void NavigationPanels::activate(Panel panel)
{
    const int i = groupOf(panel);
    if (i < 0) return;
    auto& g = m_groups[i];
    m_open[panel] = true;
    g.tabs->setTabVisible(g.tabs->indexOf(m_contents[panel]), true);
    g.tabs->setCurrentWidget(m_contents[panel]);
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
            auto* tabs = m_groups[i].tabs;
            tabs->setTabVisible(tabs->indexOf(m_contents[panel]), false);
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
    return group >= 0 && (!m_groups[group].dock->isFloating() || m_groups[group].tabs->count() > 1);
}

int NavigationPanels::takeAsGroup(Panel panel, bool whole)
{
    const int old = groupOf(panel);
    if (old < 0 || whole || m_groups[old].tabs->count() == 1) return old;
    for (int i = 0; i < Count; ++i) {
        if (m_groups[i].tabs->count() == 0) {
            moveTab(panel, i);
            return i;
        }
    }
    return -1;
}

void NavigationPanels::reposition(QDockWidget* dock, QPoint pos, QSize size)
{
    if (!dock->isFloating()) dock->setFloating(true);
    auto* screen = QGuiApplication::screenAt(pos + QPoint(20, 12));
    if (!screen) screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen) screen = dock->screen();
    if (screen) {
        const QRect work = screen->availableGeometry();
        size = size.boundedTo(work.size());
        // Keep both ends of the header reachable when a saved monitor disappears.
        pos.setX(std::clamp(pos.x(), work.left(), std::max(work.left(), work.right() - size.width() + 1)));
        pos.setY(std::clamp(pos.y(), work.top(), std::max(work.top(), work.bottom() - 35)));
    }
    dock->resize(size);
    dock->move(pos);
    dock->show();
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

void NavigationPanels::setAllOpen(bool open)
{
    {
        QScopedValueRollback guard(m_changing, true);
        m_open.fill(open);
        for (auto& g : m_groups) {
            for (int i = 0; i < g.tabs->count(); ++i) g.tabs->setTabVisible(i, open);
            g.dock->setVisible(open && g.tabs->count() > 0);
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
        if (!g.tabs->count() || g.dock->isHidden() || g.dock->isFloating()) continue;
        const auto area = dockWidgetArea(g.dock);
        if (area != Qt::LeftDockWidgetArea && area != Qt::RightDockWidgetArea) continue;
        docks.append(g.dock);
        widths.append(width);
    }
    if (!docks.isEmpty()) resizeDocks(docks, widths, Qt::Horizontal);
}
}
