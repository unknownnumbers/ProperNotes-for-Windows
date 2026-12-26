// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "OutlineData.h"

#include <QWidget>

class QLabel;
class QPushButton;
class QResizeEvent;

namespace propernotes {

class OutlinePane final : public QWidget {
    Q_OBJECT
public:
    explicit OutlinePane(QWidget* parent = nullptr);

    void setOutline(const OutlineTree& outline, bool writable);
    void clearOutline();
    void setWritable(bool writable);
    std::optional<int> chooseTargetPage(const OutlineEntry& entry, int currentPage, int pageCount);
    QSize minimumSizeHint() const override;

signals:
    void addRequested();
    void entryActivated(const propernotes::OutlineEntry& entry);
    void targetChangeRequested(const propernotes::OutlineEntry& entry);
    void outlineEdited(const OutlineTree& proposed, const QString& description);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    class TreeWidget;
    enum class DropPlace { Before, After, Child, Root };

    void openItemMenu(const QPoint& position);
    void activateEntry(quint64 id);
    void offerMove(quint64 sourceId, quint64 targetId, DropPlace place);
    void updateEmptyMessage();

    OutlineTree m_outline;
    TreeWidget* m_tree = nullptr;
    QLabel* m_empty = nullptr;
    QPushButton* m_add = nullptr;
    quint64 m_generation = 0;
    bool m_hasDocument = false;
    bool m_writable = false;
    bool m_compact = false;
};

} // namespace propernotes
