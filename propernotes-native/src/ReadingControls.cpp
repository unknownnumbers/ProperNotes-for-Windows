// SPDX-License-Identifier: GPL-3.0-only
#include "ReadingControls.h"
#include "AppPreferences.h"
#include "ToolIcon.h"
#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QMenu>
#include <QScopedValueRollback>
#include <QToolButton>
#include <QTouchEvent>
#include <algorithm>
#include <utility>

namespace propernotes {
ReadingControls::ReadingControls(QWidget* viewport, const QList<QAction*>& history,
                                 const QList<QAction*>& edits,
                                 QAction* zoomOut, QAction* zoomIn, QMenu* viewMenu, QObject* parent)
    : QObject(parent), m_viewport(viewport), m_viewMenu(viewMenu)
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
    };
    for (auto* action : history) add(m_panels[ViewHistory], action);
    for (auto* action : edits) add(m_panels[EditHistory], action);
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
        || m_contactHeld.contains(group) || m_touchOpenedGroup == group || (group == Zoom && m_viewMenu->isVisible());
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
