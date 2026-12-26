// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ReaderShortcuts.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QTreeWidget;

namespace propernotes {
class ShortcutEditor final : public QWidget {
public:
    explicit ShortcutEditor(const ShortcutOverrides& value, QWidget* parent = nullptr);
    ShortcutOverrides overrides() const { return m_value; }

private:
    const ReaderCommand* current() const;
    void refresh();
    void showCommand();
    void setBinding(const QString& key);
    void updateCommand(QStringList keys);

    ShortcutOverrides m_value;
    QTreeWidget* m_list = nullptr;
    QComboBox* m_slot = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_clear = nullptr;
    QPushButton* m_reset = nullptr;
    QLabel* m_feedback = nullptr;
};
} // namespace propernotes
