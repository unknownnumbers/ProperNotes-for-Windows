// SPDX-License-Identifier: GPL-3.0-only
#include "NavigationPanels.h"
#include <QAbstractButton>
#include <QApplication>
#include <QDockWidget>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QRegion>
#include <QScopedValueRollback>
#include <QTabBar>
#include <QTabWidget>
#include <algorithm>

namespace propernotes {
namespace {
int splitBand(const QWidget* tabs) { return std::clamp(tabs->height() / 7, 12, 34); }
int edgeBand(const QWidget* host) { return std::clamp(std::min(host->width(), host->height()) / 10, 12, 40); }
QRect edgeRect(QRect rect, Qt::DockWidgetArea edge, int size)
{
    if (edge == Qt::LeftDockWidgetArea) rect.setWidth(size);
    if (edge == Qt::RightDockWidgetArea) rect.setLeft(rect.right() - size + 1);
    if (edge == Qt::TopDockWidgetArea) rect.setHeight(size);
    if (edge == Qt::BottomDockWidgetArea) rect.setTop(rect.bottom() - size + 1);
    return rect;
}
}

NavigationPanels::Destination NavigationPanels::destinationAt(const QPoint& pos) const
{
    const auto* hit = QApplication::widgetAt(pos);
    if (!hit) return {};
    const int origin = groupOf(m_drag.source);
    for (int i = 0; i < Count; ++i) {
        const auto& g = m_groups[i];
        if (g.dock != hit && !g.dock->isAncestorOf(hit)) continue;
        if (origin == i) {
            if (!m_drag.whole) {
                const auto* bar = g.tabs->tabBar();
                if (hit == bar) {
                    const int index = bar->tabAt(bar->mapFromGlobal(pos));
                    if (index >= 0) return {Drop::Reorder, i, Qt::NoDockWidgetArea, index};
                }
            }
            if (m_drag.whole) return {};
        }
        const QPoint local = g.tabs->mapFromGlobal(pos);
        if (!g.dock->isFloating() && g.tabs->rect().contains(local)) {
            const auto* page = g.tabs->currentWidget();
            // The title and the tabs themselves always mean merge. Only the actual reading
            // area immediately below the tab row (or at its bottom) offers a split.
            if (page) {
                const QRect content(page->mapTo(g.tabs, QPoint()), page->size());
                if (edgeRect(content, Qt::TopDockWidgetArea, splitBand(g.tabs)).contains(local))
                    return {Drop::Above, i};
                if (edgeRect(content, Qt::BottomDockWidgetArea, splitBand(g.tabs)).contains(local))
                    return {Drop::Below, i};
            }
        }
        return origin == i ? Destination{Drop::Keep} : Destination{Drop::Tab, i};
    }
    // A different floating window or another instance can cover the main reader.
    if (hit->window() != window() || (hit != this && !isAncestorOf(hit))) return {};
    const QPoint local = mapFromGlobal(pos);
    for (auto edge : {Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea, Qt::TopDockWidgetArea, Qt::BottomDockWidgetArea}) {
        if (edgeRect(rect(), edge, edgeBand(this)).contains(local)) return {Drop::AtEdge, -1, edge};
    }
    return {};
}

void NavigationPanels::updatePreview(const Destination& target)
{
    m_drag.target = target;
    if (m_preview) m_preview->hide();
    const auto& from = m_groups[groupOf(m_drag.source)];
    const QString source = m_drag.whole ? groupTitle(groupOf(m_drag.source)) :
        from.tabs->tabText(from.tabs->indexOf(m_contents[m_drag.source]));
    QString prompt;
    QWidget* parent = nullptr;
    QRect area;
    QRegion mergeMask;
    if (target.group >= 0 && target.type != Drop::Reorder) {
        const auto& group = m_groups[target.group];
        parent = group.dock;
        const QString name = groupTitle(target.group);
        const auto* page = group.tabs->currentWidget();
        if (target.type == Drop::Tab) {
            prompt = QStringLiteral("「%1」→「%2」\n松开后合并为标签").arg(source, name);
            area = parent->rect();
            if (!group.dock->isFloating() && page) {
                const QRect content(page->mapTo(parent, QPoint()), page->size());
                mergeMask = QRegion(area).subtracted(edgeRect(content, Qt::TopDockWidgetArea, splitBand(group.tabs)))
                                         .subtracted(edgeRect(content, Qt::BottomDockWidgetArea, splitBand(group.tabs)));
            }
        } else if (page) {
            const bool above = target.type == Drop::Above;
            prompt = above ? QStringLiteral("松开后在「%1」上方分栏").arg(name)
                           : QStringLiteral("松开后在「%1」下方分栏").arg(name);
            area = edgeRect(QRect(page->mapTo(parent, QPoint()), page->size()),
                            above ? Qt::TopDockWidgetArea : Qt::BottomDockWidgetArea, splitBand(group.tabs));
        }
    } else if (target.type == Drop::AtEdge) {
        parent = this;
        area = edgeRect(rect(), target.edge, edgeBand(this));
        prompt = QStringLiteral("松开后停靠到窗口边缘");
    }
    if (parent && !area.isEmpty()) {
        if (!m_preview) {
            m_preview = new QLabel(parent);
            m_preview->setAttribute(Qt::WA_TransparentForMouseEvents);
            m_preview->setAlignment(Qt::AlignCenter);
            m_preview->setTextFormat(Qt::PlainText);
            m_preview->setWordWrap(true);
            m_preview->setStyleSheet(QStringLiteral("QLabel{background:rgba(15,75,124,204);color:white;"
                "border:3px solid #64ccff;border-radius:5px;font-weight:bold;padding:2px;}"));
        } else if (m_preview->parentWidget() != parent) m_preview->setParent(parent);
        m_preview->setGeometry(area);
        if (mergeMask.isEmpty()) m_preview->clearMask(); else m_preview->setMask(mergeMask);
        m_preview->setText(area.width() > 100 && area.height() > 38 ? prompt : QString());
        m_preview->show();
        m_preview->raise();
    }
    if (m_dragHint) {
        if (prompt.isEmpty()) {
            if (target.type == Drop::Reorder) prompt = QStringLiteral("松开后排列标签");
            else if (target.type == Drop::Keep) prompt = QStringLiteral("保留当前标签组");
            else prompt = QStringLiteral("「%1」 · 松开后悬浮").arg(source);
        }
        m_dragHint->setText(prompt);
        m_dragHint->adjustSize();
    }
}

void NavigationPanels::stopDrag()
{
    auto* handle = m_drag.handle;
    m_drag = {};
    if (m_preview) m_preview->hide();
    if (m_dragHint) m_dragHint->hide();
    if (handle && QWidget::mouseGrabber() == handle) handle->releaseMouse();
}

void NavigationPanels::place(int group, const Destination& target, QPoint topLeft, QSize size)
{
    auto* dock = m_groups[group].dock;
    if (target.type == Drop::None) { reposition(dock, topLeft, size); return; }
    if (dock->isFloating()) dock->setFloating(false);
    if (target.type == Drop::AtEdge) {
        removeDockWidget(dock);
        addDockWidget(target.edge, dock);
    } else {
        auto* other = m_groups[target.group].dock;
        removeDockWidget(dock);
        splitDockWidget(other, dock, Qt::Vertical);
        if (target.type == Drop::Above) {
            // Qt inserts below its first widget. Keeping the inserted slot as the
            // anchor preserves the target's original branch while swapping them.
            splitDockWidget(dock, other, Qt::Vertical);
            other->show();
        }
    }
    dock->show();
}

void NavigationPanels::dropAt(const QPoint& pos)
{
    const auto drag = m_drag;
    const Destination target = destinationAt(pos);
    stopDrag();
    // A drop is committed only when its destination agrees with the last visible cue.
    if (!drag.moving || target != drag.target || target.type == Drop::Keep) return;
    {
        QScopedValueRollback guard(m_changing, true);
        const int origin = groupOf(drag.source);
        if (origin < 0) return;
        auto& group = m_groups[origin];
        const QSize size = group.dock->size();
        if (target.type == Drop::Tab) {
            if (drag.whole) {
                while (group.tabs->count()) {
                    const auto* widget = group.tabs->widget(0);
                    for (int i = 0; i < Count; ++i) {
                        if (m_contents[i] == widget) { moveTab(Panel(i), target.group); break; }
                    }
                }
            } else moveTab(drag.source, target.group);
        } else if (target.type == Drop::Reorder) {
            if (target.tab >= 0) group.tabs->tabBar()->moveTab(group.tabs->indexOf(m_contents[drag.source]), target.tab);
        } else {
            const int moving = takeAsGroup(drag.source, drag.whole);
            if (moving >= 0) place(moving, target, pos - drag.offset, size);
        }
        activate(drag.source);
    }
    syncGroups();
}

bool NavigationPanels::dragEvent(QObject* watched, QEvent* event)
{
    const auto type = event->type();
    if (m_drag.handle) {
        if (type == QEvent::ShortcutOverride && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            event->accept();
            return true;
        }
        if ((type == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) ||
            (type == QEvent::UngrabMouse && watched == m_drag.handle) ||
            (type == QEvent::ApplicationStateChange && QGuiApplication::applicationState() != Qt::ApplicationActive) ||
            (type == QEvent::WindowDeactivate && watched == m_drag.handle->window()) ||
            ((type == QEvent::Hide || type == QEvent::Close) && watched == m_drag.handle)) {
            stopDrag();
            return type == QEvent::KeyPress;
        }
        if (watched != m_drag.handle) return false;
        if (type == QEvent::MouseButtonRelease) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) { dropAt(mouse->globalPosition().toPoint()); return true; }
        }
        if (type != QEvent::MouseMove) return false;
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (!mouse->buttons().testFlag(Qt::LeftButton)) { stopDrag(); return true; }
        const auto pos = mouse->globalPosition().toPoint();
        if (!m_drag.moving && (pos - m_drag.pressed).manhattanLength() < QApplication::startDragDistance()) return true;
        if (!m_drag.moving) {
            m_drag.moving = true;
            if (!m_dragHint) {
                m_dragHint = new QLabel(this, Qt::ToolTip | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
                m_dragHint->setAttribute(Qt::WA_ShowWithoutActivating);
                m_dragHint->setAttribute(Qt::WA_TransparentForMouseEvents);
                m_dragHint->setTextFormat(Qt::PlainText);
                m_dragHint->setAlignment(Qt::AlignCenter);
                m_dragHint->setStyleSheet(QStringLiteral("QLabel{background:#133c63;color:white;border:1px solid #9ad6ff;"
                                                       "border-radius:4px;padding:5px 8px;}"));
            }
            updatePreview(destinationAt(pos));
            m_dragHint->move(pos + QPoint(18, 20));
            m_dragHint->show();
        } else {
            const auto target = destinationAt(pos);
            if (target != m_drag.target) updatePreview(target);
            m_dragHint->move(pos + QPoint(18, 20));
        }
        return true;
    }
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick) return false;
    auto* mouse = static_cast<QMouseEvent*>(event);
    if (mouse->button() != Qt::LeftButton) return false;
    auto* receiver = qobject_cast<QWidget*>(watched);
    if (!receiver) return false;
    const QPoint pos = mouse->globalPosition().toPoint();
    for (int i = 0; i < Count; ++i) {
        const auto& g = m_groups[i];
        auto* bar = g.tabs->tabBar();
        auto* corner = g.tabs->cornerWidget(Qt::TopRightCorner);
        if (receiver != g.handle && receiver != bar && receiver != g.tabs && receiver != corner) continue;
        const QPoint local = g.tabs->mapFromGlobal(pos);
        // Depending on style, the strip between the final tab and the corner
        // controls may belong to the tab bar, the tab widget or its corner.
        const int headerBottom = std::max(bar->geometry().bottom(), corner ? corner->geometry().bottom() : -1);
        if (!g.tabs->rect().contains(local) || local.y() > headerBottom) continue;
        if (qobject_cast<QAbstractButton*>(g.tabs->childAt(local))) continue;
        const int index = receiver == bar ? bar->tabAt(bar->mapFromGlobal(pos)) : -1;
        bool whole = true;
        if (index >= 0) {
            g.tabs->setCurrentIndex(index);
            bar->setFocus(Qt::MouseFocusReason);
            for (int other = 0; other < bar->count(); ++other) {
                if (other != index && bar->isTabVisible(other)) { whole = false; break; }
            }
        }
        if (whole && type == QEvent::MouseButtonDblClick) {
            g.dock->setFloating(!g.dock->isFloating());
            g.dock->show();
            return true;
        }
        const Panel source = currentPanel(i);
        if (source == Count) return false;
        m_drag.handle = receiver;
        m_drag.source = source;
        m_drag.whole = whole;
        m_drag.pressed = pos;
        m_drag.offset = pos - g.dock->mapToGlobal(QPoint());
        m_drag.handle->grabMouse(Qt::ClosedHandCursor);
        return true;
    }
    return false;
}

bool NavigationPanels::eventFilter(QObject* watched, QEvent* event)
{
    if (dragEvent(watched, event)) return true;
    const auto type = event->type();
    if (!m_changing && (type == QEvent::Move || type == QEvent::Resize || type == QEvent::Close)) {
        for (int i = 0; i < Count; ++i) {
            if (watched != m_groups[i].dock) continue;
            if (type == QEvent::Close) {
                const auto panel = currentPanel(i);
                if (panel != Count) openPanel(panel, false);
                event->ignore();
                return true;
            }
            Q_EMIT layoutEdited();
            break;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}
}
