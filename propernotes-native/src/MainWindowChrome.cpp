// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindowState.h"
#include "NavigationPanels.h"
#include "NavigationPanelMenu.h"
#include "FavoritesBar.h"
#include "ReadingControls.h"
#include "ToolIcon.h"
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <algorithm>

namespace propernotes {
void MainWindow::buildReaderChrome()
{
    // Keep the existing actions and transaction paths. Tool style editing now
    // lives in the unified palette instead of four permanent toolbar rows.
    const auto legacyBars = findChildren<QToolBar*>(QString(), Qt::FindDirectChildrenOnly);
    for (auto* toolbar : legacyBars) {
        for (auto* action : toolbar->actions()) if (!qobject_cast<QWidgetAction*>(action)) addAction(action);
        toolbar->hide(); removeToolBar(toolbar);
    }
    auto* readingHost=new QWidget;
    auto* readingColumn=new QVBoxLayout(readingHost);readingColumn->setContentsMargins(0,0,0,0);readingColumn->setSpacing(0);
    auto* readingMiddle=new QWidget(readingHost);
    auto* readingRow=new QHBoxLayout(readingMiddle);readingRow->setContentsMargins(0,0,0,0);readingRow->setSpacing(0);
    const auto dockHost=[](QWidget* parent,const QString& name,bool horizontal){
        auto* host=new QFrame(parent);host->setObjectName(name);host->setAutoFillBackground(true);
        QBoxLayout* strip=nullptr;
        if(horizontal){host->setFixedHeight(80);host->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);strip=new QHBoxLayout(host);}
        else{host->setFixedWidth(80);host->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Expanding);strip=new QVBoxLayout(host);}
        strip->setContentsMargins(0,0,0,0);strip->setSpacing(0);host->hide();return host;
    };
    auto* leftDock=dockHost(readingMiddle,QStringLiteral("readerDockLeft"),false);
    auto* rightDock=dockHost(readingMiddle,QStringLiteral("readerDockRight"),false);
    auto* topDock=dockHost(readingHost,QStringLiteral("readerDockTop"),true);
    auto* bottomDock=dockHost(readingHost,QStringLiteral("readerDockBottom"),true);
    m_navigationHost->takeCentralWidget();
    readingRow->addWidget(leftDock);readingRow->addWidget(m_view,1);readingRow->addWidget(rightDock);
    readingColumn->addWidget(topDock);readingColumn->addWidget(readingMiddle,1);readingColumn->addWidget(bottomDock);
    m_navigationHost->setCentralWidget(readingHost);
    m_favoritesBar->setDockHosts(m_view->viewport(),leftDock,rightDock,topDock,bottomDock);
    auto* edit = menuBar()->addMenu(QStringLiteral("编辑"));
    edit->addActions({m_textAction, m_noteAction});
    edit->addSeparator();
    edit->addAction(m_undoAction); edit->addAction(m_redoAction); edit->addSeparator();
    auto* selectionMode = edit->addMenu(QStringLiteral("批注选择方式"));
    selectionMode->addAction(m_rectangleSelectAction);
    selectionMode->addAction(m_lassoSelectAction);
    m_selectAllAction = edit->addAction(QStringLiteral("全选当前页批注"));
    addAction(m_selectAllAction);
    connect(m_selectAllAction, &QAction::triggered, this, &MainWindow::selectAllPageObjects);
    edit->addAction(m_cutObjectsAction); edit->addAction(m_copyObjectsAction); edit->addAction(m_pasteObjectsAction);
    edit->addActions({m_deleteSelectionAction, m_deselectAction});
    edit->addSeparator(); edit->addAction(m_review->select); edit->addAction(m_review->copy); edit->addAction(m_review->find);
    addAction(m_review->find);
    auto* view = menuBar()->addMenu(QStringLiteral("阅读"));
    view->addAction(m_backAction); view->addAction(m_forwardAction); view->addSeparator();
    view->addAction(m_previousAction); view->addAction(m_nextAction); view->addAction(m_overviewAction);
    auto* viewMenu = new QMenu(this);
    const auto toggle = [this](const QString& label, bool CanvasPreferences::* option) {
        auto* action = new QAction(label, this);
        action->setCheckable(true);
        connect(action, &QAction::triggered, this, [this, option](bool checked) {
            auto values = m_preferences;
            values.canvas.*option = checked;
            persistPreferences(values);
        });
        return action;
    };
    m_zoomLockAction = toggle(QStringLiteral("锁定缩放"), &CanvasPreferences::zoomLocked);
    m_showAnnotationsAction = toggle(QStringLiteral("显示批注"), &CanvasPreferences::showAnnotations);
    for (auto* menu : {view, viewMenu}) {
        menu->addSeparator(); menu->addAction(m_fitAction); menu->addAction(m_fitPageAction); menu->addAction(m_fitHeightAction);
        menu->addAction(m_zoomLockAction);
        menu->addAction(m_showAnnotationsAction);
    }
    auto* layouts = new QActionGroup(this);
    for (int i = 0; i < m_layout->count(); ++i) {
        auto* action = new QAction(m_layout->itemText(i), layouts);
        action->setCheckable(true); action->setData(m_layout->itemData(i));
        viewMenu->addAction(action); view->addAction(action);
        connect(action, &QAction::triggered, this, [this, action] {
            const QString layout = action->data().toString();
            m_view->finishGesture();
            m_view->setLayoutMode(layout == QStringLiteral("single") ? DocumentView::LayoutMode::SinglePage
                : layout == QStringLiteral("facing") ? DocumentView::LayoutMode::FacingPages
                : layout == QStringLiteral("facing-continuous") ? DocumentView::LayoutMode::FacingContinuous
                : DocumentView::LayoutMode::SingleContinuous);
            auto values = m_preferences; values.tools.layout = layout; persistPreferences(values);
        });
    }
    connect(viewMenu, &QMenu::aboutToShow, this, [this, layouts] {
        for (auto* action : layouts->actions()) {
            action->setChecked(action->data() == m_layout->currentData()); action->setEnabled(m_layout->isEnabled());
        }
    });
    connect(view, &QMenu::aboutToShow, this, [this, layouts] {
        for (auto* action : layouts->actions()) {
            action->setChecked(action->data() == m_layout->currentData()); action->setEnabled(m_layout->isEnabled());
        }
    });
    m_readingControls = new ReadingControls(m_view->viewport(), {m_backAction,m_forwardAction},
        {m_undoAction,m_redoAction}, [this](QAction* action) {
            const bool edit = action == m_undoAction || action == m_redoAction;
            const bool forward = action == m_redoAction || action == m_forwardAction;
            const int direction = forward ? 1 : -1;
            ReadingControls::HistoryMenu menu;
            menu.entries = edit ? editHistoryEntries(forward) : viewHistoryLabels(direction);
            const quint64 generation = m_documentGeneration;
            const quint64 revision = edit ? m_contentRevision : m_viewHistoryRevision;
            menu.activate = [this, action, edit, forward, direction, generation, revision,
                             count = menu.entries.size()](int steps) {
                if (steps < 1 || steps > count || m_fileBusy || m_closingAll) return;
                const auto available = forward ? m_editRedo.size() : m_editUndo.size();
                if (generation != m_documentGeneration || m_view->hasActiveGesture() ||
                    (edit ? revision != m_contentRevision || available != count : revision != m_viewHistoryRevision)) {
                    statusBar()->showMessage(QStringLiteral("历史记录已变化，请重新打开列表。"), 4000);
                    return;
                }
                if (!action->isEnabled()) return;
                if (edit) editHistory(forward, steps);
                else navigateHistory(direction * steps);
            };
            return menu;
        }, m_zoomOutAction, m_zoomInAction, viewMenu, this);
    for (auto* action : {m_backAction,m_forwardAction})
        connect(action, &QAction::triggered, m_readingControls, &ReadingControls::revealHistory);
    for (auto* action : {m_undoAction,m_redoAction})
        connect(action, &QAction::triggered, m_readingControls, &ReadingControls::revealEdits);
    for (auto* action : {m_zoomInAction,m_zoomOutAction,m_fitAction,m_fitPageAction,m_fitHeightAction})
        connect(action, &QAction::triggered, m_readingControls, &ReadingControls::revealZoom);
    connect(m_view, &DocumentView::viewStateChanged, this, [this](const DocumentView::ViewState&, const QString& reason) {
        if (m_restoringView) return;
        if (reason == QStringLiteral("zoom") || reason.startsWith(QStringLiteral("fit"))) m_readingControls->revealZoom();
        else if (reason != QStringLiteral("resize")) m_readingControls->revealHistory();
    });

    auto* rail = new QFrame;
    rail->setObjectName(QStringLiteral("readerRail")); rail->setFixedWidth(56);
    auto* railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(6,8,6,8); railLayout->setSpacing(6);
    const auto railButton = [rail, railLayout](QAction* action) {
        auto* button = new QToolButton(rail); button->setDefaultAction(action);
        configureReaderIconButton(button);
        button->setAutoRaise(true);
        button->setAccessibleName(action->text()); railLayout->addWidget(button); return button;
    };
    railButton(m_openAction); railButton(m_saveAction);
    for (auto panel : {NavigationPanels::Outline, NavigationPanels::Pages, NavigationPanels::Annotations}) {
        auto* button = railButton(m_navigationHost->action(panel));
        addPanelContextMenu(button, m_navigationHost, panel);
    }
    railButton(m_review->find);
    railLayout->addStretch(1);
    railButton(m_followAction);
    m_palettePinAction = new QAction(QStringLiteral("固定收藏工具栏位置与长度"),this);
    m_palettePinAction->setCheckable(true); railButton(m_palettePinAction);
    connect(m_palettePinAction,&QAction::triggered,this,[this](bool on){m_favoritesBar->setPinned(on);});
    m_fullScreenAction = new QAction(QStringLiteral("全屏／恢复"),this); m_fullScreenAction->setCheckable(true);
    addAction(m_fullScreenAction); railButton(m_fullScreenAction);
    connect(m_fullScreenAction,&QAction::triggered,this,[this](bool on){
        if(on){setProperty("readerWasMaximized",isMaximized());showFullScreen();}
        else if(property("readerWasMaximized").toBool())showMaximized();
        else showNormal();
        refreshReaderChrome();
    });
    railButton(m_settingsAction);
    auto* settings = menuBar()->addMenu(QStringLiteral("设置")); settings->addAction(m_settingsAction); settings->addAction(m_backupsAction);
    view->addSeparator();view->addAction(m_fullScreenAction);view->addAction(m_followAction);
    m_focusReadingAction = new QAction(QStringLiteral("专注阅读"), this);
    m_focusReadingAction->setCheckable(true);
    view->addAction(m_focusReadingAction);
    viewMenu->addAction(m_focusReadingAction);
    addAction(m_focusReadingAction);
    connect(m_focusReadingAction, &QAction::toggled, this, [this, rail](bool focused) {
        m_view->finishGesture();
        m_navigationHost->setReadingFocus(focused);
        m_favoritesBar->setReadingFocus(focused);
        rail->setVisible(!focused);
        m_tabsBar->setVisible(!focused);
        m_view->setFocus(Qt::OtherFocusReason);
        updateUi();
        if (focused) statusBar()->showMessage(QStringLiteral("专注阅读中. 在阅读菜单取消专注阅读可恢复原布局."), 4500);
    });
    auto* layout = static_cast<QVBoxLayout*>(centralWidget()->layout());
    const int index = layout->indexOf(m_navigationHost); layout->removeWidget(m_navigationHost);
    auto* reader = new QWidget;
    auto* row = new QHBoxLayout(reader); row->setContentsMargins(0,0,0,0); row->setSpacing(0);
    row->addWidget(rail); row->addWidget(m_navigationHost,1); layout->insertWidget(index,reader,1);
    // Page selection stays available above the canvas, independent of the
    // transient zoom/history groups. It uses the same navigation command.
    auto* pages = new QFrame(m_view->viewport()); pages->setObjectName(QStringLiteral("readerPagePicker"));
    pages->setAutoFillBackground(true);pages->setAttribute(Qt::WA_StyledBackground);
    pages->setStyleSheet(QStringLiteral(
        "QFrame#readerPagePicker{background:palette(window);border:1px solid palette(mid);border-radius:12px;}"
        "QLineEdit#readerPageNumber{color:palette(text);background:transparent;border:0;padding:0 6px;margin:0;}"
        "QLineEdit#readerPageNumber:focus{background:palette(base);border:1px solid palette(highlight);border-radius:5px;}"
        "QLabel#readerPageTotal{color:palette(window-text);background:transparent;border:0;padding:0;}"));
    auto* pageRow = new QHBoxLayout(pages); pageRow->setContentsMargins(5,4,5,4); pageRow->setSpacing(4);
    // Styled QSpinBox::NoButtons can give its internal editor a near-zero
    // width in Qt 6.11. Use one explicit editor with a numeric validator.
    m_chromePageNumber = new QLineEdit;m_chromePageNumber->setObjectName(QStringLiteral("readerPageNumber"));
    m_chromePageNumber->setMinimumHeight(44);m_chromePageNumber->setAlignment(Qt::AlignCenter);
    m_chromePageNumber->setAccessibleName(QStringLiteral("跳转页码"));m_chromePageNumber->setInputMethodHints(Qt::ImhDigitsOnly);
    m_chromePageNumber->setMaxLength(10);
    m_chromePageValidator = new QIntValidator(1,1,m_chromePageNumber);m_chromePageNumber->setValidator(m_chromePageValidator);
    m_chromePageNumber->installEventFilter(this);
    m_chromePageTotal = new QLabel;m_chromePageTotal->setObjectName(QStringLiteral("readerPageTotal"));
    auto* overview = new QToolButton; overview->setDefaultAction(m_overviewAction);configureReaderIconButton(overview);
    pageRow->addWidget(m_chromePageNumber);pageRow->addWidget(m_chromePageTotal);pageRow->addWidget(overview);
    connect(m_chromePageNumber,&QLineEdit::textEdited,this,[this]{
        m_chromePageDraft=true;m_chromePageDraftGeneration=m_documentGeneration;
    });
    connect(m_chromePageNumber,&QLineEdit::editingFinished,this,&MainWindow::commitChromePageNumber);
    // A lightweight filter on the page picker tracks viewport resizing.
    pages->setProperty("readerPagePicker",true); m_view->viewport()->installEventFilter(this);
    connect(m_readingControls,&ReadingControls::reservedGeometryChanged,this,[this,pages]{
        auto overlays=m_readingControls->reservedOverlays();overlays.append(pages);
        m_favoritesBar->setReservedOverlays(overlays);
    });
    refreshReaderChrome();
}
void MainWindow::commitChromePageNumber()
{
    if(!m_chromePageNumber||!m_chromePageDraft)return;
    const auto generation=m_chromePageDraftGeneration;
    const bool acceptable=m_chromePageNumber->hasAcceptableInput();
    bool converted=false;const int requested=m_chromePageValidator->locale().toInt(m_chromePageNumber->text(),&converted);
    m_chromePageDraft=false;
    if(generation==m_documentGeneration&&m_chromePageNumber->isEnabled()&&acceptable&&converted
        &&requested>=1&&requested<=m_pageCount&&requested!=m_currentPage+1)
        goToPage(requested-1);
    refreshReaderChrome();
}
void MainWindow::refreshReaderChrome()
{
    if (!m_palettePinAction) return;
    for (const auto& item : QList<QPair<QAction*,QString>>{{m_openAction,"open"},{m_saveAction,"save"},{m_settingsAction,"settings"},
            {m_navigationHost->action(NavigationPanels::Outline),"list"}, {m_navigationHost->action(NavigationPanels::Pages),"pages"},
            {m_navigationHost->action(NavigationPanels::Annotations),"annotation-note"},
            {m_followAction,"mouse"},{m_backAction,"back"},{m_forwardAction,"forward"},{m_undoAction,"undo"},{m_redoAction,"redo"},
            {m_zoomOutAction,"minus"},{m_zoomInAction,"zoom-in"},{m_overviewAction,"overview"},{m_review->find,"search"}})
        item.first->setIcon(uiIcon(item.second,palette()));
    m_palettePinAction->setChecked(m_preferences.favoritesBar.pinned);
    m_palettePinAction->setEnabled(m_preferencesWritable && !m_preferencesBusy && !m_backupBusy && !m_fileBusy && !m_settingsDialog && !m_closingAll);
    m_palettePinAction->setIcon(uiIcon(m_preferences.favoritesBar.pinned?QStringLiteral("pin-toolbar"):QStringLiteral("unpin-toolbar"),palette()));
    m_palettePinAction->setToolTip(m_preferences.favoritesBar.pinned?QStringLiteral("解除工具栏位置与长度固定"):QStringLiteral("固定工具栏位置与长度"));
    m_fullScreenAction->setChecked(isFullScreen());
    m_fullScreenAction->setIcon(uiIcon(isFullScreen()?QStringLiteral("restore"):QStringLiteral("fullscreen"),palette()));
    if (m_appendPage) m_appendPage->setIcon(uiIcon(QStringLiteral("plus"), palette()));
    if (m_preferences.uniformControlsHideDelay) {
        const int delay = m_preferences.controlsHideDelayMs;
        m_readingControls->setHideDelaysMs(delay, delay, delay);
    } else {
        m_readingControls->setHideDelaysMs(m_preferences.viewHistoryHideDelayMs,
            m_preferences.editHistoryHideDelayMs, m_preferences.zoomControlsHideDelayMs);
    }
    m_readingControls->setZoom(m_view->zoom()); m_readingControls->refreshAppearance();
    if (m_chromePageNumber) {
        const bool enabled=m_pageCount>0&&m_pageNumber->isEnabled();
        const bool preserveDraft=m_chromePageDraft&&m_chromePageNumber->hasFocus()&&enabled
            &&m_chromePageDraftGeneration==m_documentGeneration;
        if(!preserveDraft)m_chromePageDraft=false;
        const QSignalBlocker block(m_chromePageNumber);
        m_chromePageValidator->setRange(1,std::max(1,m_pageCount));
        if(!preserveDraft)m_chromePageNumber->setText(m_pageCount>0?QString::number(std::max(1,m_currentPage+1)):QStringLiteral("--"));
        const int digits=int(QString::number(std::max(1,m_pageCount)).size());
        m_chromePageNumber->setFixedWidth(std::max(44,m_chromePageNumber->fontMetrics().horizontalAdvance(QString(digits,QLatin1Char('8')))+24));
        m_chromePageNumber->setEnabled(enabled);
        m_chromePageNumber->setToolTip(m_pageCount>0?QStringLiteral("输入 1–%1，回车跳页，Esc 取消").arg(m_pageCount):QStringLiteral("未打开 PDF"));
        m_chromePageTotal->setText(m_pageCount>0?QStringLiteral("/ %1").arg(m_pageCount):QStringLiteral("/ --"));
        auto* pages = m_chromePageNumber->parentWidget(); pages->adjustSize();
        pages->move(std::max(4,m_view->viewport()->width()-pages->width()-12),12);pages->raise();
        m_readingControls->setPagePicker(pages);
        // Reserve the page capsule and all HUDs, including the full bounds of hidden groups.
        auto overlays=m_readingControls->reservedOverlays();overlays.append(pages);
        m_favoritesBar->setReservedOverlays(overlays);
    }
}
bool MainWindow::eventFilter(QObject* watched,QEvent* event)
{
    if(m_chromePageNumber&&watched==m_chromePageNumber){
        if(event->type()==QEvent::FontChange)
            QTimer::singleShot(0,this,&MainWindow::refreshReaderChrome);
        if((event->type()==QEvent::ShortcutOverride||event->type()==QEvent::KeyPress)
            &&static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape){
            event->accept();
            if(event->type()==QEvent::KeyPress){m_chromePageDraft=false;refreshReaderChrome();m_view->setFocus();}
            return true;
        }
        if(event->type()==QEvent::FocusOut)commitChromePageNumber();
    }
    if (m_view && watched==m_view->viewport() && event->type()==QEvent::Resize) refreshReaderChrome();
    return QMainWindow::eventFilter(watched,event);
}
}
