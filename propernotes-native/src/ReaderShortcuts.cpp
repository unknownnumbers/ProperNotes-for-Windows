// SPDX-License-Identifier: GPL-3.0-only
#include "ReaderShortcuts.h"

#include <QJsonArray>
#include <QSet>

namespace propernotes {
const QList<ReaderCommand>& readerCommands()
{
    static const QList<ReaderCommand> commands{
        {"newPaper", QStringLiteral("新建纸张文档"), {"Ctrl+N"}},
        {"open", QStringLiteral("打开 PDF"), {"Ctrl+O"}},
        {"save", QStringLiteral("保存 PDF"), {"Ctrl+S"}},
        {"saveAs", QStringLiteral("另存为"), {"Ctrl+Shift+S"}},
        {"search", QStringLiteral("搜索正文"), {"Ctrl+F"}},
        {"closeTab", QStringLiteral("关闭当前标签"), {"Ctrl+W"}},
        {"nextTab", QStringLiteral("下一个标签"), {"Ctrl+Tab"}},
        {"previousTab", QStringLiteral("上一个标签"), {"Ctrl+Shift+Tab"}},
        {"settings", QStringLiteral("设置"), {}},
        {"backups", QStringLiteral("备份管理"), {}},
        {"undo", QStringLiteral("撤销"), {"Ctrl+Z"}},
        {"redo", QStringLiteral("重做"), {"Ctrl+Y", "Ctrl+Shift+Z"}},
        {"selectAll", QStringLiteral("全选当前页批注"), {"Ctrl+A"}},
        {"cutAnnotations", QStringLiteral("剪切批注"), {"Ctrl+X"}},
        {"copyAnnotations", QStringLiteral("复制批注或所选正文"), {"Ctrl+C"}},
        {"pasteAnnotations", QStringLiteral("粘贴批注"), {"Ctrl+V"}},
        {"deleteSelection", QStringLiteral("删除所选批注"), {"Del", "Backspace"}},
        {"deselect", QStringLiteral("取消手势或选择"), {"Esc"}},
        {"toolPen", QStringLiteral("笔"), {"P"}},
        {"toolHighlighter", QStringLiteral("自由荧光笔"), {"H"}},
        {"toolEraser", QStringLiteral("橡皮"), {"E"}},
        {"toolSelect", QStringLiteral("选择批注"), {"V"}},
        {"toolRectangleSelect", QStringLiteral("矩形框选"), {}},
        {"toolLasso", QStringLiteral("套索选择"), {}},
        {"toolPan", QStringLiteral("平移"), {}},
        {"toolText", QStringLiteral("选择 PDF 文字"), {}},
        {"toolLine", QStringLiteral("直线"), {}},
        {"toolArrow", QStringLiteral("箭头"), {}},
        {"toolRectangle", QStringLiteral("矩形"), {}},
        {"toolEllipse", QStringLiteral("椭圆"), {}},
        {"toolTextbox", QStringLiteral("文字框"), {}},
        {"toolNote", QStringLiteral("便笺"), {}},
        {"highlight", QStringLiteral("正文高亮"), {}},
        {"underline", QStringLiteral("正文下划线"), {}},
        {"strikeOut", QStringLiteral("正文删除线"), {}},
        {"squiggly", QStringLiteral("正文波浪线"), {}},
        {"toolLock", QStringLiteral("持续使用工具"), {}},
        {"inputFollowsTool", QStringLiteral("输入跟随工具"), {}},
        {"navBack", QStringLiteral("返回阅读位置"), {"Alt+Left"}},
        {"navForward", QStringLiteral("前进阅读位置"), {"Alt+Right"}},
        {"previousPage", QStringLiteral("上一页或双页组"), {}},
        {"nextPage", QStringLiteral("下一页或双页组"), {}},
        {"pageOverview", QStringLiteral("展开页面"), {}},
        {"zoomIn", QStringLiteral("放大"), {"Ctrl+=", "Ctrl++"}},
        {"zoomOut", QStringLiteral("缩小"), {"Ctrl+-"}},
        {"fitWidth", QStringLiteral("适合宽度"), {}},
        {"fitPage", QStringLiteral("适合页面"), {}},
        {"fitHeight", QStringLiteral("适合高度"), {}},
        {"zoomLock", QStringLiteral("锁定缩放"), {}},
        {"annotationsVisible", QStringLiteral("显示批注"), {}},
        {"outline", QStringLiteral("书签面板"), {}},
        {"pages", QStringLiteral("页面面板"), {}},
        {"annotations", QStringLiteral("批注面板"), {}},
        {"favorites", QStringLiteral("显示收藏栏"), {}},
        {"collapseFavorites", QStringLiteral("折叠收藏栏"), {}},
        {"fullscreen", QStringLiteral("全屏或恢复"), {"F11"}},
        {"focus", QStringLiteral("专注阅读"), {"F9"}},
    };
    return commands;
}

QStringList commandKeys(const ReaderCommand& command, const ShortcutOverrides& overrides)
{
    return overrides.value(command.id, command.defaults);
}

QString shortcutLabel(const QStringList& keys)
{
    QStringList labels;
    for (const auto& key : keys)
        labels.append(QKeySequence::fromString(key, QKeySequence::PortableText).toString(QKeySequence::NativeText));
    return labels.join(QStringLiteral(" / "));
}

QString recordedKey(QKeyCombination combination)
{
    // Qt also matches keypad variants without KeypadModifier. Treat those as
    // aliases, not independent bindings that could dispatch two actions.
    auto mods = combination.keyboardModifiers();
    mods.setFlag(Qt::KeypadModifier, false);
    auto key = combination.key();
    if (key == Qt::Key_Backtab) {
        key = Qt::Key_Tab;
        mods.setFlag(Qt::ShiftModifier);
    }
    if (key == Qt::Key_Plus || (key == Qt::Key_Equal && mods.testFlag(Qt::ShiftModifier))) {
        key = Qt::Key_Plus;
        mods.setFlag(Qt::ShiftModifier, false);
    }
    if (key == Qt::Key_unknown || key == Qt::Key_AltGr || mods.testFlag(Qt::GroupSwitchModifier)) return {};
    return QKeySequence(QKeyCombination(mods, key)).toString(QKeySequence::PortableText);
}

static QString reservedReason(const QString& binding)
{
    if (binding.isEmpty() || binding.size() > 80) return QStringLiteral("无法识别此按键。");
    const auto sequence = QKeySequence::fromString(binding, QKeySequence::PortableText);
    if (sequence.count() != 1 || recordedKey(sequence[0]) != binding)
        return QStringLiteral("请使用单个按键或一个组合键。");
    const auto key = sequence[0].key();
    const auto mods = sequence[0].keyboardModifiers();
    const bool ctrl = mods.testFlag(Qt::ControlModifier);
    const bool alt = mods.testFlag(Qt::AltModifier);
    if (mods.testFlag(Qt::MetaModifier) || (ctrl && alt) || key == Qt::Key_Space
        || (alt && (key == Qt::Key_Tab || key == Qt::Key_F4 || key == Qt::Key_Escape))
        || (ctrl && key == Qt::Key_Escape))
        return QStringLiteral("此组合保留给系统或输入法。");
    if (key == Qt::Key_Return || key == Qt::Key_Enter || (key == Qt::Key_Tab && !ctrl)
        || key == Qt::Key_F10 || key == Qt::Key_Menu)
        return QStringLiteral("此按键用于焦点、确认或上下文菜单。");
    if ((key >= Qt::Key_Exclam && key <= Qt::Key_AsciiTilde)
        || (key >= Qt::Key_F1 && key <= Qt::Key_F24)
        || (key >= Qt::Key_Home && key <= Qt::Key_PageDown)
        || key == Qt::Key_Tab || key == Qt::Key_Escape || key == Qt::Key_Insert
        || key == Qt::Key_Backspace || key == Qt::Key_Delete) return {};
    return QStringLiteral("请使用字母、数字、符号、方向键、编辑键或功能键。");
}

QString shortcutProblem(const ShortcutOverrides& overrides)
{
    QSet<QString> known;
    QMap<QString, QString> used;
    for (const auto& command : readerCommands()) {
        known.insert(command.id);
        const auto keys = commandKeys(command, overrides);
        if (keys.size() > MaxBindingsPerCommand)
            return QStringLiteral("“%1”最多分配 3 个快捷键。").arg(command.name);
        for (const auto& key : keys) {
            const QString reason = reservedReason(key);
            if (!reason.isEmpty()) return QStringLiteral("“%1”的 %2 无法使用。%3").arg(command.name, key, reason);
            if (used.contains(key)) {
                const QString owner = used.value(key);
                if (owner == command.name) return QStringLiteral("“%1”重复使用了 %2。").arg(owner, key);
                return QStringLiteral("%1 同时分配给“%2”和“%3”。请先清除冲突的绑定。").arg(key, owner, command.name);
            }
            used.insert(key, command.name);
        }
    }
    for (auto it = overrides.cbegin(); it != overrides.cend(); ++it)
        if (!known.contains(it.key())) return QStringLiteral("此版本无法识别部分快捷键操作。");
    return {};
}

QJsonObject shortcutsJson(const ShortcutOverrides& overrides)
{
    QJsonObject result;
    for (auto it = overrides.cbegin(); it != overrides.cend(); ++it)
        result.insert(it.key(), QJsonArray::fromStringList(it.value()));
    return result;
}

bool readShortcuts(const QJsonValue& value, ShortcutOverrides& result)
{
    if (!value.isObject()) return false;
    const auto object = value.toObject();
    if (object.size() > readerCommands().size()) return false;
    ShortcutOverrides overrides;
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (!it.value().isArray() || it.value().toArray().size() > MaxBindingsPerCommand) return false;
        const auto keys = it.value().toArray();
        QStringList list;
        for (const auto& key : keys) {
            if (!key.isString() || key.toString().size() > 80) return false;
            list.append(key.toString());
        }
        overrides.insert(it.key(), list);
    }
    if (!shortcutProblem(overrides).isEmpty()) return false;
    result = overrides;
    return true;
}
} // namespace propernotes
