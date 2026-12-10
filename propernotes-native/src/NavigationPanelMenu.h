// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "NavigationPanels.h"
#include <functional>

class QToolButton;

namespace propernotes {

QToolButton* createPanelMergeButton(NavigationPanels* host,
                                    std::function<NavigationPanels::Panel()> currentPanel,
                                    QWidget* parent);
void addPanelContextMenu(QToolButton* button, NavigationPanels* host, NavigationPanels::Panel panel);

}
