// SPDX-License-Identifier: GPL-3.0-only
#include "NavigationPanels.h"
#include <QAction>
#include <QChildEvent>
#include <QDockWidget>
#include <QSet>
#include <QTabBar>
#include <QTabWidget>
#include <algorithm>

namespace propernotes {
namespace {
constexpr int LayoutVersion = 1;
}

NavigationPanels::NavigationPanels(QWidget* outline, QWidget* pages, QWidget* annotations, QWidget* parent)
    : QMainWindow(parent)
{
    setWindowFlags(Qt::Widget);
    setObjectName(QStringLiteral("navigationDockHost"));
    setDockOptions(AllowTabbedDocks | AllowNestedDocks | GroupedDragging);
    setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::North);
    const QString titles[Count]{QStringLiteral("目录"), QStringLiteral("页面"), QStringLiteral("批注")};
    const QString names[Count]{QStringLiteral("pdfOutlineDock"), QStringLiteral("pdfPagesDock"),
                               QStringLiteral("pdfAnnotationsDock")};
    QWidget* contents[Count]{outline, pages, annotations};
    for (int i = 0; i < Count; ++i) {
        auto* dock = m_docks[i] = new QDockWidget(titles[i], this);
        dock->setObjectName(names[i]);
        dock->setAllowedAreas(Qt::AllDockWidgetAreas);
        dock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
        dock->setWidget(contents[i]);
        auto* entry = m_actions[i] = new QAction(titles[i], this);
        entry->setCheckable(true);
        entry->setToolTip(QStringLiteral("显示或收起%1面板").arg(titles[i]));
        connect(entry, &QAction::triggered, this, [this, dock](bool open) {
            if (open) {
                dock->show();
                dock->raise();
                if (dock->window() != window()) {
                    dock->window()->raise();
                    dock->window()->activateWindow();
                }
            } else {
                dock->hide();
            }
            Q_EMIT layoutEdited();
        });
        connect(dock, &QDockWidget::visibilityChanged, this, [this, i, entry](bool visible) {
            m_presented[i] = visible;
            entry->setChecked(visible);
            Q_EMIT panelPresentationChanged(static_cast<Panel>(i), visible);
            Q_EMIT layoutEdited();
        });
        connect(dock, &QDockWidget::dockLocationChanged, this, &NavigationPanels::layoutEdited);
        connect(dock, &QDockWidget::topLevelChanged, this, &NavigationPanels::layoutEdited);
        dock->installEventFilter(this);
    }
    // Qt creates the dock tab bars lazily, both here and in floating groups.
    installEventFilter(this);
    connect(this, &QMainWindow::tabifiedDockWidgetActivated, this, &NavigationPanels::layoutEdited);
    resetLayout();
}

NavigationPanels::~NavigationPanels()
{
    removeEventFilter(this);
    for (QObject* object : findChildren<QObject*>()) {
        object->removeEventFilter(this);
        disconnect(object, nullptr, this, nullptr);
    }
}

bool NavigationPanels::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::Move:
    case QEvent::Resize:
        Q_EMIT layoutEdited();
        break;
    case QEvent::ParentChange:
        if (auto* dock = qobject_cast<QDockWidget*>(watched)) {
            auto* group = dock->parentWidget();
            if (group && group != this && group->isWindow()) {
                group->installEventFilter(this);
                for (auto* bar : group->findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly))
                    connect(bar, &QTabBar::tabMoved, this, &NavigationPanels::layoutEdited, Qt::UniqueConnection);
            }
        }
        break;
    case QEvent::ChildPolished:
        if (auto* bar = qobject_cast<QTabBar*>(static_cast<QChildEvent*>(event)->child()))
            connect(bar, &QTabBar::tabMoved, this, &NavigationPanels::layoutEdited, Qt::UniqueConnection);
        break;
    default: break;
    }
    return QMainWindow::eventFilter(watched, event);
}

bool NavigationPanels::anyOpen() const
{
    return std::any_of(m_docks.begin(), m_docks.end(), [](const auto* dock) { return !dock->isHidden(); });
}

QByteArray NavigationPanels::layoutState() const { return saveState(LayoutVersion); }

void NavigationPanels::resetLayout()
{
    for (auto* dock : m_docks) {
        if (dock->isFloating()) dock->setFloating(false);
        addDockWidget(Qt::LeftDockWidgetArea, dock);
        dock->show();
    }
    tabifyDockWidget(m_docks[Outline], m_docks[Pages]);
    tabifyDockWidget(m_docks[Pages], m_docks[Annotations]);
    m_docks[Pages]->raise();
}

void NavigationPanels::restoreLayout(const QByteArray& state, bool visible, int defaultWidth)
{
    if (state.isEmpty() || !restoreState(state, LayoutVersion)) {
        resetLayout();
        setDockWidths(defaultWidth);
    }
    if (anyOpen() != visible) setAllOpen(visible);
}

void NavigationPanels::setAllOpen(bool open)
{
    for (auto* dock : m_docks) dock->setVisible(open);
    if (open) m_docks[Pages]->raise();
}

void NavigationPanels::setDockWidths(int width)
{
    QList<QDockWidget*> docks;
    QList<int> widths;
    QSet<QDockWidget*> seen;
    for (auto* dock : m_docks) {
        if (seen.contains(dock) || dock->isHidden() || dock->parentWidget() != this || dock->isFloating()) continue;
        const auto area = dockWidgetArea(dock);
        if (area != Qt::LeftDockWidgetArea && area != Qt::RightDockWidgetArea) continue;
        docks.append(dock);
        widths.append(width);
        for (auto* tab : tabifiedDockWidgets(dock)) seen.insert(tab);
    }
    if (!docks.isEmpty()) resizeDocks(docks, widths, Qt::Horizontal);
}
}
