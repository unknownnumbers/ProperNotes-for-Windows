// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QListWidget>
#include <QPersistentModelIndex>
#include <QTimer>

class QToolButton;

namespace propernotes {

class SidebarPageList final : public QListWidget {
    Q_OBJECT
public:
    explicit SidebarPageList(QWidget* parent = nullptr);
    void addPage(int number, QSizeF points);
    QToolButton* addAppendRow(const QIcon& icon);
    QSize minimumSizeHint() const override;
    QSize paperSize(QSizeF points) const;
    qreal rasterScale(QSizeF points) const;

signals:
    void previewSizeChanged();

protected:
    bool viewportEvent(QEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void scheduleLayout();
    QTimer m_resizeTimer;
    bool m_keepBottom = false;
    QPersistentModelIndex m_topIndex;
    qreal m_topFraction = 0;
};

} // namespace propernotes
