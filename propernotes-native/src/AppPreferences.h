// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>
#include <QStringList>
#include "ToolPreferences.h"
#include "CanvasPreferences.h"
#include "ReaderShortcuts.h"
#include "FavoriteTools.h"
#include "PaperStyles.h"

namespace propernotes {

inline constexpr int MinControlsHideDelayMs = 0;
inline constexpr int DefaultControlsHideDelayMs = 500;
inline constexpr int MaxControlsHideDelayMs = 30'000;
inline constexpr int ControlsHideDelayStepMs = 100;
inline constexpr int MinHistoryLimit = 0;
inline constexpr int MaxHistoryLimit = 1000;
inline constexpr int DefaultEditHistoryLimit = 100;
inline constexpr int DefaultViewHistoryLimit = 50;
inline constexpr int MinBookmarkZoomPercent = 25;
inline constexpr int MaxBookmarkZoomPercent = 400;
inline constexpr int MinSidebarWidth = 80;
inline constexpr int MaxSidebarWidth = 1200;

enum class BookmarkZoomMode { Percentage = 0, FitPage = 1, FitWidth = 2, FitHeight = 3 };

struct BookmarkZoomPreferences {
    bool useDefault = true;
    BookmarkZoomMode mode = BookmarkZoomMode::FitPage;
    int percent = 100;
    bool includeFitPage = false;
};

struct AppPreferenceValues {
    QString theme = QStringLiteral("system");
    bool sidebarVisible = true;
    int sidebarWidth = 160;
    QByteArray navigationLayout;
    bool uniformControlsHideDelay = true;
    int controlsHideDelayMs = DefaultControlsHideDelayMs;
    int viewHistoryHideDelayMs = DefaultControlsHideDelayMs;
    int editHistoryHideDelayMs = DefaultControlsHideDelayMs;
    int zoomControlsHideDelayMs = DefaultControlsHideDelayMs;
    int editHistoryLimit = DefaultEditHistoryLimit;
    int viewHistoryLimit = DefaultViewHistoryLimit;
    BookmarkZoomPreferences bookmarkZoom;
    CanvasPreferences canvas;
    ShortcutOverrides shortcuts;
    QColor penColor = QColor(QStringLiteral("#202833"));
    qreal penWidthPt = 2.5;
    ToolPreferences tools;
    bool editTextMarkups = true;
    bool lassoSelection = false;
    PaperStyle defaultPaperStyle = PaperStyle::Blank;
    QVector<FavoriteTool> favorites = defaultFavoriteTools();
    FavoritesBarPreferences favoritesBar;
    int backupIntervalMinutes = 5;
    int backupRetainCount = 10;
    // The literal Backups entry moves with the portable program directory.
    QString backupDirectory = QStringLiteral("Backups");
    QStringList backupDirectories = {QStringLiteral("Backups")};
};

// Owned by the PDF/file worker. The trusted application root is resolved once;
// settings leaf links remain forbidden.
class AppPreferences final {
public:
    explicit AppPreferences(QString applicationDirectory);
    bool load();
    bool save(const AppPreferenceValues& values);
    const AppPreferenceValues& values() const { return m_values; }
    bool canWrite() const { return m_loaded && m_writable; }
    QString lastError() const { return m_error; }
    QString filePath() const;
    QString resolveDirectory(const QString& stored) const;
    QString normalizeDirectory(const QString& selected) const;
    static bool validate(const AppPreferenceValues& values, QString* error = nullptr);
    static QStringList olderPortableDirectories(const QString& applicationDirectory);

private:
    bool readCurrent(bool* exists, QByteArray* bytes, QString* error) const;
    bool parseValues(const QByteArray& bytes, AppPreferenceValues& values, QString* error,
                     int* schema = nullptr) const;
    bool seedPreferences(AppPreferenceValues& values) const;
    bool baselineUnchanged(QString* error) const;
    QString m_applicationDirectory;
    QString m_applicationDirectoryAlias;
    AppPreferenceValues m_values;
    QByteArray m_baselineHash;
    bool m_baselineExists = false;
    bool m_loaded = false;
    bool m_writable = false;
    QString m_error;
};

} // namespace propernotes
