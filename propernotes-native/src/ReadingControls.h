// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QObject>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <functional>

class QAction;
class QFrame;
class QMenu;
class QToolButton;
class QWidget;

namespace propernotes {
// Child overlays, never separate windows. Observe input without consuming it.
class ReadingControls final : public QObject {
    Q_OBJECT
public:
    struct HistoryMenu {
        QStringList entries;
        std::function<void(int)> activate;
    };
    ReadingControls(QWidget* viewport, const QList<QAction*>& history,
                    const QList<QAction*>& edits,
                    std::function<HistoryMenu(QAction*)> historyEntries,
                    QAction* zoomOut, QAction* zoomIn, QMenu* viewMenu, QObject* parent);
    void setHideDelaysMs(int viewHistoryMs, int editHistoryMs, int zoomMs);
    void setPagePicker(QWidget* picker);
    void setZoom(qreal zoom);
    void revealHistory();
    void revealEdits();
    void revealZoom();
    void refreshAppearance();
    // Reserve full panels and their reveal buttons even while hidden.
    // Showing a transient HUD must not move another overlay out of its way.
    QList<QWidget*> reservedOverlays() const;
signals:
    void reservedGeometryChanged();
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    enum Group { ViewHistory, EditHistory, Zoom, GroupCount };
    void showHistoryMenu(Group group, QAction* action, const QPoint& position, HistoryMenu history);
    void place();
    void reveal(int group, bool automatic = false);
    void schedule(int group);
    bool held(int group) const;
    int groupOf(QWidget* widget) const;
    QWidget* m_viewport = nullptr;
    QPointer<QWidget> m_pagePicker;
    QFrame* m_panels[GroupCount]{};
    QToolButton* m_reveal[GroupCount]{};
    QToolButton* m_zoom = nullptr;
    QMenu* m_viewMenu = nullptr;
    std::function<HistoryMenu(QAction*)> m_historyEntries;
    QPointer<QMenu> m_historyMenu;
    int m_historyMenuGroup = -1;
    QTimer m_timers[GroupCount];
    QTimer m_placeTimer;
    QSet<int> m_contactHeld;
    int m_delayMs[GroupCount]{};
    int m_touchOpenedGroup = -1;
    bool m_placing = false;
};
}
