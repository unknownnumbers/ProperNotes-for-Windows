// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "InkData.h"
#include "AppPreferences.h"
#include "BackupStore.h"
#include "DocumentView.h"
#include "SidebarPageList.h"
#include "OutlineData.h"
#include "PdfDocument.h"

#include <QMainWindow>
#include <QIcon>
#include <QMap>
#include <QPair>
#include <QSet>
#include <QByteArray>
#include <QPointer>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>

class QAction;
class QCloseEvent;
class QDoubleSpinBox;
class QComboBox;
class QCheckBox;
class QFontComboBox;
class QLabel;
class QListWidget;
class QObject;
class QScrollArea;
class QSpinBox;
class QLineEdit;
class QIntValidator;
class QThread;
class QTimer;
class QToolButton;
class QTabBar;
class QMenu;
class QToolBar;

namespace propernotes {
class InkCanvas;
class SettingsDialog;
class ThumbnailBrowser;
struct DocumentSession;
class WorkspaceStore;
class FavoritesBar;
class AnnotationListPane;
class NavigationPanels;
class ReadingControls;
class OutlinePane;
struct FavoriteTool;

class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    void openFile(const QString& path);

signals:
    void readerClosed();

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildUi();
    bool pagesPanelVisible() const;
    void captureNavigationPreferences(AppPreferenceValues& values, bool keepVisibility = false) const;
    void buildTextReviewUi(QToolBar* toolbar, QWidget* central);
    void updateTextReviewUi();
    void requestTextPage(int page);
    void requestLinkMenu(int page, const QPointF& pdfPoint, const QPoint& globalPos);
    void showLinkMenu(int page, const PdfLink& link, const QPoint& globalPos);
    void copyLinkText(int page, const PdfLink& link);
    void editLinkTarget(int page, const PdfLink& link);
    void startTextSearch();
    void continueTextSearch(int page);
    void resetTextSearch(bool hidePanel);
    void updateSearchProgress();
    void copyBodySelection();
    const FavoriteTool* activeReviewTool() const;
    void chooseReviewTool(TextMarkupKind kind);
    void setActiveReviewSingleUse(bool singleUse);
    void applyTextReview(TextMarkupKind kind);
    void favoriteTextReview();
    QColor reviewColor(TextMarkupKind kind) const;
    void updateUi();
    void showError(const QString& message);
    void chooseOpenFile();
    struct PaperPageOptions { QSizeF size; int count; PaperStyle style; };
    bool paperActionsReady() const;
    std::optional<PaperPageOptions> choosePaperOptions(bool inserting, bool editingStyle, int referencePage = -1);
    void createPaperPdf();
    void changePaperPages(bool insert, int page);
    void insertPaperPage(int index, int referencePage);
    void showPageActions(const QPoint& position);
    void addOutlineEntry();
    void changeOutlineTarget(const OutlineEntry& entry);
    void editOutline(const OutlineTree& outline, const QString& description);
    bool canEditStructure() const;
    void refreshOutlinePane();
    struct StructureEdit {
        PdfDocument::StructureState before;
        PdfDocument::StructureState after;
        int index = -1;
        int pageDelta = 0;
        QMap<int, PageAnnotations> beforeAnnotations;
        QMap<int, PageAnnotations> afterAnnotations;
    };
    struct HistoryJump {
        bool redo = false;
        int steps = 0;
        int focusPage = -1;
        QMap<int, PageAnnotations> annotations;
        QSet<int> touchedPages;
        QVector<QPair<int, int>> pageChanges; // index and signed page-count change, in replay order
    };
    void performStructureEdit(StructureEdit edit, const QString& reason,
                              std::function<bool(PdfDocument&)> operation, std::optional<HistoryJump> history = {});
    void beginOpen(const QString& path, std::optional<PaperPageOptions> creation = {});
    void resolveUnsaved(const std::function<void()>& continuation);
    void saveFile(bool saveAs, std::function<void()> afterSuccess = {});
    void performSave(const QString& path, const QByteArray& expectedTargetSha256,
                     const QMap<int, PageAnnotations>& snapshot);
    void goToPage(int pageIndex);
    void requestRender();
    void changeZoom(qreal zoom, const QPointF& viewportAnchor);
    void fitWidth();
    void commitAnnotations(int page, const PageAnnotations& before, const PageAnnotations& after, const QString& reason, const QUuid& focus);
    struct EditRecord {
        int page;
        PageAnnotations before, after;
        QString description;
        QUuid focus;
        qsizetype bytes;
        std::optional<StructureEdit> structure;
    };
    void pushEditHistory(EditRecord record);
    void trimEditHistory(QVector<EditRecord>& undo, QVector<EditRecord>& redo, qsizetype& bytes) const;
    void applyEditHistoryLimit();
    QStringList editHistoryEntries(bool redo) const;
    void refreshDirtyState();
    void editHistory(bool redo, int steps = 1);
    void refreshHistoryPages(const QSet<int>& pages);
    void locateHistoryAnnotation(const EditRecord& record, bool redo);
    void copySelectedObjects(bool cut);
    void selectAllPageObjects();
    void pasteObjects();
    void updateObjectClipboardUi();
    bool objectClipboardAvailable() const;
    bool canUseObjectClipboard() const;
    void chooseTool(InkCanvas::Tool tool, bool userChoice = true);
    void toolCompleted(InkCanvas::Tool tool, const QString& reason);
    void updateToolUi();
    bool isSingleUse(InkCanvas::Tool tool) const;
    void viewChanged(const DocumentView::ViewState& state, const QString& reason);
    QStringList viewHistoryLabels(int direction) const;
    void trimViewHistories();
    void remapViewHistoryPages(int first, int delta);
    void navigateHistory(int direction);
    void openPageOverview();
    void requestPageRender(int page, qreal scale, quint64 id, int route);
    void cancelPageRender(quint64 id, int route);
    void populateSidebarPages();
    void cancelSidebarPreviewRequest();
    void refreshSidebarPreview();
    void finishFileOperation();
    void loadPreferences(bool reopenSettings = false);
    void applyPreferences(const AppPreferenceValues& values, bool restoreNavigation = false);
    void syncStrokeStyleControls(const ToolPreferences& tools, qreal penWidth);
    void applyTheme();
    void persistPreferences(AppPreferenceValues values, bool migrate = false, bool fromSettings = false);
    void openSettings(bool backupManager = false);
    void scheduleBackup(int delayMs = -1);
    void createBackup(bool manual);
    void refreshBackupCatalog();
    void cleanupBackups(const QVector<BackupGroupKey>& groups);
    void restoreBackup(const BackupSnapshotKey& snapshot, const QString& suggestedName);
    void finishBackupOperation();
    void buildWorkspaceUi();
    void buildReaderChrome();
    void buildReaderShortcuts();
    void applyReaderShortcuts();
    QMap<QString, QList<QAction*>> m_shortcutActions;
    QMap<QAction*, QString> m_shortcutHints;
    std::optional<ShortcutOverrides> m_appliedShortcuts;
    void refreshReaderChrome();
    void commitChromePageNumber();
    void stashActiveTab();
    void activateTab(int index, bool load = true);
    void closeTab(int index);
    void closeAllTabs();
    void finishWindowClose();
    void refreshTabs();
    void clearActiveDocument();
    void cancelActiveRenders();
    void loadWorkspace();
    void scheduleWorkspaceSave();
    void saveWorkspace(bool exiting = false);
    void refreshRecentMenu();
    void rememberOpenedFile(bool savedAs = false, const QString& oldPath = {});
    bool targetUsedByOtherTab(const QString& path) const;
    void applyFavorite(const FavoriteTool& favorite);
    void addCurrentFavorite();
    void clearFavoriteSelection();
    ToolPreferences effectiveToolPreferences() const;
    bool effectiveLassoSelection() const;
    qreal effectivePenWidth() const;
    void rememberPersistentTool();
    void beginPendingDefaultChange();
    bool finishPendingDefaultChange(bool success);

    DocumentView* m_view = nullptr;
    SidebarPageList* m_pages = nullptr;
    NavigationPanels* m_navigationHost = nullptr;
    OutlinePane* m_outlinePane = nullptr;
    QPointer<QToolButton> m_appendPage;
    AnnotationListPane* m_annotationList = nullptr;
    QSpinBox* m_pageNumber = nullptr;
    QDoubleSpinBox* m_width = nullptr;
    QDoubleSpinBox* m_opacity = nullptr;
    QDoubleSpinBox* m_eraserSize = nullptr;
    QDoubleSpinBox* m_textSize = nullptr;
    QSpinBox* m_sensitivity = nullptr;
    QCheckBox* m_pressure = nullptr;
    QComboBox* m_layout = nullptr;
    QComboBox* m_eraseMode = nullptr;
    QFontComboBox* m_textFamily = nullptr;
    QLabel* m_fileLabel = nullptr;
    QLabel* m_zoomLabel = nullptr;
    QLabel* m_pageLabel = nullptr;
    QLabel* m_documentBanner = nullptr;
    QLabel* m_preferencesBanner = nullptr;
    QAction* m_openAction = nullptr;
    QAction* m_newPaperAction = nullptr;
    QAction* m_insertPaperAction = nullptr;
    QAction* m_paperStyleAction = nullptr;
    QAction* m_saveAction = nullptr;
    QAction* m_saveAsAction = nullptr;
    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QAction* m_backAction = nullptr;
    QAction* m_forwardAction = nullptr;
    QAction* m_overviewAction = nullptr;
    QAction* m_selectAction = nullptr;
    QAction* m_selectAllAction = nullptr;
    QAction* m_zoomLockAction = nullptr;
    QAction* m_showAnnotationsAction = nullptr;
    QAction* m_rectangleSelectAction = nullptr;
    QAction* m_lassoSelectAction = nullptr;
    QAction* m_cutObjectsAction = nullptr;
    QAction* m_copyObjectsAction = nullptr;
    QAction* m_deleteSelectionAction = nullptr;
    QAction* m_deselectAction = nullptr;
    QAction* m_pasteObjectsAction = nullptr;
    QAction* m_textAction = nullptr;
    QAction* m_noteAction = nullptr;
    QAction* m_followAction = nullptr;
    QAction* m_editTextMarkupsAction = nullptr;
    QAction* m_lockAction = nullptr;
    QAction* m_fitPageAction = nullptr;
    QAction* m_fitHeightAction = nullptr;
    QAction* m_penAction = nullptr;
    QAction* m_highlighterAction = nullptr;
    QAction* m_eraserAction = nullptr;
    QAction* m_panAction = nullptr;
    QAction* m_previousAction = nullptr;
    QAction* m_nextAction = nullptr;
    QAction* m_zoomInAction = nullptr;
    QAction* m_zoomOutAction = nullptr;
    QAction* m_fitAction = nullptr;
    QAction* m_colorAction = nullptr;
    QAction* m_shapeFillColorAction = nullptr;
    QAction* m_shapeFillOpacityField = nullptr;
    QDoubleSpinBox* m_shapeFillOpacity = nullptr;
    QToolButton* m_shapeToolButton = nullptr;
    QVector<QAction*> m_nonShapeStyleFields;
    QAction* m_pressureField = nullptr;
    QAction* m_sensitivityField = nullptr;
    QAction* m_settingsAction = nullptr;
    QAction* m_backupsAction = nullptr;
    QTimer* m_renderTimer = nullptr;
    QTimer* m_sidebarTimer = nullptr;
    QTimer* m_backupTimer = nullptr;
    QTimer* m_sidebarPreviewTimer = nullptr;
    QTabBar* m_tabsBar = nullptr;
    QMenu* m_recentMenu = nullptr;
    QAction* m_recentAction = nullptr;
    QAction* m_closeTabAction = nullptr;
    QAction* m_restoreSessionAction = nullptr;
    FavoritesBar* m_favoritesBar = nullptr;
    ReadingControls* m_readingControls = nullptr;
    QAction* m_palettePinAction = nullptr;
    QAction* m_fullScreenAction = nullptr;
    QAction* m_focusReadingAction = nullptr;
    QLineEdit* m_chromePageNumber = nullptr;
    QIntValidator* m_chromePageValidator = nullptr;
    bool m_chromePageDraft = false;
    quint64 m_chromePageDraftGeneration = 0;
    QLabel* m_chromePageTotal = nullptr;
    QTimer* m_workspaceTimer = nullptr;
    QThread* m_workerThread = nullptr;
    QObject* m_workerContext = nullptr;
    std::shared_ptr<DocumentSession> m_session;
    std::shared_ptr<DocumentSession> m_services;
    std::shared_ptr<QVector<std::shared_ptr<DocumentSession>>> m_allSessions;
    std::shared_ptr<WorkspaceStore> m_workspaceStore;
    std::shared_ptr<std::atomic<quint64>> m_renderEpoch;
    QMap<int, PageAnnotations> m_pageAnnotations;
    QMap<int, PageAnnotations> m_savedAnnotations;
    QVector<PageGeometry> m_geometry;
    QVector<PaperStyle> m_paperStyles;
    OutlineTree m_outline;
    QUuid m_structureRevision, m_savedStructureRevision;
    bool m_outlineEditable = false;
    QVector<EditRecord> m_editUndo;
    QVector<EditRecord> m_editRedo;
    struct ObjectClipboard {
        quint64 tabId = 0;
        int sourcePage = -1;
        QVector<InkStroke> strokes;
        QVector<TextBox> textBoxes;
        QVector<ShapeAnnotation> shapes;
    };
    ObjectClipboard m_objectClipboard;
    struct TabState {
        quint64 id = 0;
        std::shared_ptr<DocumentSession> session;
        QString path;
        QString readOnlyReason;
        QString backupWarning;
        QString loadError;
        QMap<int, PageAnnotations> annotations;
        QMap<int, PageAnnotations> savedAnnotations;
        QVector<PageGeometry> geometry;
        QVector<PaperStyle> paperStyles;
        OutlineTree outline;
        QUuid structureRevision, savedStructureRevision;
        bool outlineEditable = false;
        QVector<EditRecord> undo, redo;
        qsizetype historyBytes = 0;
        QVector<DocumentView::ViewState> viewHistory;
        int viewHistoryIndex = -1;
        DocumentView::ViewState viewState;
        quint64 contentRevision = 0, backedUpRevision = 0;
        qint64 nextBackupMs = 0;
        bool dirty = false, readOnly = false, loaded = false;
        bool hadUnsavedChanges = false;
    };
    QVector<std::shared_ptr<TabState>> m_tabs;
    int m_activeTab = -1;
    int m_openingTab = -1;
    quint64 m_nextTabId = 0;
    bool m_switchingTab = false;
    bool m_closingAll = false;
    quint64 m_closeOriginalTabId = 0;
    int m_closeCursor = 0;
    bool m_workspaceLoaded = false;
    bool m_workspaceWritable = false;
    bool m_workspaceBusy = false;
    bool m_workspaceLoading = false;
    bool m_workspacePending = false;
    bool m_workspaceExitPending = false;
    QString m_workspaceWarning;
    struct WorkspaceState;
    std::unique_ptr<WorkspaceState> m_workspace;
    struct FavoriteState;
    std::unique_ptr<FavoriteState> m_liveFavorite;
    struct ReviewState;
    std::unique_ptr<ReviewState> m_review;
    qsizetype m_historyBytes = 0;
    QVector<DocumentView::ViewState> m_viewHistory;
    int m_viewHistoryIndex = -1;
    quint64 m_viewHistoryRevision = 0;
    bool m_restoringView = false;
    QString m_lastViewReason;
    qint64 m_lastViewChangeMs = 0;
    QHash<QString, std::shared_ptr<std::atomic_bool>> m_renderTickets;
    QPointer<ThumbnailBrowser> m_thumbnailBrowser;
    quint64 m_sidebarRequest = 0;
    bool m_sidebarRequestBusy = false;
    QSet<int> m_sidebarReady;
    QVector<int> m_sidebarIcons;
    int m_sidebarPendingPage = -1;
    InkCanvas::Tool m_tool = InkCanvas::Tool::Pen;
    quint64 m_toolSerial = 0;
    bool m_lastCommitAccepted = false;
    QString m_path;
    QString m_readOnlyReason;
    QString m_preferencesWarning;
    QString m_backupWarning;
    QString m_pendingOpen;
    AppPreferenceValues m_preferences;
    QPointer<SettingsDialog> m_settingsDialog;
    quint64 m_documentGeneration = 0;
    quint64 m_linkRequest = 0;
    quint64 m_linkCopyRequest = 0;
    quint64 m_contentRevision = 0;
    quint64 m_backedUpRevision = 0;
    QColor m_color = QColor("#202833");
    int m_pageCount = 0;
    int m_currentPage = -1;
    int m_targetPage = -1;
    bool m_dirty = false;
    bool m_readOnly = false;
    bool m_fileBusy = false;
    bool m_rendering = false;
    bool m_updatingUi = false;
    bool m_allowClose = false;
    bool m_resumeRenderAfterSaveFailure = false;
    bool m_preferencesLoaded = false;
    bool m_preferencesValid = false;
    bool m_preferencesWritable = false;
    bool m_preferencesBusy = false;
    bool m_backupBusy = false;
    bool m_resumeRenderAfterPreferences = false;
    bool m_closeAfterPreferences = false;
    std::function<void()> m_afterSave;
};

} // namespace propernotes
