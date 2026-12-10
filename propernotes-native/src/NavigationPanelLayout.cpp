// SPDX-License-Identifier: GPL-3.0-only
#include "NavigationPanels.h"
#include <QAction>
#include <QDockWidget>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QScopedValueRollback>
#include <QTabBar>
#include <QTabWidget>
#include <algorithm>

namespace propernotes {
namespace {
constexpr int LayoutVersion = 1;
const QByteArray LayoutPrefix("PND2\n");
}

QByteArray NavigationPanels::layoutState() const
{
    QJsonArray groups;
    for (int g = 0; g < Count; ++g) {
        const auto* tabs = m_groups[g].tabs;
        QJsonArray members;
        for (int tab = 0; tab < tabs->count(); ++tab) {
            for (int p = 0; p < Count; ++p)
                if (m_contents[p] == tabs->widget(tab)) { members.append(p); break; }
        }
        groups.append(QJsonObject{{QStringLiteral("members"), members},
                                  {QStringLiteral("current"), int(currentPanel(g))}});
    }
    QJsonArray open;
    for (bool value : m_open) open.append(value);
    const QJsonObject data{{QStringLiteral("docks"), QString::fromLatin1(saveState(LayoutVersion).toBase64())},
                           {QStringLiteral("groups"), groups}, {QStringLiteral("open"), open}};
    return LayoutPrefix + QJsonDocument(data).toJson(QJsonDocument::Compact);
}

void NavigationPanels::resetLayout()
{
    QScopedValueRollback guard(m_changing, true);
    for (auto& g : m_groups) {
        while (g.tabs->count()) g.tabs->removeTab(0);
        if (g.dock->isFloating()) g.dock->setFloating(false);
        addDockWidget(Qt::LeftDockWidgetArea, g.dock);
        g.dock->hide();
    }
    m_open.fill(true);
    for (int i = 0; i < Count; ++i) moveTab(Panel(i), Pages);
    m_groups[Pages].tabs->setCurrentWidget(m_contents[Pages]);
    m_groups[Pages].dock->show();
    m_groups[Pages].handle->setText(groupTitle(Pages));
    m_groups[Pages].dock->setWindowTitle(groupTitle(Pages));
}

bool NavigationPanels::restoreGroups(const QByteArray& state)
{
    const auto obj = QJsonDocument::fromJson(state.mid(LayoutPrefix.size())).object();
    const auto groups = obj.value(QStringLiteral("groups")).toArray();
    const auto open = obj.value(QStringLiteral("open")).toArray();
    const auto docks = QByteArray::fromBase64(obj.value(QStringLiteral("docks")).toString().toLatin1());
    if (groups.size() != Count || open.size() != Count || docks.isEmpty()) return false;
    std::array<bool, Count> seen{};
    for (int g = 0; g < Count; ++g) {
        if (!open[g].isBool()) return false;
        const auto descriptor = groups[g].toObject();
        if (!descriptor.value(QStringLiteral("members")).isArray()) return false;
        const auto members = descriptor.value(QStringLiteral("members")).toArray();
        const int current = descriptor.value(QStringLiteral("current")).toInt(-1);
        if (current != Count && !members.contains(current)) return false;
        for (const auto member : members) {
            const int p = member.toInt(-1);
            if (p < 0 || p >= Count || seen[p]) return false;
            seen[p] = true;
        }
    }
    if (std::find(seen.begin(), seen.end(), false) != seen.end()) return false;
    for (auto& g : m_groups)
        while (g.tabs->count()) g.tabs->removeTab(0);
    for (int p = 0; p < Count; ++p) m_open[p] = open[p].toBool();
    for (int g = 0; g < Count; ++g) {
        const auto descriptor = groups[g].toObject();
        const auto members = descriptor.value(QStringLiteral("members")).toArray();
        for (const auto p : members) moveTab(Panel(p.toInt()), g);
        const int current = descriptor.value(QStringLiteral("current")).toInt(Count);
        if (current >= 0 && current < Count && m_open[current])
            m_groups[g].tabs->setCurrentWidget(m_contents[current]);
    }
    if (!restoreState(docks, LayoutVersion)) return false;
    for (int g = 0; g < Count; ++g) m_groups[g].dock->setVisible(!groupTitle(g).isEmpty());
    return true;
}

bool NavigationPanels::restoreLegacy(const QByteArray& state)
{
    // Up to 0.3.28 each original dock name denoted exactly one panel. Restore that
    // topology first, then convert each shared native tab stack into one carrier.
    m_open.fill(true);
    for (int p = 0; p < Count; ++p) {
        moveTab(Panel(p), p);
        m_groups[p].dock->setWindowTitle(m_actions[p]->text());
        m_groups[p].dock->show();
    }
    if (!restoreState(state, LayoutVersion)) return false;
    std::array<QList<int>, Count> groups;
    std::array<QRect, Count> floatingGroupRect;
    std::array<int, Count> selected{};
    std::array<bool, Count> assigned{};
    std::array<bool, Count> wasActive{};
    for (int p = 0; p < Count; ++p) {
        auto* dock = m_groups[p].dock;
        m_open[p] = !dock->isHidden();
        wasActive[p] = m_open[p] && !dock->visibleRegion().isEmpty();
        QWidget* tabHost = dock->window();
        if (tabHost == window()) tabHost = this;
        for (auto* bar : tabHost->findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (bar->currentIndex() >= 0 && bar->tabText(bar->currentIndex()) == m_actions[p]->text())
                wasActive[p] = true;
        }
        selected[p] = p;
    }
    // Qt omits closed tabs from tabifiedDockWidgets(). Reveal them long enough to
    // recover their original groups, then apply the recorded visibility below.
    for (int p = 0; p < Count; ++p) {
        if (!m_open[p]) m_groups[p].dock->show();
    }
    if (layout()) layout()->activate();
    for (int p = 0; p < Count; ++p) {
        if (assigned[p]) continue;
        const auto* dock = m_groups[p].dock;
        auto* top = dock->window();
        const bool externalGroup = top != window() && top != dock;
        if (externalGroup) floatingGroupRect[p] = top->geometry();
        auto peers = tabifiedDockWidgets(m_groups[p].dock);
        groups[p].append(p);
        assigned[p] = true;
        for (int j = p + 1; j < Count; ++j) {
            const auto* other = m_groups[j].dock;
            const bool sameFloatGroup = externalGroup && other->window() == top;
            const bool dockedPeers = !externalGroup && !dock->isFloating() && !other->isFloating() &&
                                     peers.contains(m_groups[j].dock);
            if (assigned[j] || (!dockedPeers && !sameFloatGroup)) continue;
            groups[p].append(j);
            assigned[j] = true;
        }
        // The old public tab labels identify their stable panel IDs, including when
        // the reader is restoring before its top-level window becomes visible.
        QWidget* tabHost = externalGroup ? top : this;
        for (auto* bar : tabHost->findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly)) {
            QList<int> ordered;
            for (int t = 0; t < bar->count(); ++t) {
                for (int j : groups[p]) {
                    if (bar->tabText(t) == m_actions[j]->text() && !ordered.contains(j)) ordered.append(j);
                }
            }
            if (ordered.isEmpty() || ordered.size() != bar->count()) continue;
            for (int j : groups[p]) if (!ordered.contains(j)) ordered.append(j);
            groups[p] = ordered;
            break;
        }
        for (int j : groups[p]) if (m_open[j] && wasActive[j]) selected[p] = j;
    }
    for (int p = 0; p < Count; ++p) {
        if (groups[p].isEmpty()) continue;
        for (int member : groups[p]) {
            if (member == p) continue;
            auto* old = m_groups[member].dock;
            removeDockWidget(old);
            addDockWidget(Qt::LeftDockWidgetArea, old);
            old->hide();
            moveTab(Panel(member), p);
        }
        auto& group = m_groups[p];
        if (floatingGroupRect[p].isValid()) {
            removeDockWidget(group.dock);
            addDockWidget(Qt::LeftDockWidgetArea, group.dock);
            reposition(group.dock, floatingGroupRect[p].topLeft(), floatingGroupRect[p].size());
        }
        for (int member : groups[p])
            group.tabs->setTabVisible(group.tabs->indexOf(m_contents[member]), m_open[member]);
        for (int t = 0; t < groups[p].size(); ++t)
            group.tabs->tabBar()->moveTab(group.tabs->indexOf(m_contents[groups[p][t]]), t);
        if (m_open[selected[p]]) group.tabs->setCurrentWidget(m_contents[selected[p]]);
        group.dock->setVisible(!groupTitle(p).isEmpty());
    }
    return true;
}

void NavigationPanels::restoreLayout(const QByteArray& state, bool visible, int defaultWidth)
{
    stopDrag();
    {
        QScopedValueRollback guard(m_changing, true);
        const bool restored = !state.isEmpty() && (state.startsWith(LayoutPrefix) ? restoreGroups(state) : restoreLegacy(state));
        if (!restored) { resetLayout(); setDockWidths(defaultWidth); }
        if (anyOpen() != visible) setAllOpen(visible);
    }
    syncGroups();
}
}
