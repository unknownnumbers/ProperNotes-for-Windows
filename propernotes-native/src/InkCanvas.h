// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "InkData.h"
#include "CanvasPreferences.h"
#include "PdfTextLayer.h"
#include <QImage>
#include <QPointer>
#include <QSet>
#include <QWidget>
#include <memory>
#include <optional>

class QContextMenuEvent;
class QDialog;
class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QPlainTextEdit;
class QTabletEvent;
class QToolButton;
class QWheelEvent;

namespace propernotes {

// Document history belongs to the host, not to this disposable page view.
class InkCanvas final : public QWidget {
    Q_OBJECT
public:
    enum class Tool { Pen, ObjectEraser, Pan, Select, TextBox, TextSelect, Highlighter, Line, Arrow, Rectangle, Ellipse, Note };
    enum class EraseMode { WholeStroke, PartialStroke };
    enum class SelectionShape { Rectangle, Lasso };
    enum class FinishReason { ForcedCommit, NormalRelease };
    Q_ENUM(Tool)
    Q_ENUM(EraseMode)
    static constexpr int PageMargin = 24;
    explicit InkCanvas(QWidget* parent = nullptr);
    ~InkCanvas() override;
    void setPage(int pageIndex, const QImage& background, const QTransform& pdfToImage,
                 const QRectF& pageRect, qreal rasterScale, const PageAnnotations& annotations);
    void setPageAnnotations(const PageAnnotations& annotations);
    PageAnnotations pageAnnotations() const { return m_annotations; }
    void clearPage();
    void setTool(Tool tool);
    void setTemporaryPan(bool active);
    void setCanvasPreferences(const CanvasPreferences& options) { m_options = options; }
    Tool tool() const { return m_tool; }
    static std::optional<ShapeKind> shapeKind(Tool tool);
    void setShapeStyle(const ShapeStyle& style) { m_shapeStyle = style; }
    void setPenColor(const QColor& color);
    void setPenWidth(qreal widthPt);
    void setPenOpacity(qreal opacity);
    void setHighlighterStyle(const QColor& color, qreal widthPt);
    void setPressureEnabled(bool enabled) { m_pressureEnabled = enabled; }
    void setPressureSensitivity(qreal sensitivity);
    void setEraserMode(EraseMode mode) { m_eraseMode = mode; }
    void setEraserRadius(qreal radiusPt);
    void setEditTextMarkups(bool enabled);
    void setSelectionShape(SelectionShape shape);
    void setTouchAndMouseAnnotate(bool enabled);
    void setTextReviewActive(bool active);
    void setTextStyle(const QString& family, qreal sizePt, const QColor& color,
                      bool bold, bool italic, const PageNoteStyle& note);
    void setEditingEnabled(bool enabled);
    void setDarkTheme(bool dark) { m_darkTheme = dark; update(); }
    void setZoom(qreal zoom);
    void setVisibleCanvasRect(const QRect& visibleRect);
    qreal zoom() const { return m_zoom; }
    int pageIndex() const { return m_pageIndex; }
    bool hasActiveGesture() const;
    bool hasPointerContact() const { return m_tabletActive || m_touchActive || m_gesture != Gesture::None; }
    bool hasPenContact() const { return m_tabletActive; }
    void cancelTouchOperation();
    void setExternalPenContact(bool down);
    bool isTextEditing() const { return m_editor != nullptr; }
    QSet<QUuid> selectionIds() const { return m_selection; }
    bool hasObjectSelection() const;
    bool hasEditableSelection() const;
    void deleteSelection();
    bool hasCuttableObjects() const;
    PageAnnotations selectedObjects() const;
    void selectObjects(const QSet<QUuid>& ids, bool includeTextMarkups = false);
    void clearSelection();
    void setTextPage(const std::shared_ptr<const PdfTextPage>& text);
    void setTextSelection(const QVector<TextMarkupQuad>& quads);
    void setSearchHighlight(const QVector<TextMarkupQuad>& quads);
    QRectF objectBounds(const QUuid& id) const;
    QPointF pdfPointAt(const QPointF& widgetPoint) const;
    QPointF widgetPointForPdf(const QPointF& pdfPoint) const;
    QSize sizeHint() const override;
    void finishActiveOperation(FinishReason reason = FinishReason::ForcedCommit);
    void finishGesture();
    void cancelActiveOperation();

signals:
    void annotationsCommitted(int pageIndex, const propernotes::PageAnnotations& before,
                              const propernotes::PageAnnotations& after, const QString& reason, const QUuid& focusId);
    void normalToolCompleted(propernotes::InkCanvas::Tool tool, const QString& reason);
    void selectionChanged();
    void middleLassoCompleted();
    void objectCutRequested();
    void objectCopyRequested();
    void textEditingChanged(bool editing);
    void textPageRequested(int pageIndex);
    void linkMenuRequested(int pageIndex, const QPointF& pdfPoint, const QPoint& globalPos);
    void textSelectionStarted();
    void textSelectionFinished(int pageIndex, const propernotes::PdfTextSelection& selection,
                               const QPointF& releasedAt);
    void operationFinished();
    void penContactChanged(bool down);
    void panRequested(const QPointF& delta);
    void zoomRequested(qreal factor, const QPointF& widgetAnchor);
    void activity(const QString& message);

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void tabletEvent(QTabletEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    enum class Gesture { None, Ink, Shape, Erase, Pan, Marquee, Move, ScaleSelection, RotateSelection, TextFrame, TextResize, TextSelection };
    enum class Source { None, Pen, Mouse, Touch };
    void pointerPress(const QPointF& position, const QPointF& global, qreal pressure, Source source,
                      Qt::KeyboardModifiers modifiers, bool tailEraser = false, bool forcePan = false);
    void pointerMove(const QPointF& position, const QPointF& global, qreal pressure, Qt::KeyboardModifiers modifiers);
    void pointerRelease(const QPointF& position, const QPointF& global, qreal pressure, Qt::KeyboardModifiers modifiers);
    void addPoint(const QPointF& position, qreal pressure);
    void updateShapeDraft(const QPointF& position, Qt::KeyboardModifiers modifiers);
    void eraseBetween(const QPointF& from, const QPointF& to);
    void rebuildInkCache();
    void updateExtent();
    void updateCursor();
    void resetGesture();
    void commit(const PageAnnotations& before, const QString& reason, const QUuid& focusId,
                bool normalCompletion, Tool completedTool);
    void beginTextEdit(const QUuid& id, const QRectF& newRect = {});
    void finishTextEdit(bool cancel);
    bool beginTextSelection(const QPointF& position);
    void updateTextSelection(const QPointF& position);
    void positionEditor();
    bool hasTransformSelection() const;
    bool hasSelectedTextMarkup() const;
    QRectF selectionBounds() const;
    template<class Object> bool selectedForEdit(const Object& object) const
    {
        return !object.locked && m_selection.contains(object.id);
    }
    void updateSelectionActions();
    QToolButton* selectionActionAt(const QPointF& position) const;
    void beginObjectStyleEdit();
    void cancelObjectStyleEdit();
    void setSelectionLocked(bool locked);
    QRectF selectionTransformFrame() const;
    QPointF selectionRotationHandle(const QRectF& frame) const;
    bool beginSelectionTransform(const QPointF& position, Source source);
    void updateSelectionTransform(const QPointF& position, Qt::KeyboardModifiers modifiers);
    void finishSelectionTransform(FinishReason reason);
    QUuid textAt(const QPointF& pdfPoint) const;
    QSet<QUuid> objectsIn(const QRectF& pdfRect) const;
    QPainterPath lassoPath() const;
    std::optional<QSet<QUuid>> objectsInLasso(const QPainterPath& region) const;
    QRectF movableSelectionBounds(const PageAnnotations& annotations) const;
    QUuid firstMovableId() const;
    const TextBox* selectedTextBoxForResize() const;
    int textResizeCornerAt(const QPointF& widgetPoint) const;
    QTransform pdfToWidget() const;
    QSizeF imageSize() const;
    bool insidePaper(const QPointF& position) const;
    QPointF clampedPdfPoint(const QPointF& position) const;
    qreal effectivePressure(qreal reported, bool nativePen) const;

    static constexpr int MaximumStrokePoints = 100000;
    static constexpr int MaximumLassoPoints = 2048;
    int m_pageIndex = -1;
    Tool m_tool = Tool::Pen;
    CanvasPreferences m_options;
    int m_strokeSmoothing = 0;
    bool m_immediateStroke = false;
    bool m_middleLassoActive = false;
    bool m_middleButtonDown = false;
    bool m_temporaryPan = false;
    InkPoint m_lastMeasuredPoint;
    Gesture m_gesture = Gesture::None;
    Source m_source = Source::None;
    EraseMode m_eraseMode = EraseMode::WholeStroke;
    SelectionShape m_selectionShape = SelectionShape::Rectangle;
    QColor m_penColor = QColor("#202833");
    qreal m_penWidthPt = 2.5;
    qreal m_penOpacity = 1.0;
    QColor m_highlighterColor = QColor(255, 221, 67, 82);
    qreal m_highlighterWidthPt = 14.0;
    ShapeStyle m_shapeStyle;
    qreal m_eraserRadiusPt = 8.0;
    bool m_pressureEnabled = true;
    qreal m_pressureSensitivity = 50;
    bool m_inkPressureEnabled = true;
    qreal m_inkSensitivity = 50;
    EraseMode m_activeEraseMode = EraseMode::WholeStroke;
    qreal m_activeEraserRadiusPt = 8;
    QString m_textFamily = QStringLiteral("Segoe UI");
    qreal m_textSizePt = 12;
    QColor m_textColor = QColor("#202833");
    bool m_textBold = false;
    bool m_textItalic = false;
    PageNoteStyle m_noteStyle;
    qreal m_zoom = 1.0;
    qreal m_imageScale = 1.0;
    qreal m_rasterScale = 1.0;
    qreal m_pageUserUnit = 1.0;
    bool m_editingEnabled = false;
    bool m_darkTheme = false;
    bool m_touchAndMouseAnnotate = false;
    bool m_textReviewActive = false;
    bool m_editTextMarkups = true;
    bool m_extendLasso = false;
    bool m_tabletActive = false;
    bool m_touchActive = false;
    bool m_tailEraser = false;
    bool m_hoverEraser = false;
    bool m_textFinishing = false;
    bool m_touchNavigationOnly = false;
    bool m_externalPenContact = false;
    bool m_suppressedTouch = false;
    QPointF m_previousErasePoint;
    QPointF m_previousPanGlobal;
    std::optional<QPointF> m_linkPressGlobal;
    QPointF m_hoverPosition;
    QPointF m_gestureStart;
    QPointF m_gestureEnd;
    QVector<QPointF> m_lassoPoints;
    QPointF m_previousTouchGlobal;
    qreal m_previousTouchDistance = 0;
    int m_previousTouchCount = 0;
    int m_resizeCorner = -1;
    QUuid m_focusId;
    QImage m_background;
    QImage m_inkCache;
    QTransform m_pdfToImage;
    QTransform m_imageToPdf;
    QRectF m_pageRect;
    PageAnnotations m_annotations;
    PageAnnotations m_beforeGesture;
    QSet<QUuid> m_selection;
    QSet<QUuid> m_selectionBeforeGesture;
    InkStroke m_pendingStroke;
    std::optional<ShapeAnnotation> m_pendingShape;
    PageAnnotations m_transformPreview;
    QPointF m_transformPivot;
    QPointF m_transformStart;
    bool m_transformRejected = false;
    QPlainTextEdit* m_editor = nullptr;
    QWidget* m_selectionActionsBackground = nullptr;
    QToolButton* m_objectStyleButton = nullptr;
    QToolButton* m_objectCutButton = nullptr;
    QToolButton* m_objectCopyButton = nullptr;
    QToolButton* m_deleteSelectionButton = nullptr;
    QToolButton* m_lockSelectionButton = nullptr;
    QToolButton* m_unlockSelectionButton = nullptr;
    QToolButton* m_touchSelectionAction = nullptr;
    QPointF m_touchSelectionStart;
    QPointer<QDialog> m_objectStyleDialog;
    QRect m_visibleCanvasRect;
    QUuid m_editTextId;
    QRectF m_editTextRect;
    bool m_editingRotatedText = false;
    PageAnnotations m_beforeTextEdit;
    std::shared_ptr<const PdfTextPage> m_textPage;
    QVector<TextMarkupQuad> m_selectedTextQuads;
    QVector<TextMarkupQuad> m_searchQuads;
    PdfTextSelection m_textPreview;
    QPointF m_textDragStart;
    QPointF m_textDragEnd;
    int m_textFirstGlyph = -1;
    int m_textLastGlyph = -1;
};
} // namespace propernotes
