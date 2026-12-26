// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"
#include "MainWindowState.h"
#include "FavoritesBar.h"
#include "NavigationPanels.h"
#include "ReaderShortcuts.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QToolButton>

namespace propernotes {
namespace {
// QActions still own dispatch and enabled state. Leave keyboard editing to
// the focused control before Qt looks up the window's reader shortcuts.
class ReaderInputGuard final : public QObject {
public:
    ReaderInputGuard(QWidget* window, DocumentView* view) : QObject(view), m_window(window), m_view(view)
    {
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* next) {
            if (m_panning && !onPaper(next)) releasePan();
        });
    }
protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const auto type = event->type();
        if (m_panning && watched == m_window && type == QEvent::WindowDeactivate) releasePan();
        if (type == QEvent::KeyPress || type == QEvent::KeyRelease) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (key->key() != Qt::Key_Space) return false;
            if (type == QEvent::KeyRelease) {
                if (!m_panning) return false;
                if (!key->isAutoRepeat()) releasePan();
            } else if (!m_panning) {
                auto* focus = QApplication::focusWidget();
                if (key->isAutoRepeat() || key->modifiers() != Qt::NoModifier || watched != focus
                    || !onPaper(focus) || !m_view->isEnabled() || m_view->hasActiveGesture()
                    || m_view->isTextEditing() || QApplication::activePopupWidget()
                    || QApplication::activeModalWidget()) return false;
                m_panning = true;
                m_view->setTemporaryPan(true);
            }
            key->accept();
            return true;
        }
        if (type != QEvent::ShortcutOverride) return false;
        auto* focus = QApplication::focusWidget();
        if (!focus || focus != watched || focus->window() != m_window) return false;
        auto* key = static_cast<QKeyEvent*>(event);
        for (auto* widget = focus; widget && widget != m_window; widget = widget->parentWidget()) {
            if (qobject_cast<QLineEdit*>(widget) || qobject_cast<QTextEdit*>(widget)
                || qobject_cast<QPlainTextEdit*>(widget) || qobject_cast<QAbstractSpinBox*>(widget)
                || qobject_cast<QComboBox*>(widget)
                || (qobject_cast<QAbstractItemView*>(widget)
                    && !key->modifiers().testFlag(Qt::AltModifier)
                    && !key->modifiers().testFlag(Qt::ControlModifier))) {
                key->accept();
                return true;
            }
        }
        return false;
    }
private:
    bool onPaper(QWidget* widget) const
    {
        return widget == m_view || widget == m_view->viewport()
            || (qobject_cast<InkCanvas*>(widget) && m_view->isAncestorOf(widget));
    }
    void releasePan()
    {
        m_panning = false;
        m_view->setTemporaryPan(false);
    }
    QWidget* m_window;
    DocumentView* m_view;
    bool m_panning = false;
};
} // namespace

void MainWindow::buildReaderShortcuts()
{
    const auto cycle = [this](int direction) {
        auto* action = new QAction(this);
        connect(action, &QAction::triggered, this, [this, direction] {
            if (!m_tabs.isEmpty() && !m_closingAll && !m_thumbnailBrowser && !m_fileBusy)
                activateTab((m_activeTab + direction + int(m_tabs.size())) % int(m_tabs.size()));
        });
        return action;
    };
    const auto shape = [this](InkCanvas::Tool tool) -> QAction* {
        for (auto* action : m_shapeToolButton->menu()->actions())
            if (action->data().toInt() == int(tool)) return action;
        return nullptr;
    };
    m_shortcutActions = {
        {"newPaper", {m_newPaperAction}},
        {"open", {m_openAction}},
        {"save", {m_saveAction}},
        {"saveAs", {m_saveAsAction}},
        {"search", {m_review->find}},
        {"closeTab", {m_closeTabAction}},
        {"nextTab", {cycle(1)}},
        {"previousTab", {cycle(-1)}},
        {"settings", {m_settingsAction}},
        {"backups", {m_backupsAction}},
        {"undo", {m_undoAction}},
        {"redo", {m_redoAction}},
        {"selectAll", {m_selectAllAction}},
        {"cutAnnotations", {m_cutObjectsAction}},
        {"copyAnnotations", {m_copyObjectsAction, m_review->copy}},
        {"pasteAnnotations", {m_pasteObjectsAction}},
        {"deleteSelection", {m_deleteSelectionAction}},
        {"deselect", {m_deselectAction}},
        {"toolPen", {m_penAction}},
        {"toolHighlighter", {m_highlighterAction}},
        {"toolEraser", {m_eraserAction}},
        {"toolSelect", {m_selectAction}},
        {"toolRectangleSelect", {m_rectangleSelectAction}},
        {"toolLasso", {m_lassoSelectAction}},
        {"toolPan", {m_panAction}},
        {"toolText", {m_review->select}},
        {"toolLine", {shape(InkCanvas::Tool::Line)}},
        {"toolArrow", {shape(InkCanvas::Tool::Arrow)}},
        {"toolRectangle", {shape(InkCanvas::Tool::Rectangle)}},
        {"toolEllipse", {shape(InkCanvas::Tool::Ellipse)}},
        {"toolTextbox", {m_textAction}},
        {"toolNote", {m_noteAction}},
        {"highlight", {m_review->tools[0]}},
        {"underline", {m_review->tools[1]}},
        {"strikeOut", {m_review->tools[2]}},
        {"squiggly", {m_review->tools[3]}},
        {"toolLock", {m_lockAction}},
        {"inputFollowsTool", {m_followAction}},
        {"navBack", {m_backAction}},
        {"navForward", {m_forwardAction}},
        {"previousPage", {m_previousAction}},
        {"nextPage", {m_nextAction}},
        {"pageOverview", {m_overviewAction}},
        {"zoomIn", {m_zoomInAction}},
        {"zoomOut", {m_zoomOutAction}},
        {"fitWidth", {m_fitAction}},
        {"fitPage", {m_fitPageAction}},
        {"fitHeight", {m_fitHeightAction}},
        {"zoomLock", {m_zoomLockAction}},
        {"annotationsVisible", {m_showAnnotationsAction}},
        {"outline", {m_navigationHost->action(NavigationPanels::Outline)}},
        {"pages", {m_navigationHost->action(NavigationPanels::Pages)}},
        {"annotations", {m_navigationHost->action(NavigationPanels::Annotations)}},
        {"favorites", {m_favoritesBar->visibilityAction()}},
        {"collapseFavorites", {m_favoritesBar->collapseAction()}},
        {"fullscreen", {m_fullScreenAction}},
        {"focus", {m_focusReadingAction}},
    };
    Q_ASSERT(m_shortcutActions.size() == readerCommands().size());
    for (const auto& command : readerCommands()) {
        const auto actionsForCommand = m_shortcutActions.value(command.id);
        Q_ASSERT(!actionsForCommand.isEmpty());
        for (auto* action : actionsForCommand) {
            Q_ASSERT(action);
            if (!action) continue;
            if (action->text().isEmpty()) action->setText(command.name);
            if (!actions().contains(action)) addAction(action);
            action->setAutoRepeat(false);
            m_shortcutHints.insert(action, action->toolTip());
        }
    }
    qApp->installEventFilter(new ReaderInputGuard(this, m_view));
}

void MainWindow::applyReaderShortcuts()
{
    if (m_shortcutActions.isEmpty() || (m_appliedShortcuts && *m_appliedShortcuts == m_preferences.shortcuts)) return;
    m_appliedShortcuts = m_preferences.shortcuts;
    for (const auto& command : readerCommands()) {
        const auto keys = commandKeys(command, m_preferences.shortcuts);
        QList<QKeySequence> sequences;
        for (const auto& key : keys) {
            const auto sequence = QKeySequence::fromString(key, QKeySequence::PortableText);
            sequences.append(sequence);
            if (sequence.count() == 1 && sequence[0].key() == Qt::Key_Plus) {
                // Main-keyboard plus is Shift+= on US keyboards. The numeric
                // keypad can produce the same plus without the shift key.
                const auto mods = sequence[0].keyboardModifiers() | Qt::ShiftModifier;
                sequences.append(QKeySequence(QKeyCombination(mods, Qt::Key_Plus)));
            }
        }
        const auto label = shortcutLabel(keys);
        const auto actionsForCommand = m_shortcutActions.value(command.id);
        for (auto* action : actionsForCommand) {
            if (!action) continue;
            action->setShortcuts(sequences);
            const auto hint = m_shortcutHints.value(action);
            action->setToolTip(label.isEmpty() ? hint : QStringLiteral("%1  (%2)").arg(hint, label));
        }
    }
    m_review->reviewFeedback.clear();
}
} // namespace propernotes
