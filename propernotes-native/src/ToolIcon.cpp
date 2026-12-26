// SPDX-License-Identifier: GPL-3.0-only
#include "ToolIcon.h"
#include <QCache>
#include <QFile>
#include <QFontMetrics>
#include <QHash>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QSvgRenderer>
#include <QToolButton>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <utility>

namespace propernotes {
namespace {
// The source SVGs retain the Lucide / Feather notices in licenses/lucide.txt.
// Keep vector geometry until Qt requests a size and screen pixel ratio.
class SvgIconEngine final : public QIconEngine {
public:
    SvgIconEngine(QByteArray source,QColor foreground,QColor disabled,QString name,
                  QByteArray overlay={})
        : m_source(std::move(source)),m_overlaySource(std::move(overlay)),m_foreground(foreground),
          m_disabledColor(disabled),m_name(std::move(name))
    {
        auto colored=[](QByteArray source,const QColor& color,const char* width) {
            source.replace("currentColor",color.name(QColor::HexRgb).toUtf8());
            source.replace("stroke-width=\"2\"",QByteArray("stroke-width=\"")+width+"\"");
            return source;
        };
        m_normal.load(colored(m_source,m_foreground,"1.75"));
        m_disabled.load(colored(m_source,m_disabledColor,"1.75"));
        if(!m_overlaySource.isEmpty()){
            m_overlay.load(colored(m_overlaySource,m_foreground,"2.8"));
            m_overlayDisabled.load(colored(m_overlaySource,m_disabledColor,"2.8"));
        }
    }
    QIconEngine* clone() const override {return new SvgIconEngine(m_source,m_foreground,m_disabledColor,m_name,m_overlaySource);}
    QString key() const override {return QStringLiteral("ProperNotesLucideSvg");}
    QString iconName() override {return m_name;}
    bool isNull() override {return !m_normal.isValid();}
    QSize actualSize(const QSize& size,QIcon::Mode,QIcon::State) override {return size;}
    void paint(QPainter* painter,const QRect& rect,QIcon::Mode mode,QIcon::State) override
    {
        const qreal edge=std::min(rect.width(),rect.height());
        const QRectF target(rect.x()+(rect.width()-edge)/2,rect.y()+(rect.height()-edge)/2,edge,edge);
        painter->save();painter->setRenderHint(QPainter::Antialiasing);
        if(m_overlay.isValid()){
            // A toolbar outline plus a pin distinguishes this from tool lock.
            const QRectF badge(target.x()+edge*.4,target.y()+edge*.38,edge*.6,edge*.62);
            QPainterPath base,cutout;base.addRect(target);cutout.addRoundedRect(badge.adjusted(-1,-1,0,0),edge*.08,edge*.08);
            painter->save();painter->setClipPath(base.subtracted(cutout),Qt::IntersectClip);
            (mode==QIcon::Disabled?m_disabled:m_normal).render(painter,target);painter->restore();
            (mode==QIcon::Disabled?m_overlayDisabled:m_overlay).render(painter,badge);
        }else (mode==QIcon::Disabled?m_disabled:m_normal).render(painter,target);
        painter->restore();
    }
    QPixmap pixmap(const QSize& size,QIcon::Mode mode,QIcon::State state) override {return scaledPixmap(size,mode,state,1);}
    QPixmap scaledPixmap(const QSize& size,QIcon::Mode mode,QIcon::State state,qreal scale) override
    {
        if(size.isEmpty()||!std::isfinite(scale)||scale<=0)return {};
        const QSize pixels(std::max(1,qCeil(size.width()*scale)),std::max(1,qCeil(size.height()*scale)));
        QPixmap result(pixels);result.fill(Qt::transparent);result.setDevicePixelRatio(scale);
        QPainter painter(&result);paint(&painter,QRect(QPoint(),size),mode,state);return result;
    }
private:
    QByteArray m_source,m_overlaySource;
    QColor m_foreground,m_disabledColor;
    QString m_name;
    QSvgRenderer m_normal,m_disabled,m_overlay,m_overlayDisabled;
};
QString assetName(const QString& name)
{
    static const QHash<QString,QString> aliases{
        {"fullscreen","maximize"},{"restore","minimize"},{"pages","files"},{"overview","layout-grid"},
        {"annotations","list"},{"grip","grip-horizontal"},{"back","arrow-left"},{"forward","arrow-right"},
        {"undo","undo-2"},{"redo","redo-2"},{"zoom-in","plus"},{"open","folder-open"},{"select","scan"},
        {"pen","pen-line"},{"textbox","type"},{"textselect","text-cursor"},{"arrow","move-up-right"},
        {"line","slash"},{"rectangle","square"},{"ellipse","circle"},{"squiggly","waves-horizontal"},
        {"strike","strikethrough"},{"highlight","scan-text"},
        {"pin-toolbar","panel-right"},{"unpin-toolbar","panel-right"}
    };
    return aliases.value(name,name);
}
QByteArray sourceSvg(const QString& asset)
{
    // Small window controls share the icon engine's view box and stroke metrics.
    if (asset == QStringLiteral("panel-close"))
        return QByteArrayLiteral(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M5 5l14 14m0-14L5 19"/></svg>)svg");
    if (asset == QStringLiteral("panel-float"))
        return QByteArrayLiteral(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="7" width="13" height="13" rx="2"/><path d="M8 4h10a2 2 0 0 1 2 2v10"/></svg>)svg");
    if (asset == QStringLiteral("annotation-note")) {
        // ProperNotes margin note, drawn on the same grid as the other rail icons.
        return QByteArrayLiteral(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M6 4h12a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-6l-5 4v-4H6a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2Z"/><path d="M8 8h8m-8 4h5"/></svg>)svg");
    }
    if(asset==QStringLiteral("lasso")){
        // ProperNotes glyph. Use the same view box, stroke and theme as its toolbar neighbors.
        return QByteArrayLiteral(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
<path stroke-dasharray="2 3" d="M18 17c-3 2-8 2.6-11.7.6-3.7-2-4.3-5.5-1.9-8.5 2.3-3 7.5-4.5 11.7-3.4 4.6 1.2 6.2 4.8 4.5 8.1-.6 1.2-1.5 2.3-2.6 3.2Z"/>
<path d="M18 17c-.9 1.2-.7 3 1 4"/>
</svg>)svg");
    }
    QFile file(QStringLiteral(":/propernotes/icons/lucide/%1.svg").arg(asset));
    return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};
}
QString favoriteSymbol(const FavoriteTool& favorite)
{
    if(favorite.markupKind){
        switch(*favorite.markupKind){
        case TextMarkupKind::Highlight:return QStringLiteral("highlight");
        case TextMarkupKind::Underline:return QStringLiteral("underline");
        case TextMarkupKind::StrikeOut:return QStringLiteral("strike");
        case TextMarkupKind::Squiggly:return QStringLiteral("squiggly");
        }
    }
    switch(favorite.tool){
    case InkCanvas::Tool::Pen:return QStringLiteral("pen");
    case InkCanvas::Tool::Highlighter:return QStringLiteral("highlighter");
    case InkCanvas::Tool::ObjectEraser:return QStringLiteral("eraser");
    case InkCanvas::Tool::TextBox:return QStringLiteral("textbox");
    case InkCanvas::Tool::Note:return QStringLiteral("annotation-note");
    case InkCanvas::Tool::TextSelect:return QStringLiteral("textselect");
    case InkCanvas::Tool::Pan:return QStringLiteral("hand");
    case InkCanvas::Tool::Select:return favorite.lassoSelection?QStringLiteral("lasso"):QStringLiteral("select");
    case InkCanvas::Tool::Line:return QStringLiteral("line");
    case InkCanvas::Tool::Arrow:return QStringLiteral("arrow");
    case InkCanvas::Tool::Rectangle:return QStringLiteral("rectangle");
    case InkCanvas::Tool::Ellipse:return QStringLiteral("ellipse");
    }
    return QStringLiteral("pen");
}
}
QIcon uiIcon(const QString& name,const QPalette& palette,const QColor& color)
{
    static QCache<QString,QIcon> cache(256);
    const auto asset=assetName(name);
    const QColor ink=color.isValid()?color:palette.color(QPalette::ButtonText);
    const QColor disabled=palette.color(QPalette::Disabled,QPalette::ButtonText);
    const QString key=name+QLatin1Char('/')+ink.name(QColor::HexArgb)+QLatin1Char('/')+disabled.name(QColor::HexArgb);
    if(const auto* icon=cache.object(key))return *icon;
    const auto source=sourceSvg(asset);if(source.isEmpty())return {};
    const auto overlay=name=="pin-toolbar"?sourceSvg(QStringLiteral("pin")):
        name=="unpin-toolbar"?sourceSvg(QStringLiteral("pin-off")):QByteArray{};
    QIcon icon(new SvgIconEngine(source,ink,disabled,name,overlay));cache.insert(key,new QIcon(icon));return icon;
}
QIcon favoriteIcon(const FavoriteTool& favorite,const QPalette& palette)
{
    QColor color=favorite.color;
    if(const auto shape=InkCanvas::shapeKind(favorite.tool))color=favorite.tools.shapeToolPreference(*shape).style.strokeColor;
    if(favorite.tool==InkCanvas::Tool::ObjectEraser||favorite.tool==InkCanvas::Tool::Pan||favorite.tool==InkCanvas::Tool::Select
       ||(favorite.tool==InkCanvas::Tool::TextSelect&&!favorite.markupKind))color=palette.color(QPalette::ButtonText);
    color.setAlpha(255);return uiIcon(favoriteSymbol(favorite),palette,color);
}
void configureReaderIconButton(QToolButton* button)
{
    button->setProperty("readerIcon",true);
    button->setFixedSize(ReaderButtonSize,ReaderButtonSize);
    button->setIconSize(QSize(ReaderGlyphSize,ReaderGlyphSize));
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    // Text-toolbar padding must never shrink an icon's content rectangle.
    button->setStyleSheet(QStringLiteral("QToolButton{padding:0;margin:0;border:1px solid transparent;border-radius:7px;}"
        "QToolButton:hover{background:palette(highlight);}QToolButton:checked{background:palette(highlight);border-color:palette(mid);}"
        "QToolButton::menu-indicator{width:0;height:0;}"));
}
namespace {
class FavoriteButton final : public QToolButton {
public:
    FavoriteButton(const FavoriteTool& favorite, QWidget* parent) : QToolButton(parent)
    {
        configureReaderIconButton(this);
        setAutoRaise(true);
        setIcon(favoriteIcon(favorite, palette()));
        if (favorite.markupKind) return;
        if (const auto shape = InkCanvas::shapeKind(favorite.tool))
            m_badge = QString::number(favorite.tools.shapeToolPreference(*shape).style.widthPt, 'g', 3);
        else if (favorite.tool == InkCanvas::Tool::TextBox)
            m_badge = QString::number(favorite.tools.textSizePt, 'g', 3);
        else if (favorite.tool == InkCanvas::Tool::Note)
            m_badge = QString::number(favorite.tools.note.sizePt, 'g', 3);
        else if (favorite.tool == InkCanvas::Tool::ObjectEraser)
            m_badge = QString::number(favorite.tools.eraserRadiusPt, 'g', 3);
        else if (favorite.tool == InkCanvas::Tool::Pen || favorite.tool == InkCanvas::Tool::Highlighter)
            m_badge = QString::number(favorite.widthPt, 'g', 3);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QStyleOptionToolButton option;
        initStyleOption(&option);
        QStylePainter painter(this);
        const QIcon glyph = option.icon;
        option.icon = {};
        painter.drawComplexControl(QStyle::CC_ToolButton, option);

        // Reserve the same header band for every tool so their symbols align.
        // Paint both elements at their destination size on the current screen.
        const qreal scale = iconSize().width() / qreal(ReaderGlyphSize);
        auto badgeFont = font();
        badgeFont.setPointSizeF(std::max(qreal(6.75), 8.25 * scale));
        badgeFont.setBold(false);
        painter.setFont(badgeFont);
        const QFontMetrics metrics(badgeFont, this);
        const int badgeHeight = metrics.height() + 2;
        const int edge = std::max(1, std::min({iconSize().width(), width() - 2, height() - badgeHeight - 2}));
        const QRect glyphArea((width() - edge) / 2, badgeHeight + (height() - badgeHeight - edge) / 2, edge, edge);
        glyph.paint(&painter, glyphArea, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled,
                    isChecked() ? QIcon::On : QIcon::Off);
        if (m_badge.isEmpty()) return;
        const int padding = std::max(2, qRound(3 * scale));
        const int badgeWidth = std::min(width() - 2, metrics.horizontalAdvance(m_badge) + 2 * padding);
        const QRectF badge(width() - badgeWidth - 1, 1, badgeWidth, badgeHeight);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(palette().color(QPalette::Mid));
        painter.setBrush(palette().color(QPalette::Window));
        painter.drawRoundedRect(badge.adjusted(0.5, 0.5, -0.5, -0.5), 4 * scale, 4 * scale);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(badge, Qt::AlignCenter, m_badge);
    }
private:
    QString m_badge;
};
}

QToolButton* createFavoriteButton(const FavoriteTool& favorite, QWidget* parent)
{
    return new FavoriteButton(favorite, parent);
}
}
