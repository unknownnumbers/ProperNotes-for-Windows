// SPDX-License-Identifier: GPL-3.0-only
#include "ShortcutEditor.h"

#include <QComboBox>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <functional>
#include <utility>

namespace propernotes {
namespace {
class CaptureButton final : public QPushButton {
public:
    explicit CaptureButton(std::function<void(const QString&)> submit) : m_submit(std::move(submit))
    {
        setAutoDefault(false);
        setCheckable(true);
        connect(this, &QPushButton::toggled, this, [this](bool active) {
            setText(active ? QStringLiteral("请按组合键…") : QStringLiteral("录入快捷键"));
            if (active) setFocus(Qt::OtherFocusReason);
        });
        setText(QStringLiteral("录入快捷键"));
    }
protected:
    bool event(QEvent* event) override
    {
        // Intercept Tab and Esc before dialog traversal and rejection. Losing
        // focus cancels recording, so a click elsewhere never changes a key.
        if (isChecked()) {
            if (event->type() == QEvent::FocusOut) setChecked(false);
            if (event->type() == QEvent::ShortcutOverride) {
                event->accept();
                return true;
            }
            if (event->type() == QEvent::KeyPress) {
                auto* key = static_cast<QKeyEvent*>(event);
                event->accept();
                if (key->isAutoRepeat() || key->key() == Qt::Key_Control || key->key() == Qt::Key_Shift
                    || key->key() == Qt::Key_Alt || key->key() == Qt::Key_Meta) return true;
                setChecked(false);
                if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) return true;
                m_submit(recordedKey(key->keyCombination()));
                return true;
            }
        }
        return QPushButton::event(event);
    }
private:
    std::function<void(const QString&)> m_submit;
};
} // namespace

ShortcutEditor::ShortcutEditor(const ShortcutOverrides& value, QWidget* parent)
    : QWidget(parent), m_value(value)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* help = new QLabel(QStringLiteral("选择操作和键位，点“录入快捷键”后按一次组合键。每项最多 3 个。按 Esc 取消录入。"
        "在画布上按住空格可临时平移。输入文字和打开对话框时保留原有按键。点“应用设置”后生效。"));
    help->setWordWrap(true);
    layout->addWidget(help);
    auto* search = new QLineEdit;
    search->setPlaceholderText(QStringLiteral("查找操作或快捷键"));
    search->setClearButtonEnabled(true);
    layout->addWidget(search);

    m_list = new QTreeWidget;
    m_list->setAccessibleName(QStringLiteral("可设置的快捷键"));
    m_list->setMinimumHeight(185);
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setHeaderLabels({QStringLiteral("操作"), QStringLiteral("当前快捷键")});
    m_list->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    for (const auto& command : readerCommands())
        new QTreeWidgetItem(m_list, QStringList{command.name, QString()});
    layout->addWidget(m_list, 1);

    auto* bindings = new QHBoxLayout;
    m_slot = new QComboBox;
    m_slot->setAccessibleName(QStringLiteral("替换已有快捷键或添加组合"));
    m_record = new CaptureButton([this](const QString& key) { setBinding(key); });
    m_clear = new QPushButton(QStringLiteral("清除此键"));
    bindings->addWidget(m_slot, 1);
    bindings->addWidget(m_record);
    bindings->addWidget(m_clear);
    layout->addLayout(bindings);
    auto* reset = new QHBoxLayout;
    m_reset = new QPushButton(QStringLiteral("恢复本项默认"));
    auto* all = new QPushButton(QStringLiteral("全部恢复默认"));
    reset->addWidget(m_reset);
    reset->addWidget(all);
    reset->addStretch();
    layout->addLayout(reset);
    for (auto* button : {m_clear, m_reset, all}) button->setAutoDefault(false);

    m_feedback = new QLabel;
    m_feedback->setWordWrap(true);
    m_feedback->setTextFormat(Qt::PlainText);
    m_feedback->setMinimumHeight(2 * fontMetrics().lineSpacing());
    layout->addWidget(m_feedback);

    connect(m_list, &QTreeWidget::currentItemChanged, this, [this] { showCommand(); });
    connect(m_slot, &QComboBox::currentIndexChanged, this, [this](int index) {
        const auto* command = current();
        m_clear->setEnabled(command && index >= 0 && index < commandKeys(*command, m_value).size());
    });
    connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        QTreeWidgetItem* first = nullptr;
        for (int i = 0; i < m_list->topLevelItemCount(); ++i) {
            auto* row = m_list->topLevelItem(i);
            row->setHidden(!(row->text(0) + QLatin1Char(' ') + row->text(1)).contains(text.trimmed(), Qt::CaseInsensitive));
            if (!first && !row->isHidden()) first = row;
        }
        if (!current()) m_list->setCurrentItem(first);
        showCommand();
    });
    connect(m_clear, &QPushButton::clicked, this, [this] {
        if (const auto* command = current()) {
            auto keys = commandKeys(*command, m_value);
            const int index = m_slot->currentIndex();
            if (index < 0 || index >= keys.size()) return;
            keys.removeAt(index);
            updateCommand(keys);
        }
    });
    connect(m_reset, &QPushButton::clicked, this, [this] {
        if (const auto* command = current()) updateCommand(command->defaults);
    });
    connect(all, &QPushButton::clicked, this, [this, search] {
        m_value.clear();
        search->clear();
        refresh();
        m_feedback->setText(QStringLiteral("已恢复默认。点“应用设置”保存，或点“取消”放弃本次修改。"));
    });
    refresh();
    m_list->setCurrentItem(m_list->topLevelItem(0));
}

const ReaderCommand* ShortcutEditor::current() const
{
    auto* row = m_list->currentItem();
    if (!row || row->isHidden()) return nullptr;
    const int index = m_list->indexOfTopLevelItem(row);
    return index >= 0 && index < readerCommands().size() ? &readerCommands().at(index) : nullptr;
}

void ShortcutEditor::refresh()
{
    int i = 0;
    for (const auto& command : readerCommands()) {
        const auto keys = commandKeys(command, m_value);
        auto* item = m_list->topLevelItem(i++);
        const QString label = keys.isEmpty() ? QStringLiteral("未分配") : shortcutLabel(keys);
        item->setText(1, label);
        item->setToolTip(1, label.toHtmlEscaped());
    }
    showCommand();
}

void ShortcutEditor::showCommand()
{
    const auto* command = current();
    m_slot->clear();
    m_slot->setEnabled(command != nullptr);
    m_record->setEnabled(command != nullptr);
    m_reset->setEnabled(command && m_value.contains(command->id));
    m_clear->setEnabled(false);
    if (!command) {
        m_feedback->setText(QStringLiteral("请选择一个操作。"));
        return;
    }
    const auto keys = commandKeys(*command, m_value);
    for (const auto& key : keys) m_slot->addItem(shortcutLabel({key}));
    if (keys.size() < MaxBindingsPerCommand) m_slot->addItem(QStringLiteral("新增快捷键"));
    m_feedback->setText(QStringLiteral("“%1”的默认快捷键为%2。").arg(command->name,
        command->defaults.isEmpty() ? QStringLiteral("未分配") : shortcutLabel(command->defaults)));
}

void ShortcutEditor::setBinding(const QString& key)
{
    const auto* command = current();
    if (!command) return;
    auto keys = commandKeys(*command, m_value);
    const int index = m_slot->currentIndex();
    if (index < 0 || index > keys.size()) return;
    if (index == keys.size()) keys.append(key);
    else keys[index] = key;
    updateCommand(keys);
}

void ShortcutEditor::updateCommand(QStringList keys)
{
    const auto* command = current();
    if (!command) return;
    auto next = m_value;
    if (keys == command->defaults) next.remove(command->id);
    else next.insert(command->id, keys);
    const auto issue = shortcutProblem(next);
    if (!issue.isEmpty()) {
        m_feedback->setText(issue);
        return;
    }
    m_value = std::move(next);
    refresh();
    m_feedback->setText(QStringLiteral("“%1”已更新。点“应用设置”保存。").arg(command->name));
}
} // namespace propernotes
