// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QMainWindow>
#include <array>

class QAction;
class QDockWidget;

namespace propernotes {

class NavigationPanels final : public QMainWindow {
    Q_OBJECT
public:
    enum Panel { Outline, Pages, Annotations, Count };
    NavigationPanels(QWidget* outline, QWidget* pages, QWidget* annotations, QWidget* parent);
    ~NavigationPanels() override;
    QAction* action(Panel panel) const { return m_actions[panel]; }
    bool presented(Panel panel) const { return m_presented[panel]; }
    bool anyOpen() const;
    QByteArray layoutState() const;
    void restoreLayout(const QByteArray& state, bool visible, int defaultWidth);
    void setAllOpen(bool open);
    void setDockWidths(int width);
signals:
    void layoutEdited();
    void panelPresentationChanged(Panel panel, bool presented);
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    void resetLayout();
    std::array<QDockWidget*, Count> m_docks{};
    std::array<QAction*, Count> m_actions{};
    std::array<bool, Count> m_presented{};
};

}
