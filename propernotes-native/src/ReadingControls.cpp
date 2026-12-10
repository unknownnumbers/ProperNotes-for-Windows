// SPDX-License-Identifier: GPL-3.0-only
#include "ReadingControls.h"
#include "AppPreferences.h"
#include "ToolIcon.h"
#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QScreen>
#include <QScopedValueRollback>
#include <QScroller>
#include <QScrollBar>
#include <QToolButton>
#include <QTouchEvent>
#include <QWidgetAction>
#include <algorithm>
#include <utility>

namespace propernotes {
ReadingControls::ReadingControls(QWidget* viewport, const QList<QAction*>& history,
                                 const QList<QAction*>& edits,
                                 std::function<HistoryMenu(QAction*)> historyEntries,
                                 QAction* zoomOut, QAction* zoomIn, QMenu* viewMenu, QObject* parent)
    : QObject(parent), m_viewport(viewport), m_viewMenu(viewMenu), m_historyEntries(std::move(historyEntries))
{
    const QString labels[GroupCount]{QStringLiteral("视角返回与前进"), QStringLiteral("撤销与重做"),
        QStringLiteral("缩放与视图")};
    for (int group = 0; group < GroupCount; ++group) {
        m_delayMs[group] = DefaultControlsHideDelayMs;
        m_panels[group] = new QFrame(viewport);
        m_panels[group]->setObjectName(QStringLiteral("readingHud"));
        m_panels[group]->setAutoFillBackground(true);
        m_panels[group]->setAttribute(Qt::WA_AcceptTouchEvents);
        auto* row = new QHBoxLayout(m_panels[group]);
        row->setContentsMargins(5, 5, 5, 5); row->setSpacing(2);
        m_reveal[group] = new QToolButton(viewport);
        configureReaderIconButton(m_reveal[group]);
        m_reveal[group]->setFocusPolicy(Qt::TabFocus);
        m_reveal[group]->setToolTip(labels[group]);
        m_reveal[group]->setAccessibleName(labels[group]);
        connect(m_reveal[group], &QToolButton::clicked, this, [this, group] {
            const bool keyboardFocus = m_reveal[group]->hasFocus();
            reveal(group);
            if (keyboardFocus) for (auto* button : m_panels[group]->findChildren<QToolButton*>()) {
                if (button->isEnabled()) {button->setFocus(Qt::TabFocusReason);break;}
            }
        });
        m_timers[group].setSingleShot(true);
        m_timers[group].setTimerType(Qt::PreciseTimer);
        connect(&m_timers[group], &QTimer::timeout, this, [this, group] {
            if (held(group)) {
                // A zero timer checks once after the current event. The next
                // leave, focus change or release schedules another check.
                if (m_delayMs[group] != 0) schedule(group);
                return;
            }
            m_panels[group]->hide(); m_reveal[group]->show();
        });
        m_panels[group]->hide();
    }
    auto add = [](QFrame* panel, QAction* action) {
        auto* button = new QToolButton(panel);
        button->setDefaultAction(action);configureReaderIconButton(button);
        // Keyboard focus holds a panel open. A mouse click should not keep it
        // open after the pointer leaves.
        button->setFocusPolicy(Qt::TabFocus);
        button->setAccessibleName(action->text());
        panel->layout()->addWidget(button);
        return button;
    };
    const auto addHistoryButtons = [&](Group group, const QList<QAction*>& actions) {
        auto* panel = m_panels[group];
        for (auto* action : actions) {
            auto* button = add(panel, action);
            const auto tip = action->text() + QStringLiteral("（右键查看历史）");
            action->setToolTip(tip);
            button->setAccessibleDescription(tip);
        }
    };
    addHistoryButtons(ViewHistory, history);
    addHistoryButtons(EditHistory, edits);
    add(m_panels[Zoom], zoomOut);
    m_zoom = new QToolButton(m_panels[Zoom]);
    m_zoom->setFocusPolicy(Qt::TabFocus);
    m_zoom->setMinimumSize(72, 44); m_zoom->setPopupMode(QToolButton::InstantPopup);
    m_zoom->setStyleSheet(QStringLiteral("QToolButton{padding:0 8px;border:0;border-radius:7px;}QToolButton::menu-indicator{width:0;height:0;}"));
    m_zoom->setMenu(viewMenu); m_zoom->setAccessibleName(QStringLiteral("缩放倍率与页面视图"));
    m_panels[Zoom]->layout()->addWidget(m_zoom); add(m_panels[Zoom], zoomIn);
    connect(viewMenu, &QMenu::aboutToShow, this, [this] { reveal(Zoom); });
    connect(viewMenu, &QMenu::aboutToHide, this, [this] { schedule(Zoom); });
    m_placeTimer.setSingleShot(true);
    m_placeTimer.setInterval(0);
    connect(&m_placeTimer, &QTimer::timeout, this, &ReadingControls::place);
    qApp->installEventFilter(this);
    connect(viewport, &QObject::destroyed, this, [this] {
        qApp->removeEventFilter(this);
        for (auto& timer : m_timers) timer.stop();
        m_placeTimer.stop();
        m_viewport = nullptr;
    });
    refreshAppearance(); place();
}

void ReadingControls::showHistoryMenu(Group group, QAction* action, const QPoint& position,
                                      HistoryMenu history)
{
    if (m_historyMenu) m_historyMenu->close();
    auto* menu = new QMenu(m_viewport);
    m_historyMenu = menu;
    m_historyMenuGroup = group;
    m_timers[group].stop();
    const auto& entries = history.entries;
    const QString title = QStringLiteral("%1历史（%2）").arg(action->text()).arg(entries.size());
    menu->addSection(title);
    if (entries.isEmpty()) {
        menu->addAction(QStringLiteral("暂无记录"))->setEnabled(false);
    } else {
        auto* list = new QListWidget(menu);
        list->setAccessibleName(title);
        list->setEditTriggers(QAbstractItemView::NoEditTriggers);
        list->setSelectionMode(QAbstractItemView::SingleSelection);
        list->setFocusPolicy(Qt::StrongFocus);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setUniformItemSizes(true);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        QScroller::grabGesture(list->viewport(), QScroller::TouchGesture);
        int width = list->fontMetrics().horizontalAdvance(title);
        for (qsizetype i = 0; i < entries.size(); ++i) {
            const QString row = QStringLiteral("%1.  %2").arg(i + 1).arg(entries[i]);
            auto* item = new QListWidgetItem(row, list);
            const QString hint = group == EditHistory
                ? QStringLiteral("%1最近 %2 步").arg(action->text()).arg(i + 1)
                : QStringLiteral("跳到这个位置");
            item->setToolTip(hint + QLatin1Char('\n') + entries[i]);
            item->setData(Qt::AccessibleDescriptionRole, hint);
            if (!action->isEnabled()) item->setFlags(Qt::NoItemFlags);
            width = std::max(width, list->fontMetrics().horizontalAdvance(row));
        }
        auto* screen = QApplication::screenAt(position);
        const QSize available = (screen ? screen : m_viewport->screen())->availableGeometry().size();
        const int rows = std::min(12, list->count());
        list->setFixedSize(std::min(std::max(220, width + list->verticalScrollBar()->sizeHint().width() + 24),
                                    std::max(100, available.width() - 32)),
                           std::min(rows * list->sizeHintForRow(0) + 2 * list->frameWidth() + 4,
                                    std::max(48, available.height() - 100)));
        auto* contents = new QWidgetAction(menu);
        contents->setDefaultWidget(list);
        menu->addAction(contents);
        const auto activate = [this, list, menu, choose = std::move(history.activate)](QListWidgetItem* item) {
            if (m_historyMenu != menu || !item || !(item->flags() & Qt::ItemIsEnabled)) return;
            const int steps = list->row(item) + 1;
            menu->close();
            if (steps > 0 && choose) choose(steps);
        };
        connect(list, &QListWidget::itemClicked, menu, activate);
        connect(list, &QListWidget::itemActivated, menu, activate);
        if (action->isEnabled()) {
            list->setCurrentRow(0);
            connect(menu, &QMenu::aboutToShow, list, [list] {
                QTimer::singleShot(0, list, [list] { if (list->isVisible()) list->setFocus(Qt::PopupFocusReason); });
            });
        }
    }
    connect(menu, &QMenu::aboutToHide, this, [this, menu, group] {
        if (m_historyMenu == menu) {
            m_historyMenu = nullptr;
            m_historyMenuGroup = -1;
            schedule(group);
        }
        menu->deleteLater();
    });
    menu->popup(position);
}
void ReadingControls::setHideDelaysMs(int viewHistoryMs, int editHistoryMs, int zoomMs)
{
    if (!m_viewport) return;
    const int delays[GroupCount]{viewHistoryMs, editHistoryMs, zoomMs};
    for (int group = 0; group < GroupCount; ++group) {
        const int delay = std::clamp(delays[group], MinControlsHideDelayMs, MaxControlsHideDelayMs);
        if (delay == m_delayMs[group]) continue;
        m_delayMs[group] = delay;
        m_reveal[group]->setAttribute(Qt::WA_AcceptTouchEvents, delay == 0);
        if (m_touchOpenedGroup == group && delay != 0) m_touchOpenedGroup = -1;
        if (m_panels[group]->isVisible()) schedule(group);
    }
}
void ReadingControls::setPagePicker(QWidget* picker)
{
    m_pagePicker = picker;
    place();
}
void ReadingControls::setZoom(qreal zoom)
{
    if(!m_viewport)return;
    const QString text=QString::number(zoom * 100, 'f', zoom < .1 ? 2 : 0) + QLatin1Char('%');
    if(m_zoom->text()==text)return;
    m_zoom->setText(text);
    // Hidden panels also need their final geometry before another overlay
    // decides where it may fit. Hidden QWidget move events can be deferred.
    place();
}
void ReadingControls::revealHistory() { reveal(ViewHistory, true); }
void ReadingControls::revealEdits() { reveal(EditHistory, true); }
void ReadingControls::revealZoom() { reveal(Zoom, true); }
void ReadingControls::refreshAppearance()
{
    if(!m_viewport)return;
    for (int group = 0; group < GroupCount; ++group)
        m_reveal[group]->setIcon(uiIcon(group == ViewHistory ? QStringLiteral("chevron-down") :
            QStringLiteral("chevron-up"), m_viewport->palette()));
    // QPalette follows the native theme, including high contrast.
    for (auto* panel : m_panels) panel->setStyleSheet(QStringLiteral("QFrame#readingHud {border:1px solid palette(mid);border-radius:12px;background:palette(window);}"));
    place();
}
QList<QWidget*> ReadingControls::reservedOverlays() const
{
    if(!m_viewport)return {};
    return {m_panels[ViewHistory], m_panels[EditHistory], m_panels[Zoom],
        m_reveal[ViewHistory], m_reveal[EditHistory], m_reveal[Zoom]};
}
void ReadingControls::place()
{
    if(!m_viewport||m_placing)return;
    const QScopedValueRollback<bool> placing(m_placing,true);
    constexpr int sideMargin = 12;
    constexpr int bottomMargin = 16;
    constexpr int gap = 8;
    const auto overlays = reservedOverlays();
    QList<QRect> before;
    for (const auto* widget : overlays) before.append(widget->geometry());
    QRect rects[GroupCount];
    for (int group = 0; group < GroupCount; ++group) {
        auto* panel = m_panels[group];
        panel->ensurePolished();
        panel->layout()->activate();
        panel->adjustSize();
        const int right = std::max(0, m_viewport->width() - panel->width());
        const int bottom = std::max(0, m_viewport->height() - panel->height());
        const int x = group == Zoom ? std::max(0, right - sideMargin) : std::min(sideMargin, right);
        const int y = group == ViewHistory ? std::min(sideMargin, bottom) : std::max(0, bottom - bottomMargin);
        rects[group] = QRect(QPoint(x, y), panel->size());
    }
    if (m_pagePicker && rects[ViewHistory].adjusted(0, 0, gap, 0).intersects(m_pagePicker->geometry()))
        rects[ViewHistory].moveTop(m_pagePicker->geometry().bottom() + gap + 1);
    if (rects[EditHistory].adjusted(0, 0, gap, 0).intersects(rects[Zoom]))
        rects[EditHistory].moveBottom(rects[Zoom].top() - gap - 1);

    for (int group = 0; group < GroupCount; ++group) {
        const auto& rect = rects[group];
        m_panels[group]->move(rect.topLeft());
        m_panels[group]->raise();
        const auto* revealButton = m_reveal[group];
        const int x = group == Zoom ? rect.right() - revealButton->width() + 1 : rect.left();
        const int y = rect.top() + (rect.height() - revealButton->height()) / 2;
        m_reveal[group]->move(x, y);
        m_reveal[group]->raise();
    }
    for (qsizetype index = 0; index < overlays.size(); ++index) {
        if (before[index] != overlays[index]->geometry()) {
            Q_EMIT reservedGeometryChanged();
            break;
        }
    }
}
void ReadingControls::reveal(int group, bool automatic)
{
    if (!m_viewport || (automatic && m_delayMs[group] == 0)) return;
    m_reveal[group]->hide(); m_panels[group]->show(); place(); schedule(group);
}
void ReadingControls::schedule(int group)
{
    if (m_viewport && m_panels[group]->isVisible()) m_timers[group].start(m_delayMs[group]);
}
bool ReadingControls::held(int group) const
{
    const auto* focus = QApplication::focusWidget();
    return m_panels[group]->underMouse() || (focus && (focus == m_panels[group] || m_panels[group]->isAncestorOf(focus)))
        || m_contactHeld.contains(group) || m_touchOpenedGroup == group || group == m_historyMenuGroup
        || (group == Zoom && m_viewMenu->isVisible());
}
int ReadingControls::groupOf(QWidget* widget) const
{
    if (!widget) return -1;
    for (int group = 0; group < GroupCount; ++group)
        if (widget == m_panels[group] || m_panels[group]->isAncestorOf(widget) || widget == m_reveal[group]) return group;
    return -1;
}
bool ReadingControls::eventFilter(QObject* watched, QEvent* event)
{
    if (!m_viewport) return false;
    const auto type = event->type();
    if (m_touchOpenedGroup >= 0 && (type == QEvent::MouseButtonPress || type == QEvent::TabletPress ||
        type == QEvent::TouchBegin || type == QEvent::KeyPress || type == QEvent::WindowDeactivate)) {
        const int opened = std::exchange(m_touchOpenedGroup, -1);
        schedule(opened);
    }
    // A grab may finish outside the panel or be synthesized as mouse input.
    // Restart only the timers for controls that actually held a contact.
    if (type == QEvent::TouchEnd || type == QEvent::TouchCancel || type == QEvent::MouseButtonRelease
        || type == QEvent::TabletRelease || type == QEvent::WindowDeactivate) {
        for (int group : m_contactHeld) schedule(group);
        m_contactHeld.clear();
    }
    if (watched == m_viewport && (type == QEvent::Resize || type == QEvent::Show)) place();
    if (watched == m_pagePicker.data() && (type == QEvent::Resize || type == QEvent::Move || type == QEvent::Show))
        m_placeTimer.start();
    auto* widget = qobject_cast<QWidget*>(watched);
    const int group = groupOf(widget);
    if (type == QEvent::ContextMenu && (group == ViewHistory || group == EditHistory)) {
        auto* context = static_cast<QContextMenuEvent*>(event);
        auto* button = qobject_cast<QToolButton*>(widget);
        if (!button && widget == m_panels[group])
            button = qobject_cast<QToolButton*>(widget->childAt(context->pos()));
        if (button && button->defaultAction()) {
            auto* action = button->defaultAction();
            const auto position = context->reason() == QContextMenuEvent::Keyboard
                ? button->mapToGlobal(button->rect().center()) : context->globalPos();
            showHistoryMenu(static_cast<Group>(group), action, position, m_historyEntries(action));
            event->accept();
            return true;
        }
    }
    if(!m_placing&&(group>=0||watched==m_viewport)&&
        (type==QEvent::FontChange||type==QEvent::StyleChange||
         type==QEvent::PaletteChange||type==QEvent::LayoutRequest))
        m_placeTimer.start();
    if (group >= 0) {
        if (m_delayMs[group] == 0 && widget == m_reveal[group]) {
            // A touch-opened panel stays available for the next contact, since
            // the first tap provides no persistent mouse hover.
            if (type == QEvent::TouchEnd) {
                const auto* touch = static_cast<QTouchEvent*>(event);
                if (!touch->points().isEmpty() && widget->rect().contains(touch->points().first().position().toPoint())) {
                    m_touchOpenedGroup = group;
                    reveal(group);
                }
            }
            if (type == QEvent::TouchBegin || type == QEvent::TouchUpdate ||
                type == QEvent::TouchEnd || type == QEvent::TouchCancel) {
                event->accept();
                return true;
            }
        }
        switch (type) {
        case QEvent::Enter: case QEvent::Wheel:
            reveal(group); break;
        case QEvent::FocusIn:
            if (widget != m_reveal[group]) reveal(group);
            break;
        case QEvent::TouchBegin:
            m_contactHeld.insert(group);
            reveal(group);
            break;
        case QEvent::MouseButtonPress: case QEvent::MouseButtonDblClick: case QEvent::TabletPress:
            m_contactHeld.insert(group); break;
        case QEvent::Leave: case QEvent::FocusOut:
            schedule(group); break;
        default: break;
        }
    }
    return QObject::eventFilter(watched, event);
}
}
