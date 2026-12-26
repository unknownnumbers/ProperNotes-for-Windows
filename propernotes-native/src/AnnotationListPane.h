// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "InkData.h"
#include <QMap>
#include <QTimer>
#include <QWidget>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QResizeEvent;
class QShowEvent;
class QToolButton;

namespace propernotes {

class AnnotationListPane final : public QWidget {
    Q_OBJECT
public:
    explicit AnnotationListPane(QWidget* parent = nullptr);
    void setDocument(const QMap<int, PageAnnotations>& annotations, int currentPage);
    void updatePageAnnotations(int page, const PageAnnotations& annotations);
    void setCurrentPage(int page);
    void setPanelPresented(bool presented);
    void setAnnotationsVisible(bool visible);
    void clearDocument();
    QSize minimumSizeHint() const override;

signals:
    void annotationActivated(int page, const QUuid& id);

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    enum class Kind { Pen, Highlighter, TextBox, Note, Highlight, Underline, Squiggly, StrikeOut,
                      Line, Arrow, Rectangle, Ellipse };
    struct Entry {
        int page = -1;
        QUuid id;
        Kind kind = Kind::Pen;
        QString snippet;
        bool locked = false;
    };
    static QString kindName(Kind kind);
    static QVector<Entry> pageEntries(int page, const PageAnnotations& annotations);
    void scheduleRefresh();
    void rebuildRows(bool locateSelection);
    void activateRow(int row);
    void setupCompactMenu();
    void updateRowLabels();
    void updateMessages();

    static constexpr qsizetype EntriesPerGroup = 100;
    QMap<int, QVector<Entry>> m_entriesByPage;
    QVector<Entry> m_filtered;
    QTimer m_refreshTimer;
    QComboBox* m_scope = nullptr;
    QWidget* m_filters = nullptr;
    QWidget* m_paging = nullptr;
    QToolButton* m_compactMenu = nullptr;
    QComboBox* m_kind = nullptr;
    QComboBox* m_lockFilter = nullptr;
    bool m_annotationsVisible = true;
    QListWidget* m_list = nullptr;
    QLabel* m_count = nullptr;
    QLabel* m_empty = nullptr;
    QPushButton* m_previous = nullptr;
    QPushButton* m_next = nullptr;
    qsizetype m_offset = 0;
    int m_currentPage = -1;
    int m_selectedPage = -1;
    QUuid m_selectedId;
    bool m_hasDocument = false;
    bool m_dirty = false;
    bool m_presented = false;
    bool m_compact = false;
};

} // namespace propernotes
