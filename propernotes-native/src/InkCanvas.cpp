// SPDX-License-Identifier: GPL-3.0-only
#include "InkCanvas.h"
#include "ToolPreferences.h"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QContextMenuEvent>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QFontComboBox>
#include <QFormLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QInputMethod>
#include <QLabel>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPointingDevice>
#include <QPushButton>
#include <QScreen>
#include <QSignalBlocker>
#include <QTabletEvent>
#include <QTextDocument>
#include <QTextCursor>
#include <QTouchEvent>
#include <QToolButton>
#include <QVariant>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <type_traits>
#include <utility>

namespace propernotes {
namespace {
qreal pointSegmentDistance(const QPointF& point, const QPointF& a, const QPointF& b)
{
    const QPointF edge = b - a;
    const qreal length2 = QPointF::dotProduct(edge, edge);
    const qreal t = length2 > 0 ? std::clamp(QPointF::dotProduct(point - a, edge) / length2, 0.0, 1.0) : 0;
    return QLineF(point, a + edge * t).length();
}

qreal segmentDistance(const QPointF& a, const QPointF& b, const QPointF& c, const QPointF& d)
{
    if (QLineF(a, b).intersects(QLineF(c, d), nullptr) == QLineF::BoundedIntersection)
        return 0;
    return std::min({pointSegmentDistance(a, c, d), pointSegmentDistance(b, c, d),
                     pointSegmentDistance(c, a, b), pointSegmentDistance(d, a, b)});
}

bool strokeHit(const InkStroke& stroke, const QPointF& from, const QPointF& to, qreal radius)
{
    if (stroke.points.isEmpty())
        return false;
    if (stroke.points.size() == 1)
        return pointSegmentDistance(stroke.points.front().position, from, to) <= radius + strokeSampleWidth(stroke, stroke.points.front()) / 2;
    for (qsizetype i = 1; i < stroke.points.size(); ++i) {
        const auto& a = stroke.points[i - 1];
        const auto& b = stroke.points[i];
        const qreal halfWidth = std::max(strokeSampleWidth(stroke, a), strokeSampleWidth(stroke, b)) / 2;
        if (segmentDistance(from, to, a.position, b.position) <= radius + halfWidth)
            return true;
    }
    return false;
}

InkPoint interpolate(const InkPoint& a, const InkPoint& b, qreal t)
{
    return {a.position + (b.position - a.position) * t, a.pressure + (b.pressure - a.pressure) * t};
}

// The center-line distance to a convex eraser capsule minus the interpolated
// half-width is convex. Its removed sublevel set is a single interval.
bool cutInterval(const InkStroke& stroke, const InkPoint& a, const InkPoint& b,
                 const QPointF& from, const QPointF& to, qreal radius, qreal& enter, qreal& leave)
{
    const qreal maxRadius = radius + std::max(strokeSampleWidth(stroke, a), strokeSampleWidth(stroke, b)) / 2;
    if (segmentDistance(a.position, b.position, from, to) > maxRadius)
        return false;
    const auto distance = [&](qreal t) {
        const auto point = interpolate(a, b, t);
        return pointSegmentDistance(point.position, from, to) - radius - strokeSampleWidth(stroke, point) / 2;
    };
    qreal low = 0, high = 1;
    for (int step = 0; step < 22; ++step) {
        const qreal l = low + (high - low) / 3;
        const qreal r = high - (high - low) / 3;
        if (distance(l) < distance(r)) high = r; else low = l;
    }
    const qreal minimum = (low + high) / 2;
    if (std::min({distance(0), distance(1), distance(minimum)}) > 0)
        return false;
    enter = 0;
    if (distance(0) > 0) {
        low = 0; high = minimum;
        for (int step = 0; step < 26; ++step) {
            const qreal middle = (low + high) / 2;
            if (distance(middle) > 0) low = middle; else high = middle;
        }
        enter = high;
    }
    leave = 1;
    if (distance(1) > 0) {
        low = minimum; high = 1;
        for (int step = 0; step < 26; ++step) {
            const qreal middle = (low + high) / 2;
            if (distance(middle) <= 0) low = middle; else high = middle;
        }
        leave = low;
    }
    return true;
}

QVector<InkStroke> erasePartial(const InkStroke& stroke, const QPointF& from, const QPointF& to, qreal radius)
{
    if (!strokeHit(stroke, from, to, radius))
        return {stroke};
    if (stroke.points.size() == 1)
        return {};
    QVector<InkStroke> fragments;
    QVector<InkPoint> current;
    const auto flush = [&] {
        if (current.isEmpty()) return;
        InkStroke fragment = stroke;
        fragment.id = fragments.isEmpty() ? stroke.id : QUuid::createUuid();
        fragment.points = std::exchange(current, {});
        fragments.append(std::move(fragment));
    };
    bool changed = false;
    for (qsizetype index = 1; index < stroke.points.size(); ++index) {
        const auto& a = stroke.points[index - 1];
        const auto& b = stroke.points[index];
        qreal enter = 0, leave = 0;
        if (!cutInterval(stroke, a, b, from, to, radius, enter, leave)) {
            if (current.isEmpty()) current.append(a);
            current.append(b);
            continue;
        }
        changed = true;
        if (enter > 1e-8) {
            if (current.isEmpty()) current.append(a);
            current.append(interpolate(a, b, enter));
        }
        flush();
        if (leave < 1 - 1e-8) {
            current.append(interpolate(a, b, leave));
            current.append(b);
        }
    }
    flush();
    return changed ? fragments : QVector<InkStroke>{stroke};
}

bool rectHit(const QRectF& rect, const QPointF& from, const QPointF& to, qreal radius)
{
    if (rect.adjusted(-radius, -radius, radius, radius).contains(from) ||
        rect.adjusted(-radius, -radius, radius, radius).contains(to)) return true;
    const QRectF grown = rect.adjusted(-radius, -radius, radius, radius);
    for (const QLineF& edge : {QLineF(grown.topLeft(), grown.topRight()), QLineF(grown.topRight(), grown.bottomRight()),
                              QLineF(grown.bottomRight(), grown.bottomLeft()), QLineF(grown.bottomLeft(), grown.topLeft())}) {
        if (QLineF(from, to).intersects(edge, nullptr) == QLineF::BoundedIntersection) return true;
    }
    return false;
}

QPainterPath eraserArea(const QPointF& from, const QPointF& to, qreal radius)
{
    QPainterPath path;
    if (from == to) {
        path.addEllipse(from, radius, radius);
        return path;
    }
    path.moveTo(from);
    path.lineTo(to);
    QPainterPathStroker stroker;
    stroker.setWidth(radius * 2);
    stroker.setCapStyle(Qt::RoundCap);
    return stroker.createStroke(path);
}

void paintTextQuads(QPainter& painter, const QVector<TextMarkupQuad>& quads, const QColor& color)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    for (const auto& quad : quads) {
        QPolygonF polygon;
        polygon << quad.topLeft << quad.topRight << quad.bottomRight << quad.bottomLeft;
        painter.drawPolygon(polygon);
    }
}

std::array<QPointF, 4> rectCorners(const QRectF& rect)
{
    return {rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft()};
}

template<typename Annotations, typename Visit>
void visitSelectedAnnotations(Annotations& annotations, const QSet<QUuid>& ids, bool includeMarkup, Visit visit)
{
    const auto visitList = [&](auto& list) {
        for (auto& object : list) {
            if (ids.contains(object.id)) visit(object);
        }
    };
    visitList(annotations.strokes);
    visitList(annotations.shapes);
    visitList(annotations.textBoxes);
    if (includeMarkup) visitList(annotations.textMarkups);
}

template<typename Object>
auto& primaryColor(Object& object)
{
    if constexpr (std::is_same_v<std::remove_cv_t<Object>, ShapeAnnotation>)
        return object.style.strokeColor;
    else
        return object.color;
}

struct StyleNumber {
    QDoubleSpinBox* input = nullptr;
    QCheckBox* apply = nullptr;
    qreal initial = 0;

    bool changed() const { return input && (apply ? apply->isChecked() : input->value() != initial); }
};

class SelectionActionsBackground final : public QWidget {
public:
    explicit SelectionActionsBackground(QWidget* parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hide();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor border = palette().color(QPalette::WindowText);
        border.setAlpha(112);
        painter.setPen(border);
        painter.setBrush(palette().window());
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
    }
};

class SelectionActionButton final : public QToolButton {
public:
    SelectionActionButton(const QString& label, const QString& description, QWidget* parent) : QToolButton(parent)
    {
        setCursor(Qt::ArrowCursor);
        setText(label);
        setToolTip(description);
        setAccessibleName(description);
        setMinimumSize(44, 32);
        setFocusPolicy(Qt::TabFocus);
        hide();
    }

protected:
    void tabletEvent(QTabletEvent* event) override
    {
        event->accept();
        if (event->type() == QEvent::TabletPress)
            m_penPressed = event->button() == Qt::LeftButton
                && event->pointingDevice()->pointerType() != QPointingDevice::PointerType::Eraser;
        if (event->type() == QEvent::TabletRelease) {
            const bool activate = std::exchange(m_penPressed, false) && rect().contains(event->position().toPoint());
            if (activate) click();
        }
    }

    bool event(QEvent* event) override
    {
        if (event->type() == QEvent::Hide || event->type() == QEvent::WindowDeactivate) m_penPressed = false;
        return QToolButton::event(event);
    }

private:
    bool m_penPressed = false;
};
} // namespace

InkCanvas::InkCanvas(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_AcceptTouchEvents);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAccessibleName(QStringLiteral("PDF 页面和批注"));
    m_selectionActionsBackground = new SelectionActionsBackground(this);
    m_objectStyleButton = new SelectionActionButton(QStringLiteral("样式"), QStringLiteral("编辑所选批注的样式"), this);
    m_objectCutButton = new SelectionActionButton(QStringLiteral("剪切"), QStringLiteral("剪切所选的批注"), this);
    m_objectCopyButton = new SelectionActionButton(QStringLiteral("复制"), QStringLiteral("复制所选的批注"), this);
    m_deleteSelectionButton = new SelectionActionButton(QStringLiteral("删除"), QStringLiteral("删除所选的批注，可撤销"), this);
    m_lockSelectionButton = new SelectionActionButton(QStringLiteral("锁定"), QStringLiteral("锁定所选批注，防止误改"), this);
    m_unlockSelectionButton = new SelectionActionButton(QStringLiteral("解锁"), QStringLiteral("解锁所选批注"), this);
    connect(m_objectStyleButton, &QToolButton::clicked, this, &InkCanvas::beginObjectStyleEdit);
    connect(m_objectCutButton, &QToolButton::clicked, this, &InkCanvas::objectCutRequested);
    connect(m_objectCopyButton, &QToolButton::clicked, this, &InkCanvas::objectCopyRequested);
    connect(m_deleteSelectionButton, &QToolButton::clicked, this, &InkCanvas::deleteSelection);
    connect(m_lockSelectionButton, &QToolButton::clicked, this, [this] { setSelectionLocked(true); });
    connect(m_unlockSelectionButton, &QToolButton::clicked, this, [this] { setSelectionLocked(false); });
    qApp->installEventFilter(this);
    updateCursor();
    updateSelectionActions();
}

InkCanvas::~InkCanvas()
{
    qApp->removeEventFilter(this);
}

void InkCanvas::setPage(int pageIndex, const QImage& background, const QTransform& pdfToImage,
                        const QRectF& pageRect, qreal rasterScale, const PageAnnotations& annotations)
{
    finishActiveOperation();
    if (pageIndex != m_pageIndex || annotations != m_annotations) {
        m_touchSelectionAction = nullptr;
        cancelObjectStyleEdit();
    }
    if (pageIndex != m_pageIndex) {
        clearSelection();
        m_textPage.reset();
        m_selectedTextQuads.clear();
        m_searchQuads.clear();
    }
    m_pageIndex = pageIndex;
    m_background = background;
    m_background.setDevicePixelRatio(1.0);
    m_pdfToImage = pdfToImage;
    m_pageRect = pageRect.normalized();
    m_rasterScale = rasterScale;
    m_pageUserUnit = std::hypot(pdfToImage.m11(), pdfToImage.m12()) / rasterScale;
    bool invertible = false;
    m_imageToPdf = pdfToImage.inverted(&invertible);
    if (!invertible || m_pageRect.isEmpty() || !std::isfinite(rasterScale) || rasterScale <= 0 ||
        !std::isfinite(m_pageUserUnit) || m_pageUserUnit <= 0) {
        clearPage();
        Q_EMIT activity(QStringLiteral("页面坐标不可用，已停止编辑。"));
        return;
    }
    m_annotations = annotations;
    rebuildInkCache();
    updateExtent();
}

void InkCanvas::setPageAnnotations(const PageAnnotations& annotations)
{
    finishActiveOperation();
    m_touchSelectionAction = nullptr;
    cancelObjectStyleEdit();
    m_annotations = annotations;
    QSet<QUuid> valid;
    for (const auto& stroke : annotations.strokes) valid.insert(stroke.id);
    for (const auto& shape : annotations.shapes) valid.insert(shape.id);
    for (const auto& text : annotations.textBoxes) valid.insert(text.id);
    if (m_editTextMarkups)
        for (const auto& markup : annotations.textMarkups) valid.insert(markup.id);
    m_selection.intersect(valid);
    rebuildInkCache();
    updateSelectionActions();
    Q_EMIT selectionChanged();
}

void InkCanvas::clearPage()
{
    finishActiveOperation();
    m_touchSelectionAction = nullptr;
    cancelObjectStyleEdit();
    m_pageIndex = -1;
    m_background = {};
    m_inkCache = {};
    m_pageRect = {};
    m_annotations = {};
    m_textPage.reset();
    m_selectedTextQuads.clear();
    m_searchQuads.clear();
    clearSelection();
    m_editingEnabled = false;
    updateExtent();
}

void InkCanvas::setTemporaryPan(bool active)
{
    if (m_temporaryPan == active) return;
    m_temporaryPan = active;
    updateCursor();
    update();
}

void InkCanvas::setTool(Tool tool)
{
    if (m_tool == tool) return;
    finishActiveOperation();
    m_touchSelectionAction = nullptr;
    cancelObjectStyleEdit();
    m_tool = tool;
    if (tool == Tool::TextSelect)
        clearSelection();
    updateCursor();
    updateSelectionActions();
    update();
}

std::optional<ShapeKind> InkCanvas::shapeKind(Tool tool)
{
    switch (tool) {
    case Tool::Line: return ShapeKind::Line;
    case Tool::Arrow: return ShapeKind::Arrow;
    case Tool::Rectangle: return ShapeKind::Rectangle;
    case Tool::Ellipse: return ShapeKind::Ellipse;
    default: return std::nullopt;
    }
}

void InkCanvas::setPenColor(const QColor& color) { if (color.isValid()) m_penColor = color; }
void InkCanvas::setPenWidth(qreal width) { if (std::isfinite(width)) m_penWidthPt = std::clamp(width, 0.5, 24.0); }
void InkCanvas::setPenOpacity(qreal opacity) { if (std::isfinite(opacity)) m_penOpacity = std::clamp(opacity, 0.0, 1.0); }
void InkCanvas::setHighlighterStyle(const QColor& color, qreal widthPt)
{
    if (!color.isValid() || color.alpha() == 0 || !std::isfinite(widthPt))
        return;
    m_highlighterColor = color;
    m_highlighterWidthPt = std::clamp(widthPt, qreal(2), qreal(48));
}
void InkCanvas::setPressureSensitivity(qreal sensitivity) { if (std::isfinite(sensitivity)) m_pressureSensitivity = std::clamp(sensitivity, 0.0, 100.0); }
void InkCanvas::setEraserRadius(qreal radius) { if (std::isfinite(radius)) m_eraserRadiusPt = std::clamp(radius, 1.0, 100.0); }
void InkCanvas::setSelectionShape(SelectionShape shape)
{
    if (m_selectionShape == shape) return;
    if (m_gesture == Gesture::Marquee) cancelActiveOperation();
    m_selectionShape = shape;
}
void InkCanvas::setEditTextMarkups(bool enabled)
{
    if (m_editTextMarkups == enabled) return;
    if (m_gesture == Gesture::Erase || m_gesture == Gesture::Marquee) cancelActiveOperation();
    m_editTextMarkups = enabled;
    if (enabled) return;

    const auto before = m_selection;
    for (const auto& markup : m_annotations.textMarkups) {
        m_selection.remove(markup.id);
        m_selectionBeforeGesture.remove(markup.id);
    }
    if (before != m_selection) {
        m_touchSelectionAction = nullptr;
        cancelObjectStyleEdit();
        updateSelectionActions();
        Q_EMIT selectionChanged();
        update();
    }
}
void InkCanvas::setTouchAndMouseAnnotate(bool enabled) { if (m_touchAndMouseAnnotate != enabled) finishActiveOperation(); m_touchAndMouseAnnotate = enabled; }
void InkCanvas::setTextReviewActive(bool active)
{
    if (m_textReviewActive == active) return;
    m_textReviewActive = active;
    if (m_gesture == Gesture::TextSelection) finishActiveOperation();
}

void InkCanvas::setTextStyle(const QString& family, qreal size, const QColor& color,
                             bool bold, bool italic, const PageNoteStyle& note)
{
    if (!family.isEmpty()) m_textFamily = family;
    if (std::isfinite(size)) m_textSizePt = std::clamp(size, 4.0, 240.0);
    if (color.isValid()) m_textColor = color;
    m_textBold = bold;
    m_textItalic = italic;
    m_noteStyle = note;
}

void InkCanvas::setEditingEnabled(bool enabled)
{
    if (enabled == m_editingEnabled) return;
    if (!enabled && m_editingEnabled) finishActiveOperation();
    m_editingEnabled = enabled;
    if (!enabled) {
        m_touchSelectionAction = nullptr;
        cancelObjectStyleEdit();
    }
    updateCursor();
    updateSelectionActions();
}

bool InkCanvas::hasActiveGesture() const { return m_gesture != Gesture::None || m_editor || m_objectStyleDialog || m_touchSelectionAction; }

void InkCanvas::setTextPage(const std::shared_ptr<const PdfTextPage>& text)
{
    if (m_gesture != Gesture::TextSelection || m_textFirstGlyph < 0)
        m_textPage = text;
}

void InkCanvas::setTextSelection(const QVector<TextMarkupQuad>& quads)
{
    m_selectedTextQuads = quads;
    update();
}

void InkCanvas::setSearchHighlight(const QVector<TextMarkupQuad>& quads)
{
    m_searchQuads = quads;
    update();
}

void InkCanvas::setZoom(qreal zoom)
{
    if (!std::isfinite(zoom)) return;
    const qreal bounded = std::clamp(zoom, 1e-6, 4.0);
    if (bounded == m_zoom) return;
    m_zoom = bounded;
    updateExtent();
}

void InkCanvas::setVisibleCanvasRect(const QRect& visibleRect)
{
    if (visibleRect == m_visibleCanvasRect) return;
    m_visibleCanvasRect = visibleRect;
    if (!m_visibleCanvasRect.intersects(rect())) cancelObjectStyleEdit();
    else if (m_editingRotatedText) positionEditor();
    updateSelectionActions();
}

QSizeF InkCanvas::imageSize() const
{
    // PDF geometry gives the page extent. The last row or column of the
    // backing QImage may exist only because allocation rounds up to pixels.
    return m_pdfToImage.mapRect(m_pageRect).size();
}

void InkCanvas::updateExtent()
{
    m_imageScale = m_zoom / m_rasterScale;
    resize(sizeHint());
    positionEditor();
    updateSelectionActions();
    updateGeometry();
    update();
}

QSize InkCanvas::sizeHint() const
{
    if (m_pageIndex < 0) return {640, 720};
    const QSizeF image = imageSize();
    return {int(std::ceil(image.width() * m_imageScale)) + PageMargin * 2,
            int(std::ceil(image.height() * m_imageScale)) + PageMargin * 2};
}

QTransform InkCanvas::pdfToWidget() const
{
    return {m_pdfToImage.m11() * m_imageScale, m_pdfToImage.m12() * m_imageScale,
            m_pdfToImage.m21() * m_imageScale, m_pdfToImage.m22() * m_imageScale,
            PageMargin + m_pdfToImage.dx() * m_imageScale, PageMargin + m_pdfToImage.dy() * m_imageScale};
}

QPointF InkCanvas::pdfPointAt(const QPointF& position) const { return m_imageToPdf.map((position - QPointF(PageMargin, PageMargin)) / m_imageScale); }
QPointF InkCanvas::widgetPointForPdf(const QPointF& point) const { return pdfToWidget().map(point); }
bool InkCanvas::insidePaper(const QPointF& point) const
{
    return !m_background.isNull() && QRectF(QPointF(PageMargin, PageMargin), imageSize() * m_imageScale).contains(point);
}
QPointF InkCanvas::clampedPdfPoint(const QPointF& position) const
{
    QPointF point = pdfPointAt(position);
    point.setX(std::clamp(point.x(), m_pageRect.left(), m_pageRect.right()));
    point.setY(std::clamp(point.y(), m_pageRect.top(), m_pageRect.bottom()));
    return point;
}

qreal InkCanvas::effectivePressure(qreal reported, bool nativePen) const
{
    const bool enabled = m_gesture == Gesture::Ink ? m_inkPressureEnabled : m_pressureEnabled;
    const qreal sensitivity = m_gesture == Gesture::Ink ? m_inkSensitivity : m_pressureSensitivity;
    if (!nativePen || !enabled) return 0.6;
    const qreal bounded = std::clamp(std::isfinite(reported) ? reported : 0.6, 0.0, 1.0);
    return std::pow(bounded, std::pow(2.0, (50.0 - sensitivity) / 50.0));
}

void InkCanvas::rebuildInkCache()
{
    if (!m_options.showAnnotations || m_background.isNull() || (m_annotations.strokes.isEmpty() && m_annotations.shapes.isEmpty() && m_annotations.textBoxes.isEmpty()
        && m_annotations.textMarkups.isEmpty())) {
        m_inkCache = {};
        update();
        return;
    }
    // Composite highlights against the page itself so Multiply preserves the
    // original ink of the printed text beneath a translucent review mark.
    m_inkCache = m_background.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&m_inkCache);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setWorldTransform(m_pdfToImage);
    for (const auto& markup : m_annotations.textMarkups) paintTextMarkup(painter, markup);
    qsizetype strokeIndex = 0;
    for (const auto& stroke : m_annotations.strokes) {
        const bool preview = !m_transformPreview.strokes.isEmpty() && selectedForEdit(stroke);
        paintInkStroke(painter, preview ? m_transformPreview.strokes[strokeIndex++] : stroke);
    }
    qsizetype shapeIndex = 0;
    for (const auto& shape : m_annotations.shapes) {
        const bool preview = !m_transformPreview.shapes.isEmpty() && selectedForEdit(shape);
        paintShape(painter, preview ? m_transformPreview.shapes[shapeIndex++] : shape);
    }
    qsizetype textIndex = 0;
    for (const auto& text : m_annotations.textBoxes) {
        const bool preview = !m_transformPreview.textBoxes.isEmpty() && selectedForEdit(text);
        if (!m_editor || text.id != m_editTextId)
            paintTextBox(painter, preview ? m_transformPreview.textBoxes[textIndex++] : text);
    }
    update();
}

void InkCanvas::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(m_darkTheme ? "#1d222b" : "#e7eaf0"));
    painter.setRenderHint(QPainter::Antialiasing);
    if (m_pageIndex < 0) {
        painter.setPen(QColor(m_darkTheme ? "#a8b3c6" : "#657084"));
        painter.drawText(rect().adjusted(32, 32, -32, -32), Qt::AlignCenter | Qt::TextWordWrap,
                         QStringLiteral("打开本地 PDF，开始批注"));
        return;
    }
    const QRectF paper(QPointF(PageMargin, PageMargin), imageSize() * m_imageScale);
    painter.fillRect(paper.translated(3, 4), QColor(0, 0, 0, 24));
    painter.fillRect(paper, Qt::white);
    if (m_background.isNull()) {
        painter.setPen(QColor("#657084"));
        painter.drawText(paper, Qt::AlignCenter, QStringLiteral("正在显示页面…"));
    } else {
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QImage& image = m_inkCache.isNull() ? m_background : m_inkCache;
        painter.drawImage(paper, image, QRectF(QPointF(), imageSize()));
    }
    painter.save();
    painter.setClipRect(paper);
    painter.setWorldTransform(pdfToWidget());
    // Paint one fresh preview over the page on each repaint. Never stamp
    // individual translucent segments into a persistent stroke buffer.
    const bool drawing = m_gesture == Gesture::Ink;
    const bool highlighting = drawing && m_pendingStroke.kind == InkStrokeKind::Highlighter;
    if (highlighting) paintInkStroke(painter, m_pendingStroke);
    paintTextQuads(painter, m_searchQuads, QColor(255, 169, 17, 105));
    const auto& selection = m_gesture == Gesture::TextSelection ? m_textPreview.quads : m_selectedTextQuads;
    paintTextQuads(painter, selection, QColor(48, 128, 237, 105));
    if (drawing && !highlighting) paintInkStroke(painter, m_pendingStroke);
    if (m_pendingShape && validShape(*m_pendingShape)) paintShape(painter, *m_pendingShape);
    painter.restore();
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor("#2674d9"), 1.3, Qt::DashLine));
    const bool lasso = m_gesture == Gesture::Marquee && (m_middleLassoActive || m_selectionShape == SelectionShape::Lasso);
    if (lasso) {
        painter.setBrush(QColor(38, 116, 217, 35));
        painter.drawPath(pdfToWidget().map(lassoPath()));
        painter.setBrush(Qt::NoBrush);
    } else if (m_gesture == Gesture::Marquee || m_gesture == Gesture::TextFrame) {
        painter.drawRect(pdfToWidget().mapRect(QRectF(m_gestureStart, m_gestureEnd).normalized()));
    }
    if (!m_selection.isEmpty() && (!lasso || m_extendLasso)) {
        const bool transformHandles = hasTransformSelection() && (m_gesture == Gesture::None ||
            m_gesture == Gesture::ScaleSelection || m_gesture == Gesture::RotateSelection);
        const QTransform transform = pdfToWidget();
        const QRectF frame = transformHandles ? selectionTransformFrame() : transform.mapRect(movableSelectionBounds(m_annotations));
        if (m_transformRejected) painter.setPen(QPen(QColor("#b14838"), 1.3, Qt::DashLine));
        if (!frame.isEmpty()) painter.drawRect(frame);
        if (transformHandles) {
            painter.setPen(QPen(QColor("#2674d9"), 1.3));
            painter.setBrush(Qt::white);
            for (const auto& corner : rectCorners(frame))
                painter.drawRect(QRectF(corner - QPointF(4.5, 4.5), QSizeF(9, 9)));
            const QPointF handle = selectionRotationHandle(frame);
            const qreal edge = handle.y() < frame.top() ? frame.top() : frame.bottom();
            painter.drawLine(QPointF(handle.x(), edge), handle);
            painter.drawEllipse(handle, 6, 6);
        }
        if (const auto* text = selectedTextBoxForResize()) {
            const TextBox& box = m_transformPreview.textBoxes.isEmpty() ? *text : m_transformPreview.textBoxes.front();
            const QTransform boxToWidget = textBoxRotation(box) * transform;
            QPolygonF outline;
            for (const auto& point : rectCorners(box.rect)) outline.append(boxToWidget.map(point));
            painter.setPen(QPen(QColor("#2674d9"), 1.3, Qt::DashLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawPolygon(outline);
            if (m_gesture == Gesture::None || m_gesture == Gesture::TextResize) {
                painter.setPen(QPen(QColor("#2674d9"), 1.3));
                painter.setBrush(QColor("#e4efff"));
                for (const QPointF& corner : outline)
                    painter.drawRect(QRectF(corner - QPointF(3.5, 3.5), QSizeF(7, 7)));
            }
        }
        const auto drawLockedBounds = [&](const auto& objects, auto boundsOf) {
            for (const auto& object : objects)
                if (object.locked && m_selection.contains(object.id))
                    painter.drawRect(transform.mapRect(boundsOf(object)));
        };
        painter.setBrush(Qt::NoBrush);
        const QColor lockedColor(m_darkTheme ? "#a28e6c" : "#8b6136");
        painter.setPen(QPen(lockedColor, 1.3, Qt::DotLine));
        drawLockedBounds(m_annotations.strokes, inkStrokeBounds);
        drawLockedBounds(m_annotations.shapes, shapeBounds);
        drawLockedBounds(m_annotations.textBoxes, textBoxBounds);
        for (const auto& markup : m_annotations.textMarkups) {
            if (!m_selection.contains(markup.id)) continue;
            painter.setPen(QPen(markup.locked ? lockedColor : QColor("#2674d9"), 1.3, Qt::DotLine));
            painter.drawPath(transform.map(textMarkupPath(markup)));
        }
    }
    if (m_editingEnabled && (m_tool == Tool::ObjectEraser || m_hoverEraser) && insidePaper(m_hoverPosition)) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor("#2674d9"), 1.2));
        painter.drawEllipse(m_hoverPosition, m_eraserRadiusPt * m_zoom, m_eraserRadiusPt * m_zoom);
    }
}

void InkCanvas::clearSelection()
{
    if (m_selection.isEmpty()) return;
    m_touchSelectionAction = nullptr;
    if (m_gesture == Gesture::ScaleSelection || m_gesture == Gesture::RotateSelection)
        finishSelectionTransform(FinishReason::ForcedCommit);
    m_selection.clear();
    cancelObjectStyleEdit();
    updateSelectionActions();
    Q_EMIT selectionChanged();
    update();
}

bool InkCanvas::hasSelectedTextMarkup() const
{
    return m_editTextMarkups && !m_selection.isEmpty() && std::any_of(m_annotations.textMarkups.cbegin(),
        m_annotations.textMarkups.cend(), [this](const TextMarkup& markup) { return m_selection.contains(markup.id); });
}

bool InkCanvas::hasTransformSelection() const
{
    if (!m_editingEnabled || m_pageIndex < 0 || m_background.isNull() || m_tool != Tool::Select || m_selection.isEmpty())
        return false;
    const auto editable = [this](const auto& object) { return selectedForEdit(object); };
    return std::any_of(m_annotations.strokes.cbegin(), m_annotations.strokes.cend(), editable)
        || std::any_of(m_annotations.shapes.cbegin(), m_annotations.shapes.cend(), editable)
        || std::any_of(m_annotations.textBoxes.cbegin(), m_annotations.textBoxes.cend(), editable);
}

bool InkCanvas::hasObjectSelection() const
{
    return m_editingEnabled && m_pageIndex >= 0 && !m_background.isNull() && m_tool == Tool::Select
        && !m_selection.isEmpty() && !hasSelectedTextMarkup();
}

bool InkCanvas::hasCuttableObjects() const
{
    return hasObjectSelection() && hasTransformSelection();
}

bool InkCanvas::hasEditableSelection() const
{
    if (!m_editingEnabled || m_pageIndex < 0 || m_background.isNull() || m_tool != Tool::Select || m_selection.isEmpty())
        return false;
    if (hasTransformSelection()) return true;
    return m_editTextMarkups && std::any_of(m_annotations.textMarkups.cbegin(), m_annotations.textMarkups.cend(),
        [this](const TextMarkup& markup) { return selectedForEdit(markup); });
}

PageAnnotations InkCanvas::selectedObjects() const
{
    PageAnnotations result;
    if (!hasObjectSelection()) return result;
    for (const auto& stroke : m_annotations.strokes) {
        if (m_selection.contains(stroke.id)) result.strokes.append(stroke);
    }
    for (const auto& shape : m_annotations.shapes) {
        if (m_selection.contains(shape.id)) result.shapes.append(shape);
    }
    for (const auto& text : m_annotations.textBoxes) {
        if (m_selection.contains(text.id)) result.textBoxes.append(text);
    }
    return result;
}

void InkCanvas::selectObjects(const QSet<QUuid>& ids, bool includeTextMarkups)
{
    if (!m_editingEnabled || m_pageIndex < 0 || m_background.isNull() || m_tool != Tool::Select || hasActiveGesture()) return;
    QSet<QUuid> valid;
    for (const auto& stroke : m_annotations.strokes) {
        if (ids.contains(stroke.id)) valid.insert(stroke.id);
    }
    for (const auto& shape : m_annotations.shapes) {
        if (ids.contains(shape.id)) valid.insert(shape.id);
    }
    for (const auto& text : m_annotations.textBoxes) {
        if (ids.contains(text.id)) valid.insert(text.id);
    }
    if (includeTextMarkups && m_editTextMarkups) {
        for (const auto& markup : m_annotations.textMarkups) {
            if (ids.contains(markup.id)) valid.insert(markup.id);
        }
    }
    if (valid == m_selection) return;
    m_selection = std::move(valid);
    updateSelectionActions();
    Q_EMIT selectionChanged();
    update();
}

void InkCanvas::updateSelectionActions()
{
    const std::array buttons {m_objectStyleButton, m_objectCutButton, m_objectCopyButton,
        m_deleteSelectionButton, m_lockSelectionButton, m_unlockSelectionButton};
    const auto hideActions = [this, &buttons] {
        for (auto* button : buttons) button->hide();
        m_selectionActionsBackground->hide();
    };
    if (m_gesture != Gesture::None || m_editor || m_objectStyleDialog || m_externalPenContact || !m_editingEnabled
        || m_pageIndex < 0 || m_background.isNull() || m_tool != Tool::Select || m_selection.isEmpty()) {
        hideActions();
        return;
    }

    const bool editable = hasEditableSelection();
    const bool copyable = hasObjectSelection();
    bool locked = false;
    visitSelectedAnnotations(std::as_const(m_annotations), m_selection, m_editTextMarkups,
        [&locked](const auto& object) { locked |= object.locked; });

    bool hasRotateHandle = hasTransformSelection();
    const QRect visible = m_visibleCanvasRect.intersected(rect());
    const QRect available = visible.adjusted(6, 6, -6, -6);
    QRectF frame = hasRotateHandle ? selectionTransformFrame() : QRectF();
    if (!frame.intersects(QRectF(visible))) {
        frame = pdfToWidget().mapRect(selectionBounds());
        hasRotateHandle = false;
    }
    const QRectF visibleFrame = frame.intersected(QRectF(visible));
    QVector<QToolButton*> actions;
    const std::array shown {editable, hasCuttableObjects(), copyable, editable, editable, locked};
    for (size_t i = 0; i < buttons.size(); ++i) {
        if (shown[i]) actions.append(buttons[i]);
        else buttons[i]->hide();
    }
    if (actions.isEmpty()) {
        m_selectionActionsBackground->hide();
        return;
    }

    constexpr int gap = 3;
    QSize buttonSize;
    for (const auto* button : std::as_const(actions))
        buttonSize = buttonSize.expandedTo(button->sizeHint().expandedTo(button->minimumSize()));
    const int count = int(actions.size());
    const int rowWidth = count * (buttonSize.width() + gap) - gap;
    const bool horizontal = rowWidth <= available.width();
    const QSize extent = horizontal ? QSize(rowWidth, buttonSize.height()) : QSize(buttonSize.width(), count * (buttonSize.height() + gap) - gap);
    if (extent.width() > available.width() || extent.height() > available.height() || visibleFrame.isEmpty()) {
        hideActions();
        return;
    }

    const int maxX = available.x() + available.width() - extent.width();
    const int maxY = available.y() + available.height() - extent.height();
    const qreal rotateY = hasRotateHandle ? selectionRotationHandle(frame).y() : visibleFrame.center().y();
    const int below = qRound(std::max(visibleFrame.bottom(), rotateY)) + 14;
    const int above = qRound(std::min(visibleFrame.top(), rotateY)) - extent.height() - 14;
    const int x = std::clamp(qRound(visibleFrame.right()) - extent.width(), available.x(), maxX);
    const int y = below <= maxY ? std::max(below, available.y()) : std::clamp(above, available.y(), maxY);
    QPoint position(x, y);
    constexpr int padding = 4;
    m_selectionActionsBackground->setGeometry(QRect(position, extent).adjusted(-padding, -padding, padding, padding));
    m_selectionActionsBackground->show();
    const QPoint step = horizontal ? QPoint(buttonSize.width() + gap, 0) : QPoint(0, buttonSize.height() + gap);
    for (auto* button : std::as_const(actions)) {
        button->setGeometry(QRect(position, buttonSize));
        button->show();
        position += step;
    }
}

QToolButton* InkCanvas::selectionActionAt(const QPointF& position) const
{
    for (auto* button : {m_objectStyleButton, m_objectCutButton, m_objectCopyButton, m_deleteSelectionButton,
             m_lockSelectionButton, m_unlockSelectionButton}) {
        if (button->isVisible() && button->isEnabled() && button->geometry().contains(position.toPoint())) return button;
    }
    return nullptr;
}

void InkCanvas::setSelectionLocked(bool locked)
{
    if (!m_editingEnabled || m_pageIndex < 0 || m_background.isNull() || m_tool != Tool::Select
        || m_selection.isEmpty() || hasActiveGesture() || hasPointerContact() || m_externalPenContact)
        return;
    const auto before = m_annotations;
    QUuid focus;
    visitSelectedAnnotations(m_annotations, m_selection, m_editTextMarkups, [&](auto& object) {
        if (object.locked == locked) return;
        object.locked = locked;
        if (focus.isNull()) focus = object.id;
    });
    if (!focus.isNull())
        commit(before, locked ? QStringLiteral("annotation-lock") : QStringLiteral("annotation-unlock"),
            focus, false, Tool::Select);
}

void InkCanvas::beginObjectStyleEdit()
{
    if (!hasEditableSelection() || hasActiveGesture() || hasPointerContact() || m_externalPenContact) return;

    const auto before = m_annotations;
    const auto ids = m_selection;
    const int page = m_pageIndex;
    const qreal userUnit = m_pageUserUnit;
    const bool mixed = ids.size() > 1;
    const InkStroke* ink = nullptr;
    const ShapeAnnotation* shape = nullptr;
    const ShapeAnnotation* areaShape = nullptr;
    const TextBox* text = nullptr;
    QColor initialNoteFill;
    bool highlighter = false;
    bool normalWidth = false;
    bool minimumOpacity = false;
    qsizetype count = 0;
    QColor initialColor;
    visitSelectedAnnotations(before, ids, m_editTextMarkups, [&](const auto& object) {
        if (object.locked) return;
        if (count++ == 0) initialColor = primaryColor(object);
        using Object = std::decay_t<decltype(object)>;
        if constexpr (std::is_same_v<Object, InkStroke>) {
            if (!ink) ink = &object;
            highlighter |= object.kind == InkStrokeKind::Highlighter;
            normalWidth |= object.kind == InkStrokeKind::Pen;
        } else if constexpr (std::is_same_v<Object, ShapeAnnotation>) {
            if (!shape) shape = &object;
            if (!areaShape && isAreaShape(object.kind)) areaShape = &object;
            normalWidth = true;
            minimumOpacity = true;
        } else if constexpr (std::is_same_v<Object, TextBox>) {
            if (!text) text = &object;
            if (object.isNote()) {
                if (!initialNoteFill.isValid()) initialNoteFill = object.noteFill;
                minimumOpacity = true;
            }
        } else {
            minimumOpacity = true;
        }
    });
    if (count == 0) return;

    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->setWindowTitle(QStringLiteral("编辑所选批注的样式"));
    auto* form = new QFormLayout(dialog);
    if (mixed) {
        auto* scope = new QLabel(QStringLiteral("编辑 %1 个未锁定批注。勾选要应用的字段。").arg(count), dialog);
        scope->setWordWrap(true);
        form->addRow(scope);
    }

    const auto addField = [form, dialog, mixed](const QString& label, QWidget* field) -> QCheckBox* {
        if (!mixed) {
            form->addRow(label, field);
            return nullptr;
        }
        auto* apply = new QCheckBox(label, dialog);
        field->setEnabled(false);
        form->addRow(apply, field);
        connect(apply, &QCheckBox::toggled, field, &QWidget::setEnabled);
        return apply;
    };
    const auto colorControl = [this, dialog](const QColor& initial) {
        auto* button = new QPushButton(dialog);
        auto* picker = new QColorDialog(QColor(initial.rgb()), dialog);
        auto color = std::make_shared<QColor>(QColor(initial.rgb()));
        const auto showColor = [button](const QColor& value) {
            QPixmap swatch(18, 18);
            swatch.fill(value);
            button->setIcon(QIcon(swatch));
            button->setText(value.name(QColor::HexRgb));
        };
        showColor(*color);
        connect(button, &QPushButton::clicked, picker, [picker, color] {
            picker->setCurrentColor(*color);
            picker->open();
        });
        connect(picker, &QColorDialog::colorSelected, button, [color, showColor](const QColor& value) {
            *color = QColor(value.rgb());
            showColor(*color);
        });
        return std::pair{button, color};
    };
    const auto numberControl = [dialog](qreal initial, qreal minimum, qreal maximum, qreal step, int decimals,
                                        const QString& suffix) {
        auto* field = new QDoubleSpinBox(dialog);
        field->setDecimals(decimals);
        field->setSingleStep(step);
        field->setSuffix(suffix);
        field->setRange(minimum, maximum);
        field->setValue(initial);
        return StyleNumber{field, nullptr, field->value()};
    };

    const auto [colorButton, draftColor] = colorControl(initialColor);
    const QString colorLabel = mixed ? QStringLiteral("主颜色") : shape ? QStringLiteral("线条颜色")
        : text ? QStringLiteral("文字颜色") : QStringLiteral("颜色");
    auto* applyColor = addField(colorLabel, colorButton);

    const qreal initialOpacity = initialColor.alphaF() * 100;
    const qreal opacityFloor = minimumOpacity || highlighter ? 1.0 : 0.0;
    auto opacity = numberControl(initialOpacity, mixed ? opacityFloor : std::min(initialOpacity, opacityFloor),
        100, 1, 2, QStringLiteral("%"));
    opacity.apply = addField(shape && !mixed ? QStringLiteral("线条不透明度") : QStringLiteral("不透明度"), opacity.input);

    StyleNumber width;
    if (ink || shape) {
        const qreal value = (ink ? ink->widthPt : shape->style.widthPt) * userUnit;
        const qreal minWidth = highlighter ? MinHighlighterWidthPt : 0.5;
        const qreal maxWidth = normalWidth ? 24.0 : MaxHighlighterWidthPt;
        width = numberControl(value, mixed ? minWidth : std::min(minWidth, value),
            mixed ? maxWidth : std::max(maxWidth, value), 0.5, 3, QStringLiteral(" pt"));
        width.apply = addField(mixed ? QStringLiteral("粗细（笔迹／形状）") : QStringLiteral("粗细"), width.input);
    }

    QFontComboBox* family = nullptr;
    QCheckBox* applyFamily = nullptr;
    QString initialFamily;
    StyleNumber fontSize;
    QCheckBox* bold = nullptr;
    QCheckBox* italic = nullptr;
    QCheckBox* applyBold = nullptr;
    QCheckBox* applyItalic = nullptr;
    if (text) {
        family = new QFontComboBox(dialog);
        family->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        family->setMinimumContentsLength(18);
        family->setCurrentFont(QFont(text->fontFamily));
        initialFamily = family->currentFont().family();
        applyFamily = addField(mixed ? QStringLiteral("字体（文字框／便笺）") : QStringLiteral("字体"), family);
        const qreal value = text->fontSizePt * userUnit;
        fontSize = numberControl(value, mixed ? 4.0 : std::min(4.0, value),
            mixed ? 240.0 : std::max(240.0, value), 1, 3, QStringLiteral(" pt"));
        fontSize.apply = addField(mixed ? QStringLiteral("字号（文字框／便笺）") : QStringLiteral("字号"), fontSize.input);
        bold = new QCheckBox(QStringLiteral("启用"), dialog);
        italic = new QCheckBox(QStringLiteral("启用"), dialog);
        bold->setChecked(text->bold);
        italic->setChecked(text->italic);
        applyBold = addField(QStringLiteral("粗体"), bold);
        applyItalic = addField(QStringLiteral("斜体"), italic);
    }

    QCheckBox* applyNoteFill = nullptr;
    StyleNumber noteOpacity;
    std::shared_ptr<QColor> draftNoteFill;
    if (initialNoteFill.isValid()) {
        const auto fill = colorControl(initialNoteFill);
        draftNoteFill = fill.second;
        applyNoteFill = addField(QStringLiteral("便笺底色"), fill.first);
        noteOpacity = numberControl(initialNoteFill.alphaF() * 100, 100.0 / 255, 100, 1, 2, QStringLiteral("%"));
        noteOpacity.apply = addField(QStringLiteral("底色不透明度"), noteOpacity.input);
    }

    QCheckBox* fillEnabled = nullptr;
    QCheckBox* applyFill = nullptr;
    StyleNumber fillOpacity;
    std::shared_ptr<QColor> draftFill;
    QColor initialFill;
    if (areaShape) {
        initialFill = areaShape->style.fillColor;
        auto* fillOptions = new QWidget(dialog);
        auto* fillForm = new QFormLayout(fillOptions);
        fillForm->setContentsMargins(0, 0, 0, 0);
        fillEnabled = new QCheckBox(QStringLiteral("启用填充"), fillOptions);
        fillEnabled->setChecked(initialFill.alpha() != 0);
        fillForm->addRow(fillEnabled);

        const auto fill = colorControl(initialFill);
        draftFill = fill.second;
        fillForm->addRow(QStringLiteral("颜色"), fill.first);
        const qreal fillValue = initialFill.alpha() > 0 ? initialFill.alphaF() * 100 : 25;
        fillOpacity = numberControl(fillValue, std::min(1.0, fillValue), 100, 1, 2, QStringLiteral("%"));
        fillForm->addRow(QStringLiteral("不透明度"), fillOpacity.input);
        fill.first->setEnabled(fillEnabled->isChecked());
        fillOpacity.input->setEnabled(fillEnabled->isChecked());
        connect(fillEnabled, &QCheckBox::toggled, fill.first, &QWidget::setEnabled);
        connect(fillEnabled, &QCheckBox::toggled, fillOpacity.input, &QWidget::setEnabled);
        applyFill = addField(mixed ? QStringLiteral("填充（矩形／椭圆）") : QStringLiteral("填充"), fillOptions);
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Cancel, dialog);
    buttons->button(QDialogButtonBox::Apply)->setText(QStringLiteral("应用"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    form->addRow(buttons);

    connect(dialog, &QDialog::finished, this, [=, this](int result) {
        if (m_objectStyleDialog.data() != dialog) return;
        m_objectStyleDialog.clear();
        if (result == QDialog::Accepted && page == m_pageIndex && m_tool == Tool::Select && m_editingEnabled
            && ids == m_selection && qFuzzyCompare(userUnit, m_pageUserUnit) && before == m_annotations) {
            const bool setColor = applyColor ? applyColor->isChecked() : draftColor->rgb() != initialColor.rgb();
            const bool setOpacity = opacity.changed();
            const bool setWidth = width.changed();
            const bool setSize = fontSize.changed();
            const QString selectedFamily = family ? family->currentFont().family() : QString();
            const bool setFamily = family && (applyFamily ? applyFamily->isChecked() : selectedFamily != initialFamily);
            const bool setFill = fillEnabled && (!applyFill || applyFill->isChecked());
            const auto editColor = [setColor, setOpacity, &draftColor, &opacity](QColor& color) {
                if (setColor && draftColor->rgb() != color.rgb()) {
                    QColor replacement = *draftColor;
                    replacement.setAlphaF(color.alphaF());
                    color = replacement;
                }
                if (setOpacity) color.setAlphaF(opacity.input->value() / 100);
            };
            auto candidate = before;
            QUuid focus;
            bool valid = true;
            visitSelectedAnnotations(candidate, ids, m_editTextMarkups, [&](auto& object) {
                if (object.locked) return;
                if (focus.isNull()) focus = object.id;
                editColor(primaryColor(object));
                using Object = std::decay_t<decltype(object)>;
                if constexpr (std::is_same_v<Object, InkStroke>) {
                    if (setWidth) object.widthPt = std::clamp(width.input->value() / userUnit,
                        MinInkStrokeWidthPt, MaxInkStrokeWidthPt);
                } else if constexpr (std::is_same_v<Object, ShapeAnnotation>) {
                    if (setWidth) object.style.widthPt = std::clamp(width.input->value() / userUnit,
                        MinInkStrokeWidthPt, MaxInkStrokeWidthPt);
                    if (setFill && isAreaShape(object.kind)) {
                        auto& fill = object.style.fillColor;
                        if ((applyFill || draftFill->rgb() != initialFill.rgb()) && draftFill->rgb() != fill.rgb()) {
                            QColor replacement = *draftFill;
                            replacement.setAlphaF(fill.alphaF());
                            fill = replacement;
                        }
                        if (!fillEnabled->isChecked()) fill.setAlpha(0);
                        else if (applyFill || fill.alpha() == 0 || fillOpacity.changed())
                            fill.setAlphaF(fillOpacity.input->value() / 100);
                    }
                    valid &= validShape(object);
                } else if constexpr (std::is_same_v<Object, TextBox>) {
                    if (bold && (!applyBold || applyBold->isChecked())) object.bold = bold->isChecked();
                    if (italic && (!applyItalic || applyItalic->isChecked())) object.italic = italic->isChecked();
                    if (object.isNote() && draftNoteFill) {
                        if (applyNoteFill ? applyNoteFill->isChecked() : draftNoteFill->rgb() != initialNoteFill.rgb()) {
                            const int alpha = object.noteFill.alpha();
                            object.noteFill = *draftNoteFill;
                            object.noteFill.setAlpha(alpha);
                        }
                        if (noteOpacity.changed())
                            object.noteFill.setAlpha(std::clamp(qRound(noteOpacity.input->value() * 255 / 100), 1, 255));
                    }
                    if (setFamily) object.fontFamily = selectedFamily;
                    if (setSize) object.fontSizePt = std::clamp(fontSize.input->value() / userUnit, 1.0, 1000.0);
                }
            });
            if (!valid) Q_EMIT activity(QStringLiteral("形状样式超出可编辑范围，未应用本次修改。"));
            else if (candidate != before) {
                m_annotations = std::move(candidate);
                commit(before, QStringLiteral("annotation-style"), focus, false, Tool::Select);
                return;
            }
        }
        updateSelectionActions();
        Q_EMIT operationFinished();
    });

    const QRectF frame = pdfToWidget().mapRect(selectionBounds());
    const QRectF visible = frame.intersected(QRectF(m_visibleCanvasRect));
    const QPoint anchor = m_objectStyleButton->isVisible() ? m_objectStyleButton->mapToGlobal(QPoint(0, m_objectStyleButton->height()))
        : mapToGlobal((visible.isEmpty() ? frame.center() : visible.center()).toPoint());
    QScreen* display = QGuiApplication::screenAt(anchor);
    if (!display) display = screen();
    dialog->adjustSize();
    if (display) {
        const QRect area = display->availableGeometry().adjusted(12, 34, -12, -12);
        const int maxX = std::max(area.x(), area.x() + area.width() - dialog->width());
        const int maxY = std::max(area.y(), area.y() + area.height() - dialog->height());
        dialog->move(std::clamp(anchor.x(), area.x(), maxX), std::clamp(anchor.y() + 8, area.y(), maxY));
    }
    m_objectStyleDialog = dialog;
    updateSelectionActions();
    dialog->open();
}

void InkCanvas::cancelObjectStyleEdit()
{
    if (m_objectStyleDialog) m_objectStyleDialog->reject();
}

QRectF InkCanvas::objectBounds(const QUuid& id) const
{
    for (const auto& stroke : m_annotations.strokes)
        if (stroke.id == id) return inkStrokeBounds(stroke);
    for (const auto& shape : m_annotations.shapes)
        if (shape.id == id) return shapeBounds(shape);
    for (const auto& text : m_annotations.textBoxes)
        if (text.id == id) return textBoxBounds(text);
    for (const auto& markup : m_annotations.textMarkups)
        if (markup.id == id) return textMarkupBounds(markup);
    return {};
}

QRectF InkCanvas::selectionBounds() const
{
    QRectF result;
    const auto include = [&](const auto& annotations, auto boundsOf) {
        for (const auto& object : annotations)
            if (m_selection.contains(object.id)) result = result.united(boundsOf(object));
    };
    include(m_annotations.strokes, inkStrokeBounds);
    include(m_annotations.shapes, shapeBounds);
    include(m_annotations.textBoxes, textBoxBounds);
    if (m_editTextMarkups) include(m_annotations.textMarkups, textMarkupBounds);
    return result;
}

QRectF InkCanvas::movableSelectionBounds(const PageAnnotations& annotations) const
{
    if (m_selection.isEmpty()) return {};
    QRectF result;
    for (const auto& stroke : annotations.strokes) {
        if (selectedForEdit(stroke)) result = result.united(inkStrokeBounds(stroke));
    }
    for (const auto& shape : annotations.shapes) {
        if (selectedForEdit(shape)) result = result.united(shapeBounds(shape));
    }
    for (const auto& text : annotations.textBoxes) {
        if (selectedForEdit(text)) result = result.united(textBoxBounds(text));
    }
    return result;
}

QUuid InkCanvas::firstMovableId() const
{
    for (const auto& stroke : m_annotations.strokes)
        if (selectedForEdit(stroke)) return stroke.id;
    for (const auto& shape : m_annotations.shapes)
        if (selectedForEdit(shape)) return shape.id;
    for (const auto& text : m_annotations.textBoxes)
        if (selectedForEdit(text)) return text.id;
    return {};
}

QRectF InkCanvas::selectionTransformFrame() const
{
    const bool hasPreview = !m_transformPreview.strokes.isEmpty() || !m_transformPreview.shapes.isEmpty()
        || !m_transformPreview.textBoxes.isEmpty();
    const QRectF bounds = movableSelectionBounds(hasPreview ? m_transformPreview : m_annotations);
    const QRectF frame = pdfToWidget().mapRect(bounds);
    // Keep group scaling handles outside a text box's own frame-resize corners.
    const qreal minimumPadding = selectedTextBoxForResize() ? 18 : 3;
    const qreal padX = std::max(minimumPadding, (40 - frame.width()) / 2);
    const qreal padY = std::max(minimumPadding, (40 - frame.height()) / 2);
    return frame.adjusted(-padX, -padY, padX, padY);
}

QPointF InkCanvas::selectionRotationHandle(const QRectF& frame) const
{
    constexpr qreal offset = 23;
    const QRect visible = m_visibleCanvasRect.intersected(rect());
    const qreal above = frame.top() - offset;
    return {frame.center().x(), above >= visible.top() + 8 ? above : frame.bottom() + offset};
}

bool InkCanvas::beginSelectionTransform(const QPointF& position, Source source)
{
    if (!hasTransformSelection()) return false;
    const QRectF frame = selectionTransformFrame();
    const qreal targetRadius = source == Source::Touch ? 15 : 9;
    const QRectF bounds = movableSelectionBounds(m_annotations);
    if (QLineF(position, selectionRotationHandle(frame)).length() <= targetRadius) {
        m_gesture = Gesture::RotateSelection;
        m_transformPivot = bounds.center();
    } else {
        const auto handles = rectCorners(frame);
        const auto hit = std::find_if(handles.begin(), handles.end(), [&position, targetRadius](const QPointF& point) {
            return QLineF(position, point).length() <= targetRadius;
        });
        if (hit == handles.end()) return false;
        const auto corners = rectCorners(pdfToWidget().mapRect(bounds));
        const size_t opposite = (size_t(hit - handles.begin()) + 2) % corners.size();
        m_gesture = Gesture::ScaleSelection;
        m_transformPivot = pdfPointAt(corners[opposite]);
    }

    m_transformStart = pdfPointAt(position) - m_transformPivot;
    m_beforeGesture = m_annotations;
    m_selectionBeforeGesture = m_selection;
    m_focusId = firstMovableId();
    return true;
}

void InkCanvas::updateSelectionTransform(const QPointF& position, Qt::KeyboardModifiers modifiers)
{
    const QPointF direction = pdfPointAt(position) - m_transformPivot;
    const qreal dot = QPointF::dotProduct(m_transformStart, direction);
    qreal scale = 1;
    qreal angle = 0;
    if (m_gesture == Gesture::ScaleSelection) {
        const qreal distanceSquared = QPointF::dotProduct(m_transformStart, m_transformStart);
        scale = distanceSquared > 0 ? dot / distanceSquared : 0;
    } else {
        const qreal cross = m_transformStart.x() * direction.y() - m_transformStart.y() * direction.x();
        angle = std::atan2(cross, dot);
        if (modifiers.testFlag(Qt::ShiftModifier)) {
            constexpr qreal step = std::numbers::pi_v<qreal> / 12;
            angle = std::round(angle / step) * step;
        }
    }

    m_transformRejected = !std::isfinite(scale) || scale <= 0 || !std::isfinite(angle);
    PageAnnotations candidate;
    const bool changed = std::abs(scale - 1) > 1e-9 || std::abs(angle) > 1e-9;
    if (changed && !m_transformRejected) {
        const qreal sine = std::sin(angle);
        const qreal cosine = std::cos(angle);
        const QRectF allowed = m_pageRect.adjusted(-1e-7, -1e-7, 1e-7, 1e-7);
        const auto mapPoint = [this, scale, sine, cosine](const QPointF& point) {
            const QPointF delta = (point - m_transformPivot) * scale;
            return m_transformPivot + QPointF(cosine * delta.x() - sine * delta.y(), sine * delta.x() + cosine * delta.y());
        };
        for (const auto& original : m_beforeGesture.strokes) {
            if (!selectedForEdit(original)) continue;
            InkStroke stroke = original;
            stroke.widthPt *= scale;
            if (stroke.widthPt < MinInkStrokeWidthPt || stroke.widthPt > MaxInkStrokeWidthPt) {
                m_transformRejected = true;
                break;
            }
            for (auto& point : stroke.points) {
                point.position = mapPoint(point.position);
                if (!std::isfinite(point.position.x()) || !std::isfinite(point.position.y()) ||
                    std::abs(point.position.x()) > MaxInkCoordinate || std::abs(point.position.y()) > MaxInkCoordinate) {
                    m_transformRejected = true;
                    break;
                }
            }
            if (m_transformRejected || !allowed.contains(inkStrokeBounds(stroke))) {
                m_transformRejected = true;
                break;
            }
            candidate.strokes.append(std::move(stroke));
        }
        for (const auto& original : m_beforeGesture.shapes) {
            if (m_transformRejected) break;
            if (!selectedForEdit(original)) continue;
            ShapeAnnotation shape = original;
            const QPointF center = shapeCenter(original);
            const QPointF newCenter = mapPoint(center);
            shape.start = newCenter + (original.start - center) * scale;
            shape.end = newCenter + (original.end - center) * scale;
            shape.rotationDegrees = std::remainder(original.rotationDegrees + angle * 180 / std::numbers::pi_v<qreal>, 360.0);
            shape.style.widthPt *= scale;
            if (!validShape(shape) || !allowed.contains(shapeBounds(shape))) {
                m_transformRejected = true;
                break;
            }
            candidate.shapes.append(std::move(shape));
        }
        for (const auto& original : m_beforeGesture.textBoxes) {
            if (m_transformRejected) break;
            if (!selectedForEdit(original)) continue;
            TextBox box = original;
            box.rect.setSize(original.rect.size() * scale);
            box.rect.moveCenter(mapPoint(original.rect.center()));
            box.fontSizePt *= scale;
            box.rotationDegrees = std::remainder(original.rotationDegrees + angle * 180 / std::numbers::pi_v<qreal>, 360.0);
            if (!validTextBoxGeometry(box) || !allowed.contains(textBoxBounds(box))) {
                m_transformRejected = true;
                break;
            }
            candidate.textBoxes.append(std::move(box));
        }
    }

    if (m_transformRejected) candidate = {};
    if (candidate == m_transformPreview) return;
    m_transformPreview = std::move(candidate);
    rebuildInkCache();
}

QUuid InkCanvas::textAt(const QPointF& point) const
{
    for (auto it = m_annotations.textBoxes.crbegin(); it != m_annotations.textBoxes.crend(); ++it)
        if (it->rect.contains(textBoxRotation(*it).inverted().map(point))) return it->id;
    return {};
}

QSet<QUuid> InkCanvas::objectsIn(const QRectF& rect) const
{
    QSet<QUuid> result;
    for (const auto& stroke : m_annotations.strokes) {
        const auto path = inkStrokeOutline(stroke);
        if (path.intersects(rect) || rect.contains(path.boundingRect())) result.insert(stroke.id);
    }
    for (const auto& shape : m_annotations.shapes) {
        if (rect.intersects(shapeBounds(shape)) && (shapeOutline(shape).intersects(rect) || shapeFill(shape).intersects(rect)))
            result.insert(shape.id);
    }
    for (const auto& text : m_annotations.textBoxes) {
        if (!rect.intersects(textBoxBounds(text))) continue;
        QPainterPath path;
        path.addRect(text.rect);
        if (textBoxRotation(text).map(path).intersects(rect)) result.insert(text.id);
    }
    if (m_editTextMarkups) {
        for (const auto& markup : m_annotations.textMarkups) {
            const auto path = textMarkupPath(markup);
            if (path.intersects(rect) || rect.contains(path.boundingRect())) result.insert(markup.id);
        }
    }
    return result;
}

QPainterPath InkCanvas::lassoPath() const
{
    QPainterPath path;
    if (m_lassoPoints.isEmpty()) return path;
    path.moveTo(m_lassoPoints.front());
    for (qsizetype index = 1; index < m_lassoPoints.size(); ++index)
        path.lineTo(m_lassoPoints[index]);
    if (m_gestureEnd != m_lassoPoints.back()) path.lineTo(m_gestureEnd);
    path.closeSubpath();
    return path;
}

std::optional<QSet<QUuid>> InkCanvas::objectsInLasso(const QPainterPath& region) const
{
    QSet<QUuid> result;
    const QRectF bounds = region.boundingRect();
    // Budget actual outline geometry for boundaries that overlap. Contained
    // objects can be selected from their bounds without testing every segment.
    qsizetype budget = 80'000'000 / region.elementCount();
    const auto touches = [&](const QPainterPath& outline) {
        if (outline.isEmpty() || !bounds.intersects(outline.boundingRect())) return false;
        budget -= outline.elementCount();
        return budget >= 0 && region.intersects(outline);
    };
    for (const auto& stroke : m_annotations.strokes) {
        const auto strokeBounds = inkStrokeBounds(stroke);
        if (!bounds.intersects(strokeBounds)) continue;
        if (region.contains(strokeBounds)) result.insert(stroke.id);
        else {
            if (stroke.points.size() > budget) return {};
            if (touches(inkStrokeOutline(stroke))) result.insert(stroke.id);
            if (budget < 0) return {};
        }
    }
    for (const auto& shape : m_annotations.shapes) {
        if (!bounds.intersects(shapeBounds(shape))) continue;
        if (touches(shapeOutline(shape)) || touches(shapeFill(shape))) result.insert(shape.id);
        if (budget < 0) return {};
    }
    for (const auto& text : m_annotations.textBoxes) {
        if (!bounds.intersects(textBoxBounds(text))) continue;
        QPainterPath outline;
        outline.addRect(text.rect);
        if (touches(textBoxRotation(text).map(outline))) result.insert(text.id);
        if (budget < 0) return {};
    }
    if (m_editTextMarkups) {
        for (const auto& markup : m_annotations.textMarkups) {
            if (!bounds.intersects(textMarkupBounds(markup))) continue;
            if (touches(textMarkupPath(markup))) result.insert(markup.id);
            if (budget < 0) return {};
        }
    }
    return result;
}

const TextBox* InkCanvas::selectedTextBoxForResize() const
{
    if (!m_editingEnabled || m_tool != Tool::Select || m_selection.size() != 1) return nullptr;
    for (const auto& text : m_annotations.textBoxes) {
        if (selectedForEdit(text)) return &text;
    }
    return nullptr;
}

int InkCanvas::textResizeCornerAt(const QPointF& point) const
{
    const auto* text = selectedTextBoxForResize();
    if (!text) return -1;
    const auto corners = rectCorners(text->rect);
    const QTransform transform = textBoxRotation(*text) * pdfToWidget();
    for (size_t index = 0; index < corners.size(); ++index)
        if (QLineF(point, transform.map(corners[index])).length() <= 9) return int(index);
    return -1;
}

void InkCanvas::pointerPress(const QPointF& position, const QPointF& global, qreal pressure,
                             Source source, Qt::KeyboardModifiers modifiers, bool tailEraser, bool forcePan)
{
    const bool closingEditor = m_editor != nullptr;
    if (m_editor) finishTextEdit(false);
    if (m_gesture != Gesture::None) return;
    m_hoverPosition = position;
    m_source = source;
    m_tailEraser = tailEraser;
    m_previousPanGlobal = global;
    m_middleButtonDown = source == Source::Mouse && forcePan;
    if (m_temporaryPan) {
        m_gesture = Gesture::Pan;
        m_linkPressGlobal.reset();
        updateCursor();
        updateSelectionActions();
        return;
    }
    if (m_middleButtonDown && m_options.middleLasso && m_editingEnabled && insidePaper(position)) {
        // Do not switch tools until the gesture succeeds. A cancelled
        // temporary lasso leaves the original tool and selection untouched.
        setFocus(Qt::MouseFocusReason);
        m_beforeGesture = m_annotations;
        m_selectionBeforeGesture = m_selection;
        m_middleLassoActive = true;
        m_extendLasso = modifiers.testFlag(Qt::ShiftModifier);
        m_gestureStart = m_gestureEnd = clampedPdfPoint(position);
        m_lassoPoints = {m_gestureStart};
        m_gesture = Gesture::Marquee;
        updateSelectionActions();
        update();
        return;
    }
    const bool followsTool = source == Source::Pen || m_touchAndMouseAnnotate;
    const bool extendLasso = m_tool == Tool::Select && m_selectionShape == SelectionShape::Lasso &&
        modifiers.testFlag(Qt::ShiftModifier);
    const bool canTapLink = !forcePan && !tailEraser && !closingEditor && !m_textReviewActive &&
        (source == Source::Pen || !m_externalPenContact) && modifiers == Qt::NoModifier && insidePaper(position);
    if (m_tool == Tool::TextSelect && !forcePan && !tailEraser && (followsTool || !m_textReviewActive)) {
        setFocus(Qt::MouseFocusReason);
        const bool hasGlyph = beginTextSelection(position);
        if (canTapLink) m_linkPressGlobal = global;
        // An image can be a link even when there are no selectable glyphs.
        if (hasGlyph || canTapLink) m_gesture = Gesture::TextSelection;
        else resetGesture();
        return;
    }
    if (forcePan || (!followsTool && m_tool != Tool::Select) || (!tailEraser && m_tool == Tool::Pan) || !m_editingEnabled) {
        m_gesture = Gesture::Pan;
        if (canTapLink) m_linkPressGlobal = global;
        updateCursor();
        updateSelectionActions();
        return;
    }
    if (followsTool && !tailEraser && !extendLasso && beginSelectionTransform(position, source)) {
        setFocus(Qt::MouseFocusReason);
        updateCursor();
        updateSelectionActions();
        update();
        return;
    }
    if (!insidePaper(position)) { m_source = Source::None; return; }
    setFocus(Qt::MouseFocusReason);
    m_beforeGesture = m_annotations;
    m_selectionBeforeGesture = m_selection;
    m_gestureStart = m_gestureEnd = clampedPdfPoint(position);
    m_focusId = {};
    if (tailEraser || m_tool == Tool::ObjectEraser) {
        m_gesture = Gesture::Erase;
        m_activeEraseMode = m_eraseMode;
        m_activeEraserRadiusPt = m_eraserRadiusPt;
        m_previousErasePoint = m_gestureStart;
        eraseBetween(m_gestureStart, m_gestureStart);
    } else if (m_tool == Tool::Pen || m_tool == Tool::Highlighter) {
        m_gesture = Gesture::Ink;
        const bool highlighting = m_tool == Tool::Highlighter;
        m_inkPressureEnabled = !highlighting && m_pressureEnabled;
        m_inkSensitivity = m_pressureSensitivity;
        m_strokeSmoothing = m_options.inkSmoothing;
        m_immediateStroke = m_options.immediateInk;
        m_pendingStroke = {};
        if (highlighting) {
            m_pendingStroke.kind = InkStrokeKind::Highlighter;
            m_pendingStroke.color = m_highlighterColor;
            m_pendingStroke.widthPt = m_highlighterWidthPt / m_pageUserUnit;
        } else {
            m_pendingStroke.color = m_penColor;
            m_pendingStroke.color.setAlphaF(m_penColor.alphaF() * m_penOpacity);
            m_pendingStroke.widthPt = m_penWidthPt / m_pageUserUnit;
        }
        m_focusId = m_pendingStroke.id;
        addPoint(position, pressure);
    } else if (const auto kind = shapeKind(m_tool)) {
        m_gesture = Gesture::Shape;
        auto& shape = m_pendingShape.emplace();
        shape.kind = *kind;
        shape.start = shape.end = m_gestureStart;
        shape.style = m_shapeStyle;
        shape.style.widthPt /= m_pageUserUnit;
        if (!isAreaShape(*kind)) shape.style.fillColor = Qt::transparent;
        m_focusId = shape.id;
    } else if (m_tool == Tool::Select) {
        m_resizeCorner = followsTool ? textResizeCornerAt(position) : -1;
        const bool lasso = m_selectionShape == SelectionShape::Lasso;
        m_extendLasso = extendLasso;
        const auto* text = selectedTextBoxForResize();
        const bool onSelection = text ? text->rect.contains(textBoxRotation(*text).inverted().map(m_gestureStart))
            : movableSelectionBounds(m_annotations).contains(m_gestureStart);
        if (m_resizeCorner >= 0 && !m_extendLasso) {
            m_gesture = Gesture::TextResize;
            m_focusId = *m_selection.cbegin();
        } else if (onSelection && !m_extendLasso) {
            m_gesture = Gesture::Move;
            m_focusId = firstMovableId();
        } else {
            m_gesture = Gesture::Marquee;
            if (lasso) m_lassoPoints.append(m_gestureStart);
            else clearSelection();
        }
    } else if (m_tool == Tool::TextBox || m_tool == Tool::Note) {
        const QUuid hit = textAt(m_gestureStart);
        if (!hit.isNull()) {
            resetGesture();
            beginTextEdit(hit);
            return;
        }
        m_gesture = Gesture::TextFrame;
    }
    updateCursor();
    updateSelectionActions();
    update();
}

bool InkCanvas::beginTextSelection(const QPointF& position)
{
    Q_EMIT textSelectionStarted();
    clearSelection();
    if (!insidePaper(position)) return false;
    if (!m_textPage) {
        Q_EMIT textPageRequested(m_pageIndex);
        Q_EMIT activity(QStringLiteral("正在读取本页文字。读取后即可拖动选择。"));
        return false;
    }
    if (!m_textPage->error.isEmpty()) {
        Q_EMIT activity(m_textPage->error);
        return false;
    }
    if (m_textPage->glyphs.isEmpty()) {
        Q_EMIT activity(QStringLiteral("本页没有可选中的 PDF 正文。"));
        return false;
    }
    const qreal tolerance = std::min(10 / m_zoom, qreal(16)) / m_pageUserUnit;
    const int glyph = m_textPage->hitTest(pdfPointAt(position), tolerance);
    if (glyph < 0) return false;
    m_textDragStart = position;
    m_textFirstGlyph = glyph;
    update();
    return true;
}

void InkCanvas::updateTextSelection(const QPointF& position)
{
    if (m_textFirstGlyph < 0) return;
    m_textDragEnd = position;
    // A click clears the previous selection. Dragging within one glyph still
    // selects it, which also handles PDF ligatures kept as one glyph cluster.
    if (m_textLastGlyph < 0 && QLineF(m_textDragStart, position).length() < 3)
        return;
    const int glyph = m_textPage->hitTest(clampedPdfPoint(position), std::numeric_limits<qreal>::infinity());
    if (glyph < 0 || glyph == m_textLastGlyph)
        return;
    m_textLastGlyph = glyph;
    m_textPreview = m_textPage->select(m_textFirstGlyph, glyph);
}

void InkCanvas::addPoint(const QPointF& position, qreal pressure)
{
    if (m_pendingStroke.points.size() >= MaximumStrokePoints) return;
    const qreal samplePressure = m_pendingStroke.kind == InkStrokeKind::Highlighter
        ? qreal(0.6) : std::clamp(pressure, qreal(0), qreal(1));
    m_lastMeasuredPoint = {clampedPdfPoint(position), samplePressure};
    InkPoint point = m_lastMeasuredPoint;
    if (!m_pendingStroke.points.isEmpty()) {
        const auto& previous = m_pendingStroke.points.back();
        // Causal low-pass filter in page coordinates. Leave measured
        // pressure untouched and restore the measured endpoint at commit.
        if (m_strokeSmoothing > 0) {
            const qreal weight = 1.0 - 0.82 * m_strokeSmoothing / 100.0;
            point.position = previous.position + (point.position - previous.position) * weight;
        }
        if (QLineF(previous.position, point.position).length() < 0.20 / m_pageUserUnit &&
            std::abs(previous.pressure - point.pressure) < 0.025) return;
    }
    m_pendingStroke.points.append(point);
}

void InkCanvas::updateShapeDraft(const QPointF& position, Qt::KeyboardModifiers modifiers)
{
    auto& shape = *m_pendingShape;
    QPointF delta = clampedPdfPoint(position) - shape.start;
    if (modifiers.testFlag(Qt::ShiftModifier)) {
        if (isAreaShape(shape.kind)) {
            const qreal side = std::max(std::abs(delta.x()), std::abs(delta.y()));
            const qreal xSign = delta.x() == 0 ? m_pageRect.center().x() - shape.start.x() : delta.x();
            const qreal ySign = delta.y() == 0 ? m_pageRect.center().y() - shape.start.y() : delta.y();
            delta = QPointF(std::copysign(side, xSign), std::copysign(side, ySign));
        } else {
            constexpr qreal step = std::numbers::pi_v<qreal> / 4;
            const qreal angle = std::round(std::atan2(delta.y(), delta.x()) / step) * step;
            const qreal length = std::hypot(delta.x(), delta.y());
            // Snap exact axes, avoiding a rounding residue that can trim a
            // horizontal or vertical gesture that begins on the crop edge.
            const qreal x = std::cos(angle);
            const qreal y = std::sin(angle);
            delta = length * QPointF(std::abs(x) < 1e-9 ? 0 : x, std::abs(y) < 1e-9 ? 0 : y);
        }
        const auto fraction = [](qreal start, qreal distance, qreal minimum, qreal maximum) {
            if (distance > 0) return (maximum - start) / distance;
            if (distance < 0) return (minimum - start) / distance;
            return qreal(1);
        };
        const qreal horizontal = fraction(shape.start.x(), delta.x(), m_pageRect.left(), m_pageRect.right());
        const qreal vertical = fraction(shape.start.y(), delta.y(), m_pageRect.top(), m_pageRect.bottom());
        delta *= std::clamp(std::min(horizontal, vertical), qreal(0), qreal(1));
    }
    shape.end = shape.start + delta;
}

void InkCanvas::pointerMove(const QPointF& position, const QPointF& global, qreal pressure, Qt::KeyboardModifiers modifiers)
{
    m_hoverPosition = position;
    if (m_linkPressGlobal && (modifiers != Qt::NoModifier ||
        QLineF(*m_linkPressGlobal, global).length() >= QApplication::startDragDistance()))
        m_linkPressGlobal.reset();
    if (m_gesture == Gesture::Pan) {
        // Wait out the click jitter, then pan by the full distance since press.
        if (m_linkPressGlobal) return;
        Q_EMIT panRequested(global - m_previousPanGlobal);
        m_previousPanGlobal = global;
    } else if (m_gesture == Gesture::Ink) {
        addPoint(position, pressure);
        if (m_pendingStroke.points.size() >= MaximumStrokePoints) {
            finishActiveOperation();
            Q_EMIT activity(QStringLiteral("单笔采样已到上限，已保留笔迹；请抬笔后继续。"));
        }
    } else if (m_gesture == Gesture::Shape) {
        updateShapeDraft(position, modifiers);
    } else if (m_gesture == Gesture::Erase) {
        const QPointF next = clampedPdfPoint(position);
        eraseBetween(m_previousErasePoint, next);
        m_previousErasePoint = next;
    } else if (m_gesture == Gesture::TextSelection) {
        updateTextSelection(position);
    } else if (m_gesture == Gesture::ScaleSelection || m_gesture == Gesture::RotateSelection) {
        updateSelectionTransform(position, modifiers);
    } else if (m_gesture == Gesture::Move) {
        const QRectF bounds = movableSelectionBounds(m_beforeGesture);
        QPointF delta = clampedPdfPoint(position) - m_gestureStart;
        const qreal minX = std::min(qreal(0), m_pageRect.left() - bounds.left());
        const qreal maxX = std::max(qreal(0), m_pageRect.right() - bounds.right());
        const qreal minY = std::min(qreal(0), m_pageRect.top() - bounds.top());
        const qreal maxY = std::max(qreal(0), m_pageRect.bottom() - bounds.bottom());
        delta.setX(std::clamp(delta.x(), minX, maxX));
        delta.setY(std::clamp(delta.y(), minY, maxY));
        m_annotations = m_beforeGesture;
        for (auto& stroke : m_annotations.strokes)
            if (selectedForEdit(stroke)) for (auto& point : stroke.points) point.position += delta;
        for (auto& shape : m_annotations.shapes) {
            if (!selectedForEdit(shape)) continue;
            shape.start += delta;
            shape.end += delta;
            if (!validShape(shape)) {
                m_annotations = m_beforeGesture;
                rebuildInkCache();
                return;
            }
        }
        for (auto& text : m_annotations.textBoxes) {
            if (!selectedForEdit(text)) continue;
            text.rect.translate(delta);
            if (!validTextBoxGeometry(text)) {
                m_annotations = m_beforeGesture;
                break;
            }
        }
        rebuildInkCache();
    } else if (m_gesture == Gesture::TextResize) {
        m_annotations = m_beforeGesture;
        for (auto& text : m_annotations.textBoxes) {
            if (text.id != m_focusId || text.locked) continue;
            const auto corners = rectCorners(text.rect);
            const auto corner = size_t(m_resizeCorner);
            const QTransform rotation = textBoxRotation(text);
            const QTransform inverse = rotation.inverted();
            const QPointF delta = inverse.map(clampedPdfPoint(position)) - inverse.map(m_gestureStart);
            if (delta.isNull()) break;
            TextBox candidate = text;
            candidate.rect = QRectF(corners[(corner + 2) % corners.size()], corners[corner] + delta).normalized();
            // Resizing changes the rotation center, so preserve the opposite corner in page coordinates.
            candidate.rect.moveCenter(rotation.map(candidate.rect.center()));
            const QRectF allowed = m_pageRect.adjusted(-1e-7, -1e-7, 1e-7, 1e-7);
            if (candidate.rect.width() >= 8 / m_pageUserUnit && candidate.rect.height() >= 8 / m_pageUserUnit
                && validTextBoxGeometry(candidate) && allowed.contains(textBoxBounds(candidate)))
                text.rect = candidate.rect;
            break;
        }
        rebuildInkCache();
    } else if (m_gesture == Gesture::Marquee || m_gesture == Gesture::TextFrame) {
        m_gestureEnd = clampedPdfPoint(position);
        if (m_gesture == Gesture::Marquee && (m_middleLassoActive || m_selectionShape == SelectionShape::Lasso) &&
            m_lassoPoints.size() <= MaximumLassoPoints &&
            QLineF(m_lassoPoints.back(), m_gestureEnd).length() >= 2 / (m_zoom * m_pageUserUnit))
            m_lassoPoints.append(m_gestureEnd);
    }
    if (m_gesture == Gesture::Ink && m_immediateStroke) repaint();
    else update();
}

void InkCanvas::eraseBetween(const QPointF& from, const QPointF& to)
{
    const qreal radius = m_activeEraserRadiusPt / m_pageUserUnit;
    const bool whole = m_activeEraseMode == EraseMode::WholeStroke;
    QVector<InkStroke> strokes;
    for (const auto& stroke : m_annotations.strokes) {
        if (stroke.locked) {
            strokes.append(stroke);
        } else if (whole) {
            if (!strokeHit(stroke, from, to, radius)) strokes.append(stroke);
        } else {
            strokes.append(erasePartial(stroke, from, to, radius));
        }
        if (strokes.size() > 100000) {
            Q_EMIT activity(QStringLiteral("笔迹数量达到当前上限，这一步擦除未应用。"));
            return;
        }
    }
    m_annotations.strokes = std::move(strokes);
    if (whole) {
        m_annotations.textBoxes.removeIf([&](const TextBox& text) {
            if (text.locked) return false;
            const QTransform inverse = textBoxRotation(text).inverted();
            return rectHit(text.rect, inverse.map(from), inverse.map(to), radius);
        });
    }
    const bool eraseShapes = whole && !m_annotations.shapes.isEmpty();
    const bool eraseMarkups = m_editTextMarkups && !m_annotations.textMarkups.isEmpty();
    if (eraseShapes || eraseMarkups) {
        const auto area = eraserArea(from, to, radius);
        const auto bounds = area.boundingRect();
        if (eraseShapes) {
            m_annotations.shapes.removeIf([&](const ShapeAnnotation& shape) {
                return !shape.locked && bounds.intersects(shapeBounds(shape))
                    && (area.intersects(shapeOutline(shape)) || area.intersects(shapeFill(shape)));
            });
        }
        if (eraseMarkups) {
            m_annotations.textMarkups.removeIf([&](const TextMarkup& markup) {
                return !markup.locked && bounds.intersects(textMarkupBounds(markup)) && area.intersects(textMarkupPath(markup));
            });
        }
    }
    rebuildInkCache();
}

void InkCanvas::resetGesture()
{
    m_gesture = Gesture::None;
    m_linkPressGlobal.reset();
    m_source = Source::None;
    m_tailEraser = false;
    m_resizeCorner = -1;
    m_extendLasso = false;
    m_middleLassoActive = false;
    m_middleButtonDown = false;
    m_lassoPoints.clear();
    m_pendingStroke = {};
    m_pendingShape.reset();
    m_transformPreview = {};
    m_transformRejected = false;
    m_beforeGesture = {};
    m_selectionBeforeGesture.clear();
    m_textFirstGlyph = -1;
    m_textLastGlyph = -1;
    m_textPreview = {};
    updateCursor();
    updateSelectionActions();
}

void InkCanvas::commit(const PageAnnotations& before, const QString& reason, const QUuid& focusId,
                        bool normalCompletion, Tool completedTool)
{
    const PageAnnotations after = m_annotations;
    if (before != after) {
        QSet<QUuid> valid;
        for (const auto& stroke : after.strokes) valid.insert(stroke.id);
        for (const auto& shape : after.shapes) valid.insert(shape.id);
        for (const auto& text : after.textBoxes) valid.insert(text.id);
        if (m_editTextMarkups)
            for (const auto& markup : after.textMarkups) valid.insert(markup.id);
        const auto oldSelection = m_selection;
        m_selection.intersect(valid);
        if (oldSelection != m_selection) Q_EMIT selectionChanged();
        rebuildInkCache();
        Q_EMIT annotationsCommitted(m_pageIndex, before, after, reason, focusId);
        if (normalCompletion) Q_EMIT normalToolCompleted(completedTool, reason);
    }
    updateSelectionActions();
    Q_EMIT operationFinished();
    update();
}

void InkCanvas::pointerRelease(const QPointF& position, const QPointF& global, qreal pressure,
                               Qt::KeyboardModifiers modifiers)
{
    if (m_gesture == Gesture::Ink) addPoint(position, pressure);
    else if (m_gesture != Gesture::None)
        pointerMove(position, global, pressure, modifiers);
    const bool linkTap = m_linkPressGlobal.has_value() && m_textLastGlyph < 0 && insidePaper(position);
    const QPointF pdfPoint = linkTap ? pdfPointAt(position) : QPointF();
    finishActiveOperation(FinishReason::NormalRelease);
    if (linkTap) Q_EMIT linkMenuRequested(m_pageIndex, pdfPoint, global.toPoint());
}

void InkCanvas::finishGesture()
{
    m_touchSelectionAction = nullptr;
    cancelObjectStyleEdit();
    finishActiveOperation(FinishReason::ForcedCommit);
}

void InkCanvas::finishSelectionTransform(FinishReason reason)
{
    const auto before = m_beforeGesture;
    const auto focus = m_focusId;
    const bool scaling = m_gesture == Gesture::ScaleSelection;
    const bool hadPreview = !m_transformPreview.textBoxes.isEmpty() || !m_transformPreview.shapes.isEmpty()
        || !m_transformPreview.strokes.isEmpty();
    const bool normalRelease = reason == FinishReason::NormalRelease;
    const bool rejected = m_transformRejected;
    const bool changed = normalRelease && !rejected && hadPreview;
    if (changed) {
        qsizetype index = 0;
        for (auto& stroke : m_annotations.strokes) {
            if (selectedForEdit(stroke)) stroke = std::move(m_transformPreview.strokes[index++]);
        }
        index = 0;
        for (auto& shape : m_annotations.shapes) {
            if (selectedForEdit(shape)) shape = std::move(m_transformPreview.shapes[index++]);
        }
        index = 0;
        for (auto& text : m_annotations.textBoxes) {
            if (selectedForEdit(text)) text = std::move(m_transformPreview.textBoxes[index++]);
        }
    }
    resetGesture();
    if (changed) {
        const QString action = scaling ? QStringLiteral("annotation-scale") : QStringLiteral("annotation-rotate");
        commit(before, action, focus, false, Tool::Select);
        return;
    }
    if (hadPreview) rebuildInkCache();
    if (normalRelease && rejected) Q_EMIT activity(QStringLiteral("变换超出页面边界或可编辑范围，未应用。"));
    Q_EMIT operationFinished();
    update();
}

void InkCanvas::finishActiveOperation(FinishReason finishReason)
{
    if (m_editor) { finishTextEdit(false); return; }
    if (m_gesture == Gesture::None) return;
    const Gesture gesture = m_gesture;
    if (gesture == Gesture::ScaleSelection || gesture == Gesture::RotateSelection) {
        finishSelectionTransform(finishReason);
        return;
    }
    if (gesture == Gesture::TextSelection) {
        auto selected = std::move(m_textPreview);
        const auto releasedAt = m_textDragEnd;
        resetGesture();
        if (finishReason == FinishReason::NormalRelease && !selected.text.isEmpty())
            Q_EMIT textSelectionFinished(m_pageIndex, selected, releasedAt);
        Q_EMIT operationFinished();
        update();
        return;
    }
    const auto before = m_beforeGesture;
    const QUuid focusId = m_focusId;
    const Tool completedTool = m_tool;
    const bool completed = finishReason == FinishReason::NormalRelease && !m_tailEraser;
    const bool highlighting = gesture == Gesture::Ink && m_pendingStroke.kind == InkStrokeKind::Highlighter;
    const QRectF frame = QRectF(m_gestureStart, m_gestureEnd).normalized();
    if (gesture == Gesture::Ink && !m_pendingStroke.points.isEmpty()) {
        auto& points = m_pendingStroke.points;
        if (m_strokeSmoothing > 0 && points.back().position != m_lastMeasuredPoint.position) {
            if (points.size() < MaximumStrokePoints) points.append(m_lastMeasuredPoint);
            else points.back() = m_lastMeasuredPoint;
        }
        m_annotations.strokes.append(m_pendingStroke);
    }
    bool shapeCreated = false;
    bool activateSelection = false;
    if (gesture == Gesture::Shape && completed && m_pendingShape) {
        const QLineF drag(widgetPointForPdf(m_pendingShape->start), widgetPointForPdf(m_pendingShape->end));
        if (drag.length() >= 3) {
            shapeCreated = validShape(*m_pendingShape);
            if (shapeCreated) m_annotations.shapes.append(std::move(*m_pendingShape));
            else Q_EMIT activity(QStringLiteral("形状尺寸或线宽超出当前页可编辑范围。"));
        }
    }
    if (gesture == Gesture::Marquee && finishReason == FinishReason::NormalRelease) {
        const qreal slop = 3 / (m_zoom * m_pageUserUnit);
        const QRectF tapArea(m_gestureStart - QPointF(slop, slop), QSizeF(slop * 2, slop * 2));
        std::optional<QSet<QUuid>> selected;
        if (!m_middleLassoActive && m_selectionShape == SelectionShape::Rectangle) {
            selected = objectsIn(frame.isEmpty() ? tapArea : frame);
        } else if (m_lassoPoints.size() <= MaximumLassoPoints) {
            const auto region = lassoPath();
            const auto extent = region.boundingRect();
            if (m_middleLassoActive && (extent.width() < slop || extent.height() < slop))
                selected = m_selectionBeforeGesture;
            else if (extent.width() < slop && extent.height() < slop) selected = objectsIn(tapArea);
            else if (extent.width() >= slop && extent.height() >= slop) {
                selected = objectsInLasso(region);
                activateSelection = m_middleLassoActive && selected.has_value();
            }
            else selected = m_selectionBeforeGesture;
        }
        if (!selected) {
            Q_EMIT activity(QStringLiteral("套索选区过于复杂，已保留原选区。请缩小范围后再试。"));
        } else {
            if (m_extendLasso) selected->unite(m_selectionBeforeGesture);
            m_selection = std::move(*selected);
            Q_EMIT selectionChanged();
            if (hasSelectedTextMarkup()) {
                const bool mixed = !movableSelectionBounds(m_annotations).isEmpty();
                Q_EMIT activity(mixed ? QStringLiteral("拖动可移动未锁定的笔迹、形状和文字框。正文标记留在原文字上。")
                    : QStringLiteral("正文标记固定在原文字上。未锁定的标记可修改样式或删除。"));
            }
        }
    }
    resetGesture();
    if (activateSelection) Q_EMIT middleLassoCompleted();
    if (gesture == Gesture::TextFrame && finishReason == FinishReason::NormalRelease &&
        frame.width() >= 8 / m_pageUserUnit && frame.height() >= 8 / m_pageUserUnit) {
        beginTextEdit({}, frame);
        return;
    }
    if (gesture == Gesture::Ink) {
        commit(before, highlighting ? QStringLiteral("highlighter") : QStringLiteral("ink"),
            focusId, completed, highlighting ? Tool::Highlighter : Tool::Pen);
    } else if (shapeCreated) commit(before, QStringLiteral("shape"), focusId, true, completedTool);
    else if (gesture == Gesture::Erase) commit(before, QStringLiteral("erase"), {}, completed, Tool::ObjectEraser);
    else if (gesture == Gesture::Move) commit(before, QStringLiteral("move"), focusId, false, Tool::Select);
    else if (gesture == Gesture::TextResize) commit(before, QStringLiteral("text-resize"), focusId, false, Tool::Select);
    else { Q_EMIT operationFinished(); update(); }
}

void InkCanvas::cancelActiveOperation()
{
    m_touchSelectionAction = nullptr;
    if (m_objectStyleDialog) { cancelObjectStyleEdit(); return; }
    if (m_editor) { finishTextEdit(true); return; }
    if (m_gesture == Gesture::None) return;
    if (m_gesture == Gesture::ScaleSelection || m_gesture == Gesture::RotateSelection) {
        finishSelectionTransform(FinishReason::ForcedCommit);
        return;
    }
    if (m_gesture == Gesture::TextSelection) {
        resetGesture();
        update();
        Q_EMIT operationFinished();
        return;
    }
    if (m_gesture != Gesture::Pan) {
        m_annotations = m_beforeGesture;
        m_selection = m_selectionBeforeGesture;
    }
    resetGesture();
    rebuildInkCache();
    Q_EMIT selectionChanged();
    Q_EMIT operationFinished();
}

void InkCanvas::cancelTouchOperation()
{
    if (m_source == Source::Touch) cancelActiveOperation();
    m_touchSelectionAction = nullptr;
    m_touchActive = false;
    m_previousTouchCount = 0;
    m_touchNavigationOnly = false;
    Q_EMIT operationFinished();
}

void InkCanvas::setExternalPenContact(bool down)
{
    if (m_externalPenContact == down) return;
    m_externalPenContact = down;
    if (down) {
        m_suppressedTouch = true;
        if (m_source == Source::Touch || m_touchActive) cancelTouchOperation();
    }
    updateSelectionActions();
}

void InkCanvas::beginTextEdit(const QUuid& id, const QRectF& newRect)
{
    if (!m_editingEnabled || m_background.isNull() || m_editor) return;
    TextBox text;
    const bool existing = !id.isNull();
    bool found = false;
    if (existing) {
        for (const auto& item : m_annotations.textBoxes)
            if (item.id == id) { text = item; found = true; break; }
        if (!found) return;
        if (text.locked) {
            Q_EMIT activity(QStringLiteral("批注已锁定，解锁后可编辑。"));
            return;
        }
    } else {
        text.rect = newRect;
        const bool note = m_tool == Tool::Note;
        text.fontFamily = note ? m_noteStyle.family : m_textFamily;
        text.fontSizePt = (note ? m_noteStyle.sizePt : m_textSizePt) / m_pageUserUnit;
        text.color = note ? m_noteStyle.foreground : m_textColor;
        text.bold = note ? m_noteStyle.bold : m_textBold;
        text.italic = note ? m_noteStyle.italic : m_textItalic;
        if (note) text.noteFill = m_noteStyle.background;
    }
    m_beforeTextEdit = m_annotations;
    m_editTextId = existing ? id : QUuid();
    m_editTextRect = text.rect;
    m_editingRotatedText = text.rotationDegrees != 0;
    m_editor = new QPlainTextEdit(this);
    m_editor->setAcceptDrops(false);
    m_editor->setTabChangesFocus(false);
    m_editor->setPlainText(text.text);
    m_editor->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_editor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_editor->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_editor->setStyleSheet(QStringLiteral("QPlainTextEdit{background:%1;color:%2;border:1px solid #2674d9;padding:0;}")
        .arg(text.isNote() ? text.noteFill.name() : QStringLiteral("white"), text.color.name()));
    m_editor->setAccessibleName(text.isNote() ? QStringLiteral("编辑便笺") : QStringLiteral("编辑文字框"));
    m_editor->setProperty("noteFill", QVariant::fromValue(text.noteFill));
    m_editor->setProperty("textPadding", text.padding());
    m_editor->setProperty("textBold", text.bold);
    m_editor->setProperty("textItalic", text.italic);
    m_editor->installEventFilter(this);
    m_editor->setProperty("newTextId", QVariant::fromValue(text.id));
    m_editor->setProperty("textFamily", text.fontFamily);
    m_editor->setProperty("textSizePt", text.fontSizePt);
    m_editor->setProperty("textColor", QVariant::fromValue(text.color));
    const auto lastValidText = std::make_shared<QString>(text.text);
    connect(m_editor, &QPlainTextEdit::textChanged, m_editor, [this, editor = m_editor, lastValidText] {
        const QString candidate = editor->toPlainText();
        if (candidate.size() <= 100000) {
            *lastValidText = candidate;
            return;
        }
        const QSignalBlocker blocker(editor);
        const int position = std::min(editor->textCursor().position(), int(lastValidText->size()));
        editor->setPlainText(*lastValidText);
        auto cursor = editor->textCursor();
        cursor.setPosition(position);
        editor->setTextCursor(cursor);
        Q_EMIT activity(QStringLiteral("文字框最多 100000 个字符，超出的本次输入未应用。"));
    });
    positionEditor();
    m_editor->show();
    m_editor->setFocus(Qt::OtherFocusReason);
    rebuildInkCache();
    Q_EMIT textEditingChanged(true);
}

void InkCanvas::positionEditor()
{
    if (!m_editor) return;
    QRectF mapped = pdfToWidget().mapRect(m_editTextRect);
    if (m_editingRotatedText) {
        // Native text input and IME stay upright while the PDF box retains its rotation.
        const QRectF visible = m_visibleCanvasRect.intersected(rect());
        if (visible.isValid()) {
            const QSizeF size = mapped.size().expandedTo(QSizeF(180, 76)).boundedTo(visible.size());
            const QPointF center = mapped.center();
            const qreal x = std::clamp(center.x() - size.width() / 2, visible.left(),
                std::max(visible.left(), visible.right() - size.width()));
            const qreal y = std::clamp(center.y() - size.height() / 2, visible.top(),
                std::max(visible.top(), visible.bottom() - size.height()));
            mapped = QRectF(QPointF(x, y), size);
        }
    }
    m_editor->setGeometry(mapped.toAlignedRect());
    QFont font(m_editor->property("textFamily").toString());
    font.setPixelSize(std::max(1, qRound(m_editor->property("textSizePt").toDouble() * m_pageUserUnit * m_zoom)));
    if (m_editor->property("textBold").toBool()) font.setBold(true);
    if (m_editor->property("textItalic").toBool()) font.setItalic(true);
    m_editor->setFont(font);
    m_editor->document()->setDocumentMargin(m_editor->property("textPadding").toDouble() * m_pageUserUnit * m_zoom);
    m_editor->setTabStopDistance(QFontMetricsF(font).horizontalAdvance(QChar(' ')) * 8);
}

void InkCanvas::finishTextEdit(bool cancel)
{
    if (!m_editor || m_textFinishing) return;
    m_textFinishing = true;
    auto* editor = m_editor;
    if (cancel) QGuiApplication::inputMethod()->reset();
    else QGuiApplication::inputMethod()->commit();
    const QString plain = editor->toPlainText();
    const QColor noteFill = editor->property("noteFill").value<QColor>();
    const bool note = noteFill.isValid();
    const bool existing = !m_editTextId.isNull();
    const auto before = m_beforeTextEdit;
    QUuid focusId = m_editTextId;
    const bool empty = plain.trimmed().isEmpty();
    if (!cancel) {
        if (existing && empty) {
            for (qsizetype index = m_annotations.textBoxes.size(); index > 0; --index)
                if (m_annotations.textBoxes[index - 1].id == m_editTextId && !m_annotations.textBoxes[index - 1].locked)
                    m_annotations.textBoxes.removeAt(index - 1);
        } else if (existing) {
            for (auto& text : m_annotations.textBoxes)
                if (text.id == m_editTextId && !text.locked) { text.text = plain; break; }
        } else if (!empty) {
            TextBox text;
            text.id = editor->property("newTextId").toUuid();
            text.rect = m_editTextRect;
            text.text = plain;
            text.fontFamily = editor->property("textFamily").toString();
            text.fontSizePt = editor->property("textSizePt").toDouble();
            text.color = editor->property("textColor").value<QColor>();
            text.noteFill = noteFill;
            text.bold = editor->property("textBold").toBool();
            text.italic = editor->property("textItalic").toBool();
            focusId = text.id;
            m_annotations.textBoxes.append(std::move(text));
        }
    }
    m_editor = nullptr;
    m_editTextId = {};
    m_editingRotatedText = false;
    m_beforeTextEdit = {};
    editor->removeEventFilter(this);
    editor->hide();
    editor->deleteLater();
    m_textFinishing = false;
    rebuildInkCache();
    Q_EMIT textEditingChanged(false);
    if (!cancel && (existing || !empty)) {
        const QString reason = note
            ? (existing ? QStringLiteral("note-edit") : QStringLiteral("note-create"))
            : (existing ? QStringLiteral("text-edit") : QStringLiteral("text-create"));
        commit(before, reason, focusId, !existing, note ? Tool::Note : Tool::TextBox);
        if (existing && empty) Q_EMIT activity(note ? QStringLiteral("空便笺已移除，可撤销。")
                                                  : QStringLiteral("空文字框已移除，可撤销。"));
    } else
        Q_EMIT operationFinished();
}

void InkCanvas::updateCursor()
{
    if (m_gesture == Gesture::Pan)
        setCursor(Qt::ClosedHandCursor);
    else if (m_temporaryPan)
        setCursor(Qt::OpenHandCursor);
    else if (m_gesture == Gesture::ScaleSelection || m_gesture == Gesture::RotateSelection)
        setCursor(Qt::SizeAllCursor);
    else if (m_tool == Tool::TextSelect && !m_hoverEraser)
        setCursor(Qt::IBeamCursor);
    else
        setCursor(m_tool == Tool::Pan || !m_editingEnabled ? Qt::OpenHandCursor : Qt::CrossCursor);
}

void InkCanvas::tabletEvent(QTabletEvent* event)
{
    event->accept();
    const bool eraser = event->pointingDevice()->pointerType() == QPointingDevice::PointerType::Eraser;
    const bool hasPressure = event->pointingDevice()->capabilities().testFlag(QInputDevice::Capability::Pressure);
    const qreal pressure = effectivePressure(event->pressure(), hasPressure);
    m_hoverPosition = event->position();
    m_hoverEraser = eraser;
    if (event->type() == QEvent::TabletPress) {
        if (m_source == Source::Touch) cancelActiveOperation();
        m_tabletActive = true;
        Q_EMIT penContactChanged(true);
        m_touchActive = false;
        m_previousTouchCount = 0;
        m_touchNavigationOnly = false;
        if (event->button() == Qt::LeftButton || eraser)
            pointerPress(event->position(), event->globalPosition(), pressure, Source::Pen, event->modifiers(), eraser);
    } else if (event->type() == QEvent::TabletMove) {
        if (m_source == Source::Pen) pointerMove(event->position(), event->globalPosition(), pressure, event->modifiers());
    } else if (event->type() == QEvent::TabletRelease) {
        if (m_source == Source::Pen) {
            const qreal last = m_gesture == Gesture::Ink && !m_pendingStroke.points.isEmpty()
                ? m_pendingStroke.points.back().pressure : pressure;
            pointerRelease(event->position(), event->globalPosition(), last, event->modifiers());
        }
        m_tabletActive = false;
        Q_EMIT penContactChanged(false);
        Q_EMIT operationFinished();
    }
    update();
}

void InkCanvas::mousePressEvent(QMouseEvent* event)
{
    event->accept();
    if (m_tabletActive || m_touchActive || event->source() != Qt::MouseEventNotSynthesized) return;
    m_hoverEraser = false;
    if (event->buttons() != event->button()) {
        m_linkPressGlobal.reset();
        return;
    }
    if (event->button() == Qt::MiddleButton || event->button() == Qt::LeftButton)
        pointerPress(event->position(), event->globalPosition(), 0.6, Source::Mouse, event->modifiers(), false,
                     event->button() == Qt::MiddleButton);
}

void InkCanvas::mouseMoveEvent(QMouseEvent* event)
{
    event->accept();
    if (m_tabletActive || m_touchActive || event->source() != Qt::MouseEventNotSynthesized) return;
    m_hoverEraser = false;
    if (m_source == Source::Mouse) pointerMove(event->position(), event->globalPosition(), 0.6, event->modifiers());
    else { m_hoverPosition = event->position(); update(); }
}

void InkCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    event->accept();
    if (!m_tabletActive && !m_touchActive && event->source() == Qt::MouseEventNotSynthesized &&
        m_source == Source::Mouse && event->button() == (m_middleButtonDown ? Qt::MiddleButton : Qt::LeftButton))
        pointerRelease(event->position(), event->globalPosition(), 0.6, event->modifiers());
}

void InkCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!m_temporaryPan && event->button() == Qt::LeftButton && m_touchAndMouseAnnotate && m_editingEnabled &&
        !m_tabletActive && !m_touchActive && event->source() == Qt::MouseEventNotSynthesized &&
        (m_tool == Tool::Select || m_tool == Tool::TextBox || m_tool == Tool::Note)) {
        finishActiveOperation();
        const auto id = textAt(pdfPointAt(event->position()));
        if (!id.isNull()) { beginTextEdit(id); event->accept(); return; }
    }
    mousePressEvent(event);
}

void InkCanvas::contextMenuEvent(QContextMenuEvent* event)
{
    const bool keyboard = event->reason() == QContextMenuEvent::Keyboard;
    if (hasActiveGesture() || hasPointerContact() || m_externalPenContact) {
        event->ignore();
        return;
    }
    if (hasEditableSelection() && (keyboard || (m_touchAndMouseAnnotate &&
        pdfToWidget().mapRect(selectionBounds()).adjusted(-4, -4, 4, 4).contains(event->pos())))) {
        event->accept();
        beginObjectStyleEdit();
        return;
    }
    if (event->reason() == QContextMenuEvent::Mouse && insidePaper(event->pos())) {
        event->accept();
        Q_EMIT linkMenuRequested(m_pageIndex, pdfPointAt(event->pos()), event->globalPos());
        return;
    }
    event->ignore();
}

void InkCanvas::wheelEvent(QWheelEvent* event)
{
    if (hasActiveGesture()) {
        m_linkPressGlobal.reset();
        event->accept();
        return;
    }
    // Let the owning viewport handle both the paper and the space between
    // pages with the same wheel settings, scale factor and anchor.
    event->ignore();
}

bool InkCanvas::event(QEvent* event)
{
    if (event->type() == QEvent::TouchBegin || event->type() == QEvent::TouchUpdate ||
        event->type() == QEvent::TouchEnd || event->type() == QEvent::TouchCancel) {
        auto* touch = static_cast<QTouchEvent*>(event);
        event->accept();
        if (event->type() == QEvent::TouchBegin && !m_externalPenContact && !m_tabletActive)
            m_suppressedTouch = false;
        if (m_externalPenContact || m_tabletActive || m_suppressedTouch) {
            m_touchSelectionAction = nullptr;
            m_suppressedTouch = event->type() != QEvent::TouchEnd && event->type() != QEvent::TouchCancel;
            if (!m_suppressedTouch) {
                m_touchActive = false;
                m_previousTouchCount = 0;
                Q_EMIT operationFinished();
            }
            return true;
        }
        if (event->type() == QEvent::TouchCancel) {
            cancelTouchOperation();
            return true;
        }
        if (m_tabletActive || m_source == Source::Pen) return true;
        QVector<QPointF> globals;
        QPointF released;
        QPointF releasedGlobal;
        for (const auto& point : touch->points()) {
            released = point.position();
            releasedGlobal = point.globalPosition();
            if (point.state() != QEventPoint::State::Released) globals.append(point.globalPosition());
            if (globals.size() == 2) break;
        }
        if (event->type() == QEvent::TouchEnd || globals.isEmpty()) {
            auto* action = std::exchange(m_touchSelectionAction, nullptr);
            const bool tap = action && touch->points().size() == 1 && action == selectionActionAt(released)
                && QLineF(m_touchSelectionStart, releasedGlobal).length() <= QApplication::startDragDistance();
            if (m_source == Source::Touch) pointerRelease(released, releasedGlobal, 0.6, touch->modifiers());
            m_touchActive = false;
            m_previousTouchCount = 0;
            m_touchNavigationOnly = false;
            if (tap) action->click();
            Q_EMIT operationFinished();
            return true;
        }
        const QPointF center = globals.size() == 2 ? (globals[0] + globals[1]) / 2 : globals[0];
        const qreal distance = globals.size() == 2 ? QLineF(globals[0], globals[1]).length() : 0;
        if (globals.size() >= 2) {
            m_touchSelectionAction = nullptr;
            if (m_source == Source::Touch) cancelActiveOperation();
            m_touchNavigationOnly = true;
            if (m_touchActive && m_previousTouchCount == 2) {
                Q_EMIT panRequested(center - m_previousTouchGlobal);
                if (m_previousTouchDistance > 10 && distance > 10)
                    Q_EMIT zoomRequested(distance / m_previousTouchDistance, mapFromGlobal(center));
            }
        } else if (!m_touchActive || m_previousTouchCount != 1) {
            const QPointF local = mapFromGlobal(center);
            if (event->type() == QEvent::TouchBegin && !hasActiveGesture()) {
                // Let the canvas own the touch stream so adding a second finger still pinches.
                m_touchSelectionAction = selectionActionAt(local);
                m_touchSelectionStart = center;
            }
            if (!m_touchSelectionAction) pointerPress(local, center, 0.6, Source::Touch, touch->modifiers(), false, m_touchNavigationOnly);
        } else if (m_touchSelectionAction) {
            if (QLineF(m_touchSelectionStart, center).length() > QApplication::startDragDistance()) {
                m_touchSelectionAction = nullptr;
                m_touchNavigationOnly = true;
                pointerPress(mapFromGlobal(center), center, 0.6, Source::Touch, touch->modifiers(), false, true);
            }
        } else if (m_source == Source::Touch) {
            pointerMove(mapFromGlobal(center), center, 0.6, touch->modifiers());
        }
        m_touchActive = true;
        m_previousTouchGlobal = center;
        m_previousTouchCount = int(globals.size());
        m_previousTouchDistance = distance;
        return true;
    }
    if (event->type() == QEvent::WindowDeactivate) {
        m_touchSelectionAction = nullptr;
        if (!m_editor) finishActiveOperation();
        m_tabletActive = false;
        m_touchActive = false;
        Q_EMIT penContactChanged(false);
        Q_EMIT operationFinished();
    } else if (event->type() == QEvent::UngrabMouse) {
        m_touchSelectionAction = nullptr;
        if (m_gesture != Gesture::None) cancelActiveOperation();
        m_tabletActive = false;
        m_touchActive = false;
        Q_EMIT penContactChanged(false);
        Q_EMIT operationFinished();
    }
    return QWidget::event(event);
}

bool InkCanvas::eventFilter(QObject* watched, QEvent* event)
{
    if (!m_editor || m_textFinishing) return QWidget::eventFilter(watched, event);
    auto* widget = qobject_cast<QWidget*>(watched);
    const bool inEditor = widget && (widget == m_editor || m_editor->isAncestorOf(widget));
    if (inEditor && (event->type() == QEvent::TouchBegin || event->type() == QEvent::TouchUpdate ||
                     event->type() == QEvent::TouchEnd || event->type() == QEvent::TouchCancel)) {
        if (event->type() == QEvent::TouchBegin && !m_externalPenContact && !m_tabletActive)
            m_suppressedTouch = false;
        if (m_externalPenContact || m_tabletActive || m_suppressedTouch) {
            m_suppressedTouch = event->type() != QEvent::TouchEnd && event->type() != QEvent::TouchCancel;
            event->accept();
            return true;
        }
    }
    if (inEditor && event->type() == QEvent::Wheel) {
        auto* wheel = static_cast<QWheelEvent*>(event);
        if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
            // Do not change the document scale or the editor's font while typing.
            event->accept();
            return true;
        }
    }
    if (inEditor && (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride)) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape ||
            ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && key->modifiers().testFlag(Qt::ControlModifier))) {
            event->accept();
            if (event->type() == QEvent::KeyPress) finishTextEdit(key->key() == Qt::Key_Escape);
            return true;
        }
    }
    if (widget && !inEditor && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TabletPress ||
        (event->type() == QEvent::TouchBegin && !m_externalPenContact && !m_tabletActive))) finishTextEdit(false);
    return QWidget::eventFilter(watched, event);
}

void InkCanvas::focusOutEvent(QFocusEvent* event)
{
    // Transferring focus into our own text editor is part of the same operation.
    if (!m_editor) finishActiveOperation();
    QWidget::focusOutEvent(event);
}

void InkCanvas::deleteSelection()
{
    if (m_tool != Tool::Select || !m_editingEnabled || m_selection.isEmpty() || hasActiveGesture()) return;
    const auto before = m_annotations;
    const auto selected = [this](const auto& annotation) { return selectedForEdit(annotation); };
    m_annotations.strokes.removeIf(selected);
    m_annotations.shapes.removeIf(selected);
    m_annotations.textBoxes.removeIf(selected);
    if (m_editTextMarkups) m_annotations.textMarkups.removeIf(selected);
    commit(before, QStringLiteral("delete"), {}, false, Tool::Select);
}

void InkCanvas::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Shift && m_gesture == Gesture::Shape) {
        updateShapeDraft(m_hoverPosition, event->modifiers() | Qt::ShiftModifier);
        update();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void InkCanvas::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Shift && m_gesture == Gesture::Shape) {
        auto modifiers = event->modifiers();
        modifiers.setFlag(Qt::ShiftModifier, false);
        updateShapeDraft(m_hoverPosition, modifiers);
        update();
        event->accept();
        return;
    }
    QWidget::keyReleaseEvent(event);
}

} // namespace propernotes
