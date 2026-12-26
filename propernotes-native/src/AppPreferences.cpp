// SPDX-License-Identifier: GPL-3.0-only
#include "AppPreferences.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

namespace propernotes {
namespace {
constexpr qint64 MaximumSettingsBytes = 256 * 1024;
constexpr int MaximumRoots = 32;
constexpr int FullProfileSchemaVersion = 18;
constexpr int SettingsSchemaVersion = 24;
constexpr qsizetype MaximumNavigationLayoutBytes = 16 * 1024;
constexpr int MaximumSeedSources = 64;

using PortableVersion = std::array<int, 4>;

std::optional<PortableVersion> portableVersion(const QString& directoryName)
{
    static const QRegularExpression pattern(QStringLiteral(
        "^ProperNotes-for-Windows-(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})\\."
        "(0|[1-9][0-9]{0,5})-native-preview\\.([1-9][0-9]{0,5})-win-x64\\z"));
    const auto match = pattern.match(directoryName);
    if (!match.hasMatch()) return {};
    return PortableVersion{match.captured(1).toInt(), match.captured(2).toInt(),
                           match.captured(3).toInt(), match.captured(4).toInt()};
}

bool fail(QString* error, const QString& message)
{
    if (error)
        *error = message;
    return false;
}

bool directoryEntry(const QString& path)
{
    return !path.isEmpty() && path.size() <= 4096 &&
           !path.contains(QRegularExpression(QStringLiteral("[\\x00-\\x1f]"))) &&
           (path == QStringLiteral("Backups") || QDir::isAbsolutePath(path));
}

bool sameDirectory(const QString& a, const QString& b)
{
    return QDir::cleanPath(a).compare(QDir::cleanPath(b), Qt::CaseInsensitive) == 0;
}

bool exactKeys(const QJsonObject& object, const QStringList& keys)
{
    const QStringList actual = object.keys();
    return QSet<QString>(actual.begin(), actual.end()) == QSet<QString>(keys.begin(), keys.end());
}

bool integer(const QJsonValue& value, int low, int high)
{
    return value.isDouble() && std::isfinite(value.toDouble()) &&
           value.toDouble() == std::floor(value.toDouble()) && value.toDouble() >= low && value.toDouble() <= high;
}

QByteArray digest(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

bool plainParents(const QString& path, QString* error)
{
    QString current = QFileInfo(path).absolutePath();
    while (!current.isEmpty()) {
        const QFileInfo item(current);
        if (item.exists() && (!item.isDir() || item.isSymLink() || item.isJunction()))
            return fail(error, QStringLiteral("设置目录包含链接或非目录项，已停止读写。"));
        const QString parent = item.dir().absolutePath();
        if (parent == current)
            break;
        current = parent;
    }
    return true;
}

QString settingsPath(const QString& directory)
{
    return QDir(directory).filePath(QStringLiteral("propernotes-native-settings.json"));
}

QJsonObject canvasJson(const CanvasPreferences& options)
{
    return {{"wheelZoom", options.wheelZoom}, {"ctrlInverts", options.ctrlInverts},
            {"zoomAtPointer", options.zoomAtPointer}, {"middleLasso", options.middleLasso},
            {"zoomLocked", options.zoomLocked}, {"showAnnotations", options.showAnnotations},
            {"inkSmoothing", options.inkSmoothing}, {"immediateInk", options.immediateInk}};
}

bool readCanvas(const QJsonValue& value, CanvasPreferences& options)
{
    if (!value.isObject()) return false;
    const auto object = value.toObject();
    const auto keys = canvasJson({}).keys();
    if (!exactKeys(object, keys)) return false;
    for (const auto& key : keys) {
        if (key == QStringLiteral("inkSmoothing")) {
            if (!integer(object.value(key), 0, 100)) return false;
        } else if (!object.value(key).isBool()) return false;
    }
    options.wheelZoom = object.value("wheelZoom").toBool();
    options.ctrlInverts = object.value("ctrlInverts").toBool();
    options.zoomAtPointer = object.value("zoomAtPointer").toBool();
    options.middleLasso = object.value("middleLasso").toBool();
    options.zoomLocked = object.value("zoomLocked").toBool();
    options.showAnnotations = object.value("showAnnotations").toBool();
    options.inkSmoothing = object.value("inkSmoothing").toInt();
    options.immediateInk = object.value("immediateInk").toBool();
    return true;
}

QJsonObject generalPreferencesJson(const AppPreferenceValues& values)
{
    QJsonArray directories;
    for (const auto& path : values.backupDirectories)
        directories.append(path);
    const QJsonObject backup{{QStringLiteral("intervalMinutes"), values.backupIntervalMinutes},
                             {QStringLiteral("retainCount"), values.backupRetainCount},
                             {QStringLiteral("directory"), values.backupDirectory},
                             {QStringLiteral("knownDirectories"), directories}};
    const QJsonObject controlsHideDelay{{QStringLiteral("uniform"), values.uniformControlsHideDelay},
                                         {QStringLiteral("commonMs"), values.controlsHideDelayMs},
                                         {QStringLiteral("viewHistoryMs"), values.viewHistoryHideDelayMs},
                                         {QStringLiteral("editHistoryMs"), values.editHistoryHideDelayMs},
                                         {QStringLiteral("zoomMs"), values.zoomControlsHideDelayMs}};
    const auto& zoom = values.bookmarkZoom;
    const QJsonObject bookmarkZoom{{QStringLiteral("useDefault"), zoom.useDefault},
                                   {QStringLiteral("mode"), int(zoom.mode)},
                                   {QStringLiteral("percent"), zoom.percent},
                                   {QStringLiteral("includeFitPage"), zoom.includeFitPage}};
    return {{QStringLiteral("theme"), values.theme}, {QStringLiteral("sidebarVisible"), values.sidebarVisible},
            {QStringLiteral("sidebarWidth"), values.sidebarWidth},
            {QStringLiteral("navigationLayout"), QString::fromLatin1(values.navigationLayout.toBase64())},
            {QStringLiteral("penColor"), values.penColor.name(QColor::HexRgb)}, {QStringLiteral("penWidthPt"), values.penWidthPt},
            {QStringLiteral("backup"), backup}, {QStringLiteral("tools"), toolPreferencesJson(values.tools)},
            {QStringLiteral("editTextMarkups"), values.editTextMarkups},
            {QStringLiteral("lassoSelection"), values.lassoSelection},
            {QStringLiteral("defaultPaperStyle"), int(values.defaultPaperStyle)},
            {QStringLiteral("editHistoryLimit"), values.editHistoryLimit},
            {QStringLiteral("viewHistoryLimit"), values.viewHistoryLimit},
            {QStringLiteral("bookmarkZoom"), bookmarkZoom},
            {QStringLiteral("canvas"), canvasJson(values.canvas)},
            {QStringLiteral("shortcuts"), shortcutsJson(values.shortcuts)},
            {QStringLiteral("controlsHideDelay"), controlsHideDelay}};
}

void inheritDefaultFields(QJsonObject& values, const QJsonObject& source, const QJsonObject& defaults,
                          const QStringList& excluded = {})
{
    for (const auto& key : defaults.keys()) {
        const auto defaultValue = defaults.value(key);
        const auto sourceValue = source.value(key);
        if (!excluded.contains(key) && values.value(key) == defaultValue && sourceValue != defaultValue)
            values.insert(key, sourceValue);
    }
}

void mergeLegacyGeneral(QJsonObject& values, const AppPreferenceValues& source, const QJsonObject& defaults, int schema)
{
    auto sourceJson = generalPreferencesJson(source);
    const auto hideDelay = QStringLiteral("controlsHideDelay");
    if (schema >= 10 && schema < 14 && source.controlsHideDelayMs == 3000)
        sourceJson.insert(hideDelay, defaults.value(hideDelay)); // The older integer-second default was 3 seconds.
    const auto tools = QStringLiteral("tools");
    inheritDefaultFields(values, sourceJson, defaults, {tools});

    auto toolValues = values.value(tools).toObject();
    const auto toolSource = sourceJson.value(tools).toObject();
    const auto toolDefaults = defaults.value(tools).toObject();
    const auto pressureEnabled = QStringLiteral("pressureEnabled");
    const auto pressureSensitivity = QStringLiteral("pressureSensitivity");
    const auto shapes = QStringLiteral("shapes");
    inheritDefaultFields(toolValues, toolSource, toolDefaults, {pressureEnabled, pressureSensitivity, shapes});
    if (toolValues.value(pressureEnabled) == toolDefaults.value(pressureEnabled) &&
        toolValues.value(pressureSensitivity) == toolDefaults.value(pressureSensitivity)) {
        toolValues.insert(pressureEnabled, toolSource.value(pressureEnabled));
        toolValues.insert(pressureSensitivity, toolSource.value(pressureSensitivity));
    }
    auto shapeValues = toolValues.value(shapes).toObject();
    inheritDefaultFields(shapeValues, toolSource.value(shapes).toObject(), toolDefaults.value(shapes).toObject());
    toolValues.insert(shapes, shapeValues);
    values.insert(tools, toolValues);
}
} // namespace

AppPreferences::AppPreferences(QString applicationDirectory)
    : m_applicationDirectory(QFileInfo(applicationDirectory).canonicalFilePath()),
      m_applicationDirectoryAlias(QDir::cleanPath(std::move(applicationDirectory))) {}

QString AppPreferences::filePath() const
{
    return settingsPath(m_applicationDirectory);
}

QString AppPreferences::resolveDirectory(const QString& stored) const
{
    if (m_applicationDirectory.isEmpty())
        return {};
    return stored == QStringLiteral("Backups")
        ? QDir(m_applicationDirectory).filePath(QStringLiteral("Backups")) : QDir::cleanPath(stored);
}

QString AppPreferences::normalizeDirectory(const QString& selected) const
{
    const QString clean = QDir::cleanPath(selected.trimmed());
    return sameDirectory(clean, resolveDirectory(QStringLiteral("Backups"))) ||
           sameDirectory(clean, QDir(m_applicationDirectoryAlias).filePath(QStringLiteral("Backups")))
        ? QStringLiteral("Backups") : clean;
}

bool AppPreferences::validate(const AppPreferenceValues& value, QString* error)
{
    if (!validFavoriteTools(value.favorites, error)) return false;
    const auto shortcutError = shortcutProblem(value.shortcuts);
    if (!shortcutError.isEmpty()) return fail(error, shortcutError);
    if (value.canvas.inkSmoothing < 0 || value.canvas.inkSmoothing > 100)
        return fail(error, QStringLiteral("笔迹平滑度必须在 0 到 100 之间."));
    if (!validFavoritesBarPreferences(value.favoritesBar))
        return fail(error, QStringLiteral("工具收藏栏位置或布局无效，原设置保留。"));
    if (!validToolPreferences(value.tools))
        return fail(error, QStringLiteral("工具或阅读偏好无效，未覆盖设置。"));
    if (int(value.defaultPaperStyle) < int(PaperStyle::Blank) || int(value.defaultPaperStyle) > int(PaperStyle::Vertical))
        return fail(error, QStringLiteral("插页默认纸张样式无效，未覆盖设置。"));
    if (!QStringList{QStringLiteral("system"), QStringLiteral("light"), QStringLiteral("dark")}.contains(value.theme))
        return fail(error, QStringLiteral("界面主题无效。"));
    for (const int limit : {value.editHistoryLimit, value.viewHistoryLimit}) {
        if (limit < MinHistoryLimit || limit > MaxHistoryLimit)
            return fail(error, QStringLiteral("历史记录数量须在 %1 到 %2 之间。").arg(MinHistoryLimit).arg(MaxHistoryLimit));
    }
    const auto& zoom = value.bookmarkZoom;
    if (zoom.mode < BookmarkZoomMode::Percentage || zoom.mode > BookmarkZoomMode::FitHeight ||
        zoom.percent < MinBookmarkZoomPercent || zoom.percent > MaxBookmarkZoomPercent)
        return fail(error, QStringLiteral("目录书签的默认缩放无效。"));
    for (const int delay : {value.controlsHideDelayMs, value.viewHistoryHideDelayMs,
                            value.editHistoryHideDelayMs, value.zoomControlsHideDelayMs}) {
        if (delay < MinControlsHideDelayMs || delay > MaxControlsHideDelayMs || delay % ControlsHideDelayStepMs != 0)
            return fail(error, QStringLiteral("角落控件隐藏时间须为 0–30 秒，精确到 0.1 秒。"));
    }
    if (value.sidebarWidth < MinSidebarWidth || value.sidebarWidth > MaxSidebarWidth || value.navigationLayout.size() > MaximumNavigationLayoutBytes ||
        !value.penColor.isValid() || value.penColor.alpha() != 255 ||
        !std::isfinite(value.penWidthPt) || value.penWidthPt < 0.5 || value.penWidthPt > 24)
        return fail(error, QStringLiteral("侧栏或笔样式超出当前支持范围。"));
    if (value.backupIntervalMinutes < 1 || value.backupIntervalMinutes > 1440 || value.backupRetainCount < 0 || value.backupRetainCount > 1000)
        return fail(error, QStringLiteral("备份间隔须为 1–1440 分钟，每份 PDF 保留数量须为 0–1000。"));
    if (!directoryEntry(value.backupDirectory) || value.backupDirectories.isEmpty() || value.backupDirectories.size() > MaximumRoots)
        return fail(error, QStringLiteral("备份目录无效，或已登记目录超过 32 个。"));
    bool activeFound = false;
    QSet<QString> roots;
    for (const QString& root : value.backupDirectories) {
        if (!directoryEntry(root) || roots.contains(QDir::cleanPath(root).toCaseFolded()))
            return fail(error, QStringLiteral("备份目录登记包含无效或重复项。"));
        roots.insert(QDir::cleanPath(root).toCaseFolded());
        activeFound |= sameDirectory(root, value.backupDirectory);
    }
    return activeFound || fail(error, QStringLiteral("当前备份目录必须保留在登记列表中。"));
}

bool AppPreferences::readCurrent(bool* exists, QByteArray* bytes, QString* error) const
{
    if (!plainParents(filePath(), error))
        return false;
    const QFileInfo item(filePath());
    *exists = item.exists() || item.isSymLink() || item.isJunction();
    bytes->clear();
    if (!*exists)
        return true;
    if (!item.isFile() || item.isSymLink() || item.isJunction() || item.size() > MaximumSettingsBytes)
        return fail(error, QStringLiteral("设置文件不是普通文件，或超过 256 KiB；未覆盖它。"));
    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, QStringLiteral("无法读取设置文件：") + file.errorString());
    *bytes = file.read(MaximumSettingsBytes + 1);
    if (file.error() != QFileDevice::NoError || bytes->size() > MaximumSettingsBytes)
        return fail(error, QStringLiteral("设置文件读取失败或大小发生变化，未覆盖它。"));
    return true;
}

bool AppPreferences::load()
{
    m_values = {};
    m_loaded = true;
    m_writable = false;
    m_error.clear();
    if (m_applicationDirectory.isEmpty())
        return fail(&m_error, QStringLiteral("无法确认程序真实目录，设置与自动备份已暂停。"));
    QByteArray bytes;
    if (!readCurrent(&m_baselineExists, &bytes, &m_error))
        return false;
    m_baselineHash = m_baselineExists ? digest(bytes) : QByteArray();
    if (!m_baselineExists) {
        m_writable = true;
        AppPreferenceValues seeded;
        const bool inherited = seedPreferences(seeded);
        if (inherited && save(seeded)) return true;

        // An instance may have created the settings file while we found a seed.
        // Read it normally since the current program's settings take precedence.
        m_error.clear();
        if (!readCurrent(&m_baselineExists, &bytes, &m_error)) {
            m_writable = false;
            return false;
        }
        if (!m_baselineExists) {
            if (inherited) m_values = std::move(seeded);
            return true;
        }
        m_writable = false;
        m_baselineHash = digest(bytes);
    }
    if (!parseValues(bytes, m_values, &m_error)) return false;
    m_writable = true;
    return true;
}

bool AppPreferences::parseValues(const QByteArray& bytes, AppPreferenceValues& values, QString* error, int* schema) const
{
    QJsonParseError parse;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !document.isObject())
        return fail(error, QStringLiteral("设置文件已损坏；采用临时默认值，不覆盖原文件。"));
    const QJsonObject root = document.object();
    if (!integer(root.value(QStringLiteral("schemaVersion")), 1, SettingsSchemaVersion))
        return fail(error, QStringLiteral("设置版本不受支持；采用临时默认值，不覆盖原文件。"));
    QStringList rootKeys{QStringLiteral("schemaVersion"), QStringLiteral("theme"), QStringLiteral("sidebarVisible"), QStringLiteral("sidebarWidth"),
                        QStringLiteral("penColor"), QStringLiteral("penWidthPt"), QStringLiteral("backup")};
    const int schemaVersion = root.value(QStringLiteral("schemaVersion")).toInt();
    if (schemaVersion >= 24) rootKeys << QStringLiteral("canvas") << QStringLiteral("shortcuts");
    if (schemaVersion >= 21) rootKeys.append(QStringLiteral("bookmarkZoom"));
    if (schemaVersion >= 20) rootKeys.append(QStringLiteral("navigationLayout"));
    if (schemaVersion >= 2) rootKeys.append(QStringLiteral("tools"));
    if (schemaVersion >= 3) { rootKeys.append(QStringLiteral("favorites")); rootKeys.append(QStringLiteral("favoritesBar")); }
    if (schemaVersion >= 8) rootKeys.append(QStringLiteral("editTextMarkups"));
    if (schemaVersion >= 14) rootKeys.append(QStringLiteral("controlsHideDelay"));
    else if (schemaVersion >= 10) rootKeys.append(QStringLiteral("controlsHideDelaySeconds"));
    if (schemaVersion >= 15) rootKeys.append(QStringLiteral("defaultPaperStyle"));
    if (schemaVersion >= 16) rootKeys.append(QStringLiteral("lassoSelection"));
    if (schemaVersion >= 19) {
        rootKeys.append(QStringLiteral("editHistoryLimit"));
        rootKeys.append(QStringLiteral("viewHistoryLimit"));
    }
    if (!exactKeys(root, rootKeys))
        return fail(error, QStringLiteral("设置文件含未知字段；未覆盖原文件。"));
    const QJsonObject backup = root.value(QStringLiteral("backup")).toObject();
    if (!root.value(QStringLiteral("theme")).isString() || !root.value(QStringLiteral("sidebarVisible")).isBool() ||
        !integer(root.value(QStringLiteral("sidebarWidth")), schemaVersion >= 23 ? MinSidebarWidth : 112,
                 schemaVersion >= 20 ? MaxSidebarWidth : 400) ||
        !root.value(QStringLiteral("penColor")).isString() ||
        !root.value(QStringLiteral("penWidthPt")).isDouble() || !root.value(QStringLiteral("backup")).isObject() ||
        !exactKeys(backup, {QStringLiteral("intervalMinutes"), QStringLiteral("retainCount"), QStringLiteral("directory"), QStringLiteral("knownDirectories")}) ||
        !integer(backup.value(QStringLiteral("intervalMinutes")), 1, 1440) || !integer(backup.value(QStringLiteral("retainCount")), 0, 1000) ||
        !backup.value(QStringLiteral("directory")).isString() || !backup.value(QStringLiteral("knownDirectories")).isArray())
        return fail(error, QStringLiteral("设置字段类型或范围无效；未覆盖原文件。"));
    AppPreferenceValues candidate;
    if (schemaVersion >= 24 && !readCanvas(root.value("canvas"), candidate.canvas))
        return fail(error, QStringLiteral("画布导航或书写设置无效, 原设置文件保留."));
    if (schemaVersion >= 24 && !readShortcuts(root.value("shortcuts"), candidate.shortcuts))
        return fail(error, QStringLiteral("快捷键设置无效或存在冲突，原设置文件保留。"));
    if (schemaVersion >= 21) {
        const auto zoom = root.value(QStringLiteral("bookmarkZoom")).toObject();
        const auto useDefault = zoom.value(QStringLiteral("useDefault"));
        const auto mode = zoom.value(QStringLiteral("mode"));
        const auto percent = zoom.value(QStringLiteral("percent"));
        const auto includeFitPage = zoom.value(QStringLiteral("includeFitPage"));
        if (!exactKeys(zoom, {QStringLiteral("useDefault"), QStringLiteral("mode"), QStringLiteral("percent"),
                              QStringLiteral("includeFitPage")}) || !useDefault.isBool() || !includeFitPage.isBool() ||
            !integer(mode, int(BookmarkZoomMode::Percentage), int(BookmarkZoomMode::FitHeight)) ||
            !integer(percent, MinBookmarkZoomPercent, MaxBookmarkZoomPercent))
            return fail(error, QStringLiteral("目录书签的缩放设置无效，原设置文件保留。"));
        candidate.bookmarkZoom = {useDefault.toBool(), BookmarkZoomMode(mode.toInt()), percent.toInt(), includeFitPage.toBool()};
        // Schema 21 also serialized its factory zoom when saving unrelated settings.
        // Upgrade only that combination. The separate /Fit opt-in is independent.
        auto& bookmark = candidate.bookmarkZoom;
        if (schemaVersion == 21 && !bookmark.useDefault &&
            bookmark.mode == BookmarkZoomMode::Percentage && bookmark.percent == 100) {
            bookmark.useDefault = true;
            bookmark.mode = BookmarkZoomMode::FitPage;
        }
    }
    if (schemaVersion >= 20) {
        const auto layout = root.value(QStringLiteral("navigationLayout"));
        const auto encoded = layout.toString().toLatin1();
        if (!layout.isString() || encoded.size() > ((MaximumNavigationLayoutBytes + 2) / 3) * 4)
            return fail(error, QStringLiteral("导航布局设置无效，原设置文件保留。"));
        candidate.navigationLayout = QByteArray::fromBase64(encoded);
        if (candidate.navigationLayout.size() > MaximumNavigationLayoutBytes || candidate.navigationLayout.toBase64() != encoded)
            return fail(error, QStringLiteral("导航布局设置无效，原设置文件保留。"));
    }
    if (schemaVersion >= 19) {
        const auto editLimit = root.value(QStringLiteral("editHistoryLimit"));
        const auto viewLimit = root.value(QStringLiteral("viewHistoryLimit"));
        if (!integer(editLimit, MinHistoryLimit, MaxHistoryLimit) || !integer(viewLimit, MinHistoryLimit, MaxHistoryLimit))
            return fail(error, QStringLiteral("历史记录数量无效，原设置文件保留。"));
        candidate.editHistoryLimit = editLimit.toInt();
        candidate.viewHistoryLimit = viewLimit.toInt();
    }
    if (schemaVersion >= 16) {
        const auto lasso = root.value(QStringLiteral("lassoSelection"));
        if (!lasso.isBool())
            return fail(error, QStringLiteral("选择方式设置无效，原设置文件保留。"));
        candidate.lassoSelection = lasso.toBool();
    }
    if (schemaVersion >= 15) {
        const auto style = root.value(QStringLiteral("defaultPaperStyle"));
        if (!integer(style, int(PaperStyle::Blank), int(PaperStyle::Vertical)))
            return fail(error, QStringLiteral("插页默认纸张样式无效，原设置文件保留。"));
        candidate.defaultPaperStyle = PaperStyle(style.toInt());
    }
    if (schemaVersion >= 14) {
        const auto value = root.value(QStringLiteral("controlsHideDelay"));
        const auto delay = value.toObject();
        if (!value.isObject() || !exactKeys(delay, {QStringLiteral("uniform"), QStringLiteral("commonMs"),
                QStringLiteral("viewHistoryMs"), QStringLiteral("editHistoryMs"), QStringLiteral("zoomMs")}) ||
            !delay.value(QStringLiteral("uniform")).isBool())
            return fail(error, QStringLiteral("角落控件隐藏时间无效，原设置文件保留。"));
        for (const auto& key : {QStringLiteral("commonMs"), QStringLiteral("viewHistoryMs"),
                                QStringLiteral("editHistoryMs"), QStringLiteral("zoomMs")}) {
            if (!integer(delay.value(key), MinControlsHideDelayMs, MaxControlsHideDelayMs))
                return fail(error, QStringLiteral("角落控件隐藏时间无效，原设置文件保留。"));
        }
        candidate.uniformControlsHideDelay = delay.value(QStringLiteral("uniform")).toBool();
        candidate.controlsHideDelayMs = delay.value(QStringLiteral("commonMs")).toInt();
        candidate.viewHistoryHideDelayMs = delay.value(QStringLiteral("viewHistoryMs")).toInt();
        candidate.editHistoryHideDelayMs = delay.value(QStringLiteral("editHistoryMs")).toInt();
        candidate.zoomControlsHideDelayMs = delay.value(QStringLiteral("zoomMs")).toInt();
    } else if (schemaVersion >= 10) {
        const auto delay = root.value(QStringLiteral("controlsHideDelaySeconds"));
        if (!integer(delay, 1, 30))
            return fail(error, QStringLiteral("角落控件隐藏时间无效，原设置文件保留。"));
        const int ms = delay.toInt() * 1000;
        candidate.controlsHideDelayMs = ms;
        candidate.viewHistoryHideDelayMs = ms;
        candidate.editHistoryHideDelayMs = ms;
        candidate.zoomControlsHideDelayMs = ms;
    }
    if (schemaVersion >= 2 &&
        (!root.value(QStringLiteral("tools")).isObject()
         || !readToolPreferences(root.value(QStringLiteral("tools")).toObject(), candidate.tools, schemaVersion)))
        return fail(error, QStringLiteral("工具设置字段无效，原设置文件保留。"));
    if (schemaVersion >= 3 &&
        (!root.value(QStringLiteral("favorites")).isArray() || !root.value(QStringLiteral("favoritesBar")).isObject() ||
         !readFavoriteTools(root.value(QStringLiteral("favorites")).toArray(), candidate.favorites, schemaVersion) ||
         !readFavoritesBar(root.value(QStringLiteral("favoritesBar")).toObject(), candidate.favoritesBar, schemaVersion)))
        return fail(error, QStringLiteral("工具收藏或收藏栏设置无效，原设置文件保留。"));
    if (schemaVersion >= 8) {
        const auto editTextMarkups = root.value(QStringLiteral("editTextMarkups"));
        if (!editTextMarkups.isBool())
            return fail(error, QStringLiteral("正文审阅标记设置无效，原设置文件保留。"));
        candidate.editTextMarkups = editTextMarkups.toBool();
    }
    candidate.theme = root.value(QStringLiteral("theme")).toString();
    candidate.sidebarVisible = root.value(QStringLiteral("sidebarVisible")).toBool();
    candidate.sidebarWidth = root.value(QStringLiteral("sidebarWidth")).toInt();
    const QString color = root.value(QStringLiteral("penColor")).toString();
    if (!QRegularExpression(QStringLiteral("^#[0-9a-fA-F]{6}$")).match(color).hasMatch())
        return fail(error, QStringLiteral("设置中的笔颜色无效；未覆盖原文件。"));
    candidate.penColor = QColor(color);
    candidate.penWidthPt = root.value(QStringLiteral("penWidthPt")).toDouble();
    candidate.backupIntervalMinutes = backup.value(QStringLiteral("intervalMinutes")).toInt();
    candidate.backupRetainCount = backup.value(QStringLiteral("retainCount")).toInt();
    candidate.backupDirectory = backup.value(QStringLiteral("directory")).toString();
    candidate.backupDirectories.clear();
    for (const QJsonValue& entry : backup.value(QStringLiteral("knownDirectories")).toArray()) {
        if (!entry.isString())
            return fail(error, QStringLiteral("备份目录登记无效；未覆盖原文件。"));
        candidate.backupDirectories.append(entry.toString());
    }
    candidate.backupDirectory = normalizeDirectory(candidate.backupDirectory);
    for (QString& directory : candidate.backupDirectories)
        directory = normalizeDirectory(directory);
    if (!validate(candidate, error)) return false;
    if (schema) *schema = schemaVersion;
    values = std::move(candidate);
    return true;
}

QStringList AppPreferences::olderPortableDirectories(const QString& applicationDirectory)
{
    const QFileInfo current(QDir::cleanPath(applicationDirectory));
    const auto currentVersion = portableVersion(current.fileName());
    const auto absolutePath = current.absoluteFilePath();
    if (!currentVersion || !current.isDir() || !sameDirectory(current.canonicalFilePath(), absolutePath) ||
        !plainParents(settingsPath(absolutePath), nullptr))
        return {};

    const QFileInfoList entries = current.dir().entryInfoList(
        {QStringLiteral("ProperNotes-for-Windows-*-native-preview.*-win-x64")},
        QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::NoSort);
    QVector<std::pair<PortableVersion, QString>> sources;
    for (const auto& entry : entries) {
        const auto version = portableVersion(entry.fileName());
        if (!version || !(*version < *currentVersion) || entry.isSymLink() || entry.isJunction()) continue;
        const auto sourcePath = entry.absoluteFilePath();
        if (sameDirectory(entry.canonicalFilePath(), sourcePath)) sources.append({*version, sourcePath});
    }
    std::sort(sources.begin(), sources.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    QStringList directories;
    directories.reserve(sources.size());
    for (const auto& source : sources) directories.append(source.second);
    return directories;
}

bool AppPreferences::seedPreferences(AppPreferenceValues& values) const
{
    const AppPreferenceValues defaults;
    const auto defaultGeneral = generalPreferencesJson(defaults);
    const auto defaultTools = favoriteToolsJson(defaults.favorites);
    auto legacyGeneral = defaultGeneral;
    std::optional<AppPreferenceValues> legacyFallback;
    std::optional<AppPreferenceValues> favoriteSeed;
    bool customFavorites = false;
    int checked = 0;
    const auto sources = olderPortableDirectories(m_applicationDirectoryAlias);
    for (const auto& source : sources) {
        const AppPreferences previous(source);
        if (!sameDirectory(previous.m_applicationDirectory, source)) continue;
        const QFileInfo file(previous.filePath());
        if (!file.isFile() || file.isSymLink() || file.isJunction()) continue;
        if (checked++ >= MaximumSeedSources) break;
        bool exists = false;
        QByteArray bytes;
        AppPreferenceValues candidate;
        int schema = 0;
        if (!previous.readCurrent(&exists, &bytes, nullptr) || !exists ||
            !previous.parseValues(bytes, candidate, nullptr, &schema))
            continue;
        // An absolute directory can resolve to the new folder's Backups alias.
        // Keep one registry entry when that happens after moving the profile.
        candidate.backupDirectory = normalizeDirectory(candidate.backupDirectory);
        QStringList roots;
        for (const auto& directory : candidate.backupDirectories) {
            const auto normalized = normalizeDirectory(directory);
            if (!roots.contains(normalized, Qt::CaseInsensitive)) roots.append(normalized);
        }
        candidate.backupDirectories = std::move(roots);
        if (!validate(candidate)) continue;
        // A full-profile version can intentionally restore defaults. Read it as
        // one profile, without filling those settings from unrelated versions.
        if (schema >= FullProfileSchemaVersion) {
            values = std::move(candidate);
            return true;
        }
        // Legacy versions could seed favorites alone, leaving other fields at
        // defaults. Fill each general setting from its first customized source.
        mergeLegacyGeneral(legacyGeneral, candidate, defaultGeneral, schema);
        if (!legacyFallback) legacyFallback = candidate;
        if (!customFavorites && schema >= 3) {
            customFavorites = favoriteToolsJson(candidate.favorites) != defaultTools;
            if (!favoriteSeed || customFavorites) favoriteSeed = std::move(candidate);
        }
    }
    if (!legacyFallback) return false;
    values = std::move(*legacyFallback);
    if (favoriteSeed) {
        values.favorites = std::move(favoriteSeed->favorites);
        values.favoritesBar = std::move(favoriteSeed->favoritesBar);
    }
    legacyGeneral.insert(QStringLiteral("schemaVersion"), SettingsSchemaVersion);
    legacyGeneral.insert(QStringLiteral("favorites"), favoriteToolsJson(values.favorites));
    legacyGeneral.insert(QStringLiteral("favoritesBar"), favoritesBarJson(values.favoritesBar));
    const auto combined = QJsonDocument(legacyGeneral).toJson(QJsonDocument::Compact);
    AppPreferenceValues verified;
    if (combined.size() <= MaximumSettingsBytes && parseValues(combined, verified, nullptr))
        values = std::move(verified);
    return true;
}

bool AppPreferences::baselineUnchanged(QString* error) const
{
    bool exists = false;
    QByteArray bytes;
    if (!readCurrent(&exists, &bytes, error))
        return false;
    if (exists != m_baselineExists || (exists && digest(bytes) != m_baselineHash))
        return fail(error, QStringLiteral("设置文件已被外部修改、创建或删除；未覆盖。请关闭设置并重新读取后再调整。"));
    return true;
}

bool AppPreferences::save(const AppPreferenceValues& requested)
{
    m_error.clear();
    if (!canWrite())
        return fail(&m_error, QStringLiteral("当前设置文件只读或尚未读取，未覆盖它。请保留并检查原设置文件。"));
    AppPreferenceValues candidate = requested;
    candidate.backupDirectory = normalizeDirectory(candidate.backupDirectory);
    candidate.favoritesBar.geometry.setWidth(candidate.favoritesBar.verticalThickness);
    candidate.favoritesBar.horizontalGeometry.setHeight(candidate.favoritesBar.horizontalThickness);
    for (QString& directory : candidate.backupDirectories)
        directory = normalizeDirectory(directory);
    if (!validate(candidate, &m_error))
        return false;
    QLockFile lock(filePath() + QStringLiteral(".lock"));
    lock.setStaleLockTime(30000);
    if (!lock.tryLock(0))
        return fail(&m_error, QStringLiteral("另一个程序正在写设置；本次未保存。"));
    if (!baselineUnchanged(&m_error))
        return false;
    auto root = generalPreferencesJson(candidate);
    root.insert(QStringLiteral("schemaVersion"), SettingsSchemaVersion);
    root.insert(QStringLiteral("favorites"), favoriteToolsJson(candidate.favorites));
    root.insert(QStringLiteral("favoritesBar"), favoritesBarJson(candidate.favoritesBar));
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (bytes.size() > MaximumSettingsBytes)
        return fail(&m_error, QStringLiteral("设置内容超过当前大小上限，未保存。"));
    QSaveFile file(filePath());
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return fail(&m_error, QStringLiteral("设置写入失败，原状态保留：") + file.errorString());
    }
    // Best-effort conflict detection immediately before atomic replacement.
    // Other applications do not participate in this process's lock protocol.
    if (!baselineUnchanged(&m_error)) {
        file.cancelWriting();
        return false;
    }
    if (!file.commit())
        return fail(&m_error, QStringLiteral("设置提交失败，原状态保留：") + file.errorString());
    m_values = candidate;
    m_baselineExists = true;
    m_baselineHash = digest(bytes);
    return true;
}

} // namespace propernotes
