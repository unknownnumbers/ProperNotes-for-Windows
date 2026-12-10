// SPDX-License-Identifier: GPL-3.0-only
#include "NavigationPanelMenu.h"
#include <QAction>
#include <QMenu>
#include <QStringList>
#include <QToolButton>
#include <utility>

namespace propernotes {
namespace {
using Panel = NavigationPanels::Panel;

void addPanelActions(QMenu* menu, NavigationPanels* host)
{
    for (auto panel : {NavigationPanels::Outline, NavigationPanels::Pages, NavigationPanels::Annotations})
        menu->addAction(host->action(panel));
}

void populateMenu(QMenu* menu, NavigationPanels* host, Panel source)
{
    menu->clear();
    if (source < 0 || source >= NavigationPanels::Count) {
        addPanelActions(menu, host);
        return;
    }
    menu->addSection(QStringLiteral("将「%1」合并为标签").arg(host->action(source)->text()));
    std::array<bool, NavigationPanels::Count> included{};
    bool hasTarget = false;
    for (int i = 0; i < NavigationPanels::Count; ++i) {
        const auto target = static_cast<Panel>(i);
        if (included[i] || !host->canMergePanels(source, target)) continue;
        QStringList names{host->action(target)->text()};
        for (int j = i + 1; j < NavigationPanels::Count; ++j) {
            const auto other = static_cast<Panel>(j);
            if (host->canMergePanels(source, other) && host->panelsShareGroup(target, other)) {
                included[j] = true;
                names.append(host->action(other)->text());
            }
        }
        auto* action = menu->addAction(QStringLiteral("合并到「%1」").arg(names.join(QStringLiteral("、"))));
        // Moving the final tab can retire the floating window that owns this menu.
        // Let the menu dismiss before transferring the panel.
        QObject::connect(action, &QAction::triggered, host, [host, source, target] {
            if (host->canMergePanels(source, target)) host->mergePanels(source, target);
        }, Qt::QueuedConnection);
        hasTarget = true;
    }
    if (!hasTarget)
        menu->addAction(QStringLiteral("没有其他已打开的标签组"))->setEnabled(false);
    menu->addSeparator();
    auto* floatAction = menu->addAction(QStringLiteral("将「%1」移至独立悬浮窗口").arg(host->action(source)->text()));
    floatAction->setEnabled(host->canFloatPanel(source));
    QObject::connect(floatAction, &QAction::triggered, host, [host, source] {
        if (host->canFloatPanel(source)) host->floatPanel(source);
    }, Qt::QueuedConnection);
}
}

QMenu* NavigationPanels::createPopupMenu()
{
    // The dock widgets are reusable tab containers. Offer the logical panels even
    // when their last tab was closed or moved to another container.
    auto* menu = new QMenu(this);
    addPanelActions(menu, this);
    return menu;
}

QToolButton* createPanelMergeButton(NavigationPanels* host,
                                    std::function<Panel()> currentPanel,
                                    QWidget* parent)
{
    auto* button = new QToolButton(parent);
    button->setText(QStringLiteral("⋯"));
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setAccessibleName(QStringLiteral("面板标签选项"));
    button->setToolTip(QStringLiteral("合并为标签或移至独立悬浮窗口"));
    button->setAutoRaise(true);
    button->setMinimumSize(36, 32);
    button->setStyleSheet(QStringLiteral("QToolButton{padding:0;} QToolButton::menu-indicator{width:0;height:0;image:none;}"));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    button->setMenu(menu);
    QObject::connect(menu, &QMenu::aboutToShow, host, [menu, host, currentPanel = std::move(currentPanel)] {
        populateMenu(menu, host, currentPanel());
    });
    return button;
}

void addPanelContextMenu(QToolButton* button, NavigationPanels* host, Panel panel)
{
    auto* action = host->action(panel);
    action->setToolTip(QStringLiteral("%1。右键打开标签选项").arg(action->toolTip()));
    button->setContextMenuPolicy(Qt::CustomContextMenu);
    auto* menu = new QMenu(button);
    QObject::connect(menu, &QMenu::aboutToShow, host, [menu, host, panel] {
        populateMenu(menu, host, panel);
    });
    QObject::connect(button, &QWidget::customContextMenuRequested, host, [button, menu](const QPoint& point) {
        menu->popup(button->mapToGlobal(point));
    });
}
}
