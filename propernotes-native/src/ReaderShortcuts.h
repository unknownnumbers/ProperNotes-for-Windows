// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QJsonObject>
#include <QKeySequence>
#include <QMap>
#include <QStringList>

namespace propernotes {
// Missing ids inherit defaults. An explicitly empty list disables the command.
using ShortcutOverrides = QMap<QString, QStringList>;
struct ReaderCommand {
    QString id;
    QString name;
    QStringList defaults;
};
constexpr int MaxBindingsPerCommand = 3;

const QList<ReaderCommand>& readerCommands();
QStringList commandKeys(const ReaderCommand& command, const ShortcutOverrides& overrides);
QString shortcutLabel(const QStringList& keys);
QString recordedKey(QKeyCombination combination);
QString shortcutProblem(const ShortcutOverrides& overrides);
QJsonObject shortcutsJson(const ShortcutOverrides& overrides);
bool readShortcuts(const QJsonValue& value, ShortcutOverrides& result);
} // namespace propernotes
