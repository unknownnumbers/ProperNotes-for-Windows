// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QMainWindow>
#include <QRegion>
#include <array>

class QAction;
class QDockWidget;
class QLabel;
class QPixmap;
class QMenu;
class QStackedWidget;
class QTabBar;

namespace propernotes {

class NavigationPanels final : public QMainWindow {
    Q_OBJECT
public:
    enum Panel { Outline, Pages, Annotations, Count };
    NavigationPanels(QWidget* outline, QWidget* pages, QWidget* annotations, QWidget* parent);
    ~NavigationPanels() override;
    void prepareForHostClose();
    QMenu* createPopupMenu() override;
    QAction* action(Panel panel) const { return m_actions[panel]; }
    bool presented(Panel panel) const { return m_presented[panel]; }
    bool anyOpen() const;
    bool panelsShareGroup(Panel a, Panel b) const;
    bool canMergePanels(Panel source, Panel target) const;
    void mergePanels(Panel source, Panel target);
    bool canFloatPanel(Panel panel) const;
    void floatPanel(Panel panel);
    QByteArray layoutState() const;
    void restoreLayout(const QByteArray& state, bool visible, int defaultWidth);
    void setAllOpen(bool open);
    void setReadingFocus(bool focused);
    void setDockWidths(int width);
signals:
    void layoutEdited();
    void panelPresentationChanged(Panel panel, bool presented);
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    struct Group {
        QDockWidget* dock = nullptr;
        QWidget* header = nullptr;
        QTabBar* bar = nullptr;
        QStackedWidget* pages = nullptr;
        QWidget* handle = nullptr;
    };
    enum class Drop { None, Tab, Above, Below, AtEdge, Reorder, Keep };
    struct Destination {
        Drop type = Drop::None;
        int group = -1;
        Qt::DockWidgetArea edge = Qt::NoDockWidgetArea;
        int tab = -1;
        bool operator==(const Destination&) const = default;
    };
    struct Drag {
        QWidget* handle = nullptr;
        Panel source = Count;
        bool whole = false;
        bool moving = false;
        QPoint pressed;
        QPoint offset;
        Destination target;
        QDockWidget* maskedOrigin = nullptr;
        QRegion savedMask;
    };
    int groupOf(Panel panel) const;
    int tabIndex(int group, Panel panel) const;
    int tabAtGlobal(int group, const QPoint& global) const;
    QRect displayedTabRect(int group, int tab) const;
    QPixmap dragImage(int group) const;
    Panel panelAt(int group, int index) const;
    void clearTabs(int group);
    void selectPanel(int group, Panel panel);
    Panel currentPanel(int group) const;
    QString groupTitle(int group) const;
    void moveTab(Panel panel, int group);
    void reposition(QDockWidget* dock, QPoint pos, QSize size, bool pointerAnchored = false);
    int takeAsGroup(Panel panel, bool whole);
    void openPanel(Panel panel, bool open);
    void syncGroups(bool restoreVisibility = false);
    void activate(Panel panel);
    void place(int group, const Destination& target, QPoint topLeft, QSize size);
    Destination destinationAt(const QPoint& pos) const;
    void updatePreview(const Destination& target);
    void beginDragFeedback(const QPoint& pos);
    void stopDrag();
    void dropAt(const QPoint& pos);
    bool dragEvent(QObject* watched, QEvent* event);
    void resetLayout();
    bool restoreGroups(const QByteArray& state);
    bool restoreLegacy(const QByteArray& state);
    std::array<Group, Count> m_groups{};
    QByteArray m_layoutBeforeFocus;
    std::array<bool, Count> m_visibleBeforeFocus{};
    std::array<QWidget*, Count> m_contents{};
    std::array<QAction*, Count> m_actions{};
    std::array<bool, Count> m_presented{};
    std::array<bool, Count> m_open{true, true, true};
    Drag m_drag;
    QLabel* m_preview = nullptr;
    QLabel* m_dragHint = nullptr;
    QLabel* m_dragImage = nullptr;
    bool m_changing = false;
};

}
