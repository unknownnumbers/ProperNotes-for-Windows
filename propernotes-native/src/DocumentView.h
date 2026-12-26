// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "InkCanvas.h"
#include "OutlineData.h"
#include <QAbstractScrollArea>
#include <QHash>
#include <QMap>
#include <QSet>
#include <QTimer>

namespace propernotes {

struct BookmarkZoomPreferences;

// Geometry is metadata supplied by the worker. No PdfDocument crosses into this widget.
struct PageGeometry {
    QRectF pdfRect;
    QSizeF displaySize;
    QTransform pdfToDisplay;
};

class DocumentView final : public QAbstractScrollArea {
    Q_OBJECT
public:
    // These values are part of the ProperNotesView v1 PDF bookmark format.
    enum class LayoutMode { SinglePage = 0, FacingPages = 1, SingleContinuous = 2, FacingContinuous = 3 };
    enum class ZoomMode { Free = 0, FitWidth = 1, FitPage = 2, FitHeight = 3 };
    Q_ENUM(LayoutMode)
    Q_ENUM(ZoomMode)
    struct ViewState {
        int page = -1;
        QPointF pdfAnchor;
        QPointF viewportAnchor = QPointF(0.5, 0.5);
        qreal zoom = 1.0;
        LayoutMode layout = LayoutMode::SingleContinuous;
        ZoomMode zoomMode = ZoomMode::FitWidth;
        bool valid = false;
    };
    struct ObjectSelection {
        int page = -1;
        QVector<InkStroke> strokes;
        QVector<TextBox> textBoxes;
        QVector<ShapeAnnotation> shapes;
    };

    explicit DocumentView(QWidget* parent = nullptr);
    void setDocument(const QVector<PageGeometry>& pages, const QMap<int, PageAnnotations>& annotations);
    void clearDocument();
    void updatePageAnnotations(int page, const PageAnnotations& annotations);
    void setLayoutMode(LayoutMode mode);
    LayoutMode layoutMode() const { return m_layout; }
    void setZoomMode(ZoomMode mode);
    ZoomMode zoomMode() const { return m_zoomMode; }
    void setZoom(qreal zoom, const QPointF& viewportAnchor = QPointF(-1, -1));
    qreal zoom() const { return m_zoom; }
    int currentPage() const { return m_currentPage; }
    int pageCount() const { return int(m_pages.size()); }
    void goToPage(int page);
    std::optional<OutlineDestination> captureOutlineDestination(int page) const;
    void followOutline(const OutlineEntry& entry, const BookmarkZoomPreferences& preferences);
    ViewState captureViewState() const;
    void restoreViewState(const ViewState& state);
    void setRenderingSuspended(bool suspended);
    RenderedPage cachedPageRaster(int page) const;
    void deliverRenderedPage(int page, qreal scale, quint64 requestId, const RenderedPage& result);
    void deliverRenderFailure(int page, quint64 requestId, const QString& error);

    void setTool(InkCanvas::Tool tool);
    void setTemporaryPan(bool active);
    void setCanvasPreferences(const CanvasPreferences& options);
    void setSelectionShape(InkCanvas::SelectionShape shape);
    void setPenColor(const QColor& color);
    void setPenWidth(qreal width);
    void setPenOpacity(qreal opacity);
    void setHighlighterStyle(const QColor& color, qreal widthPt);
    void setShapeStyle(const ShapeStyle& style);
    void setPressureEnabled(bool enabled);
    void setPressureSensitivity(qreal sensitivity);
    void setEraserMode(InkCanvas::EraseMode mode);
    void setEraserRadius(qreal radius);
    void setEditTextMarkups(bool enabled);
    void setInputFollowsTool(bool enabled);
    void setTextReviewActive(bool active);
    void setTextStyle(const QString& family, qreal size, const QColor& color,
                      bool bold, bool italic, const PageNoteStyle& note);
    void setDarkTheme(bool dark);
    void setEditingEnabled(bool enabled);
    void finishGesture();
    void cancelGesture();
    bool hasActiveGesture() const;
    bool isTextEditing() const;
    void clearSelection();
    bool hasSelectedObjects() const;
    bool canDeleteSelection() const;
    void deleteSelection();
    bool hasCuttableObjects() const;
    ObjectSelection selectedObjects() const;
    QPointF visiblePageCenterPdf(int page) const;
    void selectPageObjects(int page, const QSet<QUuid>& ids, bool includeTextMarkups = false);
    void locateAnnotation(int page, const QUuid& id);
    void deliverTextPage(int page, const std::shared_ptr<const PdfTextPage>& text);
    std::shared_ptr<const PdfTextPage> cachedTextPage(int page) const;
    PdfTextSelection textSelection() const { return m_textSelection; }
    int textSelectionPage() const { return m_textSelectionPage; }
    void clearTextSelection();
    void showSearchResult(int page, const QVector<TextMarkupQuad>& quads);
    void clearSearchResult();

signals:
    // Request IDs are monotonic for this widget, including across documents.
    // The host may skip cancelled work before starting its serial worker render.
    void renderRequested(int page, qreal scale, quint64 requestId);
    void renderCancelled(quint64 requestId);
    void currentPageChanged(int page);
    void viewStateChanged(const propernotes::DocumentView::ViewState& state, const QString& reason);
    void annotationsCommitted(int page, const propernotes::PageAnnotations& before,
                              const propernotes::PageAnnotations& after, const QString& reason, const QUuid& focusId);
    void normalToolCompleted(propernotes::InkCanvas::Tool tool, const QString& reason);
    void selectionChanged();
    void middleLassoCompleted();
    void objectCutRequested();
    void objectCopyRequested();
    void textEditingChanged(bool editing);
    void textPageRequested(int page);
    void linkMenuRequested(int page, const QPointF& pdfPoint, const QPoint& globalPos);
    void textSelectionChanged();
    void textSelectionCompleted();
    void activity(const QString& message);

protected:
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    struct CachedPage { RenderedPage page; qreal scale = 1; quint64 used = 0; quint64 revision = 0; };
    struct Request { int page = -1; qreal scale = 1; quint64 id = 0; };
    struct CachedTextPage { std::shared_ptr<const PdfTextPage> text; quint64 used = 0; };
    struct Row { int first = 0; int last = 0; qreal top = 0; qreal bottom = 0; };
    void rebuildLayout();
    void refreshVisible();
    void planRasterScales();
    void requestNext();
    void applyImage(int page);
    int objectSelectionPage(bool forDelete = false) const;
    void applyPendingObjectSelection(int page);
    void clearPendingObjectSelection();
    void configureCanvas(InkCanvas* canvas);
    void updatePenContactGate();
    void trimCache();
    void invalidateRequest();
    void requestTextPage(int page);
    void trimTextCache();
    void publishState(const QString& reason);
    void restoreAnchor(const ViewState& state);
    void applyViewState(const ViewState& state, bool fromBookmark);
    ViewState captureAt(const QPointF& viewportPoint) const;
    QPointF offset() const;
    void setOffset(const QPointF& value);
    qreal fittedZoom() const;
    qreal fittedZoomFor(int page, ZoomMode mode, bool facing) const;
    qreal rasterScaleFor(int page) const;
    int pageAt(const QPointF& contentPoint) const;
    bool isFacing() const;
    bool isContinuous() const;

    // Qt can resize just the viewport after laying out the scroll bars for a
    // new page. Keep a bookmark's anchor and scale through that correction.
    struct BookmarkPlacement { ViewState target; QSize readerSize; };
    std::optional<BookmarkPlacement> m_bookmarkPlacement;
    QVector<PageGeometry> m_pages;
    QVector<QRectF> m_pagePositions;
    QVector<Row> m_rows;
    QVector<int> m_visible;
    QMap<int, PageAnnotations> m_annotations;
    QHash<int, InkCanvas*> m_canvases;
    int m_objectActionPage = -1;
    int m_pendingObjectPage = -1;
    QSet<QUuid> m_pendingObjectIds;
    bool m_pendingObjectIncludesMarkup = false;
    QHash<int, CachedPage> m_cache;
    QHash<int, QString> m_errors;
    QSet<int> m_wanted;
    QHash<int, qreal> m_rasterScales;
    QSet<int> m_pendingTextPages;
    QHash<int, CachedTextPage> m_textPages;
    PdfTextSelection m_textSelection;
    int m_textSelectionPage = -1;
    QVector<TextMarkupQuad> m_searchQuads;
    int m_searchPage = -1;
    Request m_request;
    QSizeF m_contentSize;
    QTimer m_refreshTimer;
    QTimer m_rasterRefreshTimer;
    quint64 m_nextRequest = 0;
    quint64 m_clock = 0;
    qreal m_horizontalUnit = 1;
    qreal m_verticalUnit = 1;
    qreal m_shiftWheelRemainder = 0;
    CanvasPreferences m_options;
    qreal m_zoom = 1;
    int m_currentPage = -1;
    LayoutMode m_layout = LayoutMode::SingleContinuous;
    ZoomMode m_zoomMode = ZoomMode::FitWidth;
    InkCanvas::Tool m_tool = InkCanvas::Tool::Pen;
    bool m_temporaryPan = false;
    InkCanvas::SelectionShape m_selectionShape = InkCanvas::SelectionShape::Rectangle;
    InkCanvas::EraseMode m_eraserMode = InkCanvas::EraseMode::WholeStroke;
    QColor m_penColor = QColor("#202833");
    qreal m_penWidth = 2.5;
    qreal m_penOpacity = 1;
    QColor m_highlighterColor = QColor(255, 221, 67, 82);
    qreal m_highlighterWidthPt = 14;
    ShapeStyle m_shapeStyle;
    bool m_pressure = true;
    qreal m_sensitivity = 50;
    qreal m_eraserRadius = 8;
    QString m_textFamily = QStringLiteral("Segoe UI");
    qreal m_textSize = 12;
    QColor m_textColor = QColor("#202833");
    bool m_textBold = false;
    bool m_textItalic = false;
    PageNoteStyle m_noteStyle;
    bool m_inputFollowsTool = false;
    bool m_textReviewActive = false;
    bool m_editTextMarkups = true;
    bool m_dark = false;
    bool m_editing = false;
    bool m_rebuilding = false;
    bool m_refreshing = false;
    bool m_adjusting = false;
    bool m_suspended = false;
};

} // namespace propernotes
Q_DECLARE_METATYPE(propernotes::DocumentView::ViewState)
