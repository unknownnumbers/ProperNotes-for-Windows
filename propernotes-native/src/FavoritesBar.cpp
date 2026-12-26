// SPDX-License-Identifier: GPL-3.0-only
#include "FavoritesBar.h"
#include "ToolIcon.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QList>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QPointer>
#include <QPair>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QSpinBox>
#include <QTabletEvent>
#include <QToolButton>
#include <QTouchEvent>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <utility>

namespace propernotes {
namespace {
constexpr int MoveHandle=0, TopHandle=1, BottomHandle=2;
constexpr int CrossStartHandle=3, CrossEndHandle=4;
bool crossHandle(int kind) { return kind == CrossStartHandle || kind == CrossEndHandle; }
constexpr int ResizeEdgeHeight=10;
constexpr int DockSnapDistance=24;

bool isHorizontalDock(const QString& side)
{
    return side==QStringLiteral("top")||side==QStringLiteral("bottom");
}

QString tooltip(const QString& text) {return QStringLiteral("<qt>")+text.toHtmlEscaped().replace(QLatin1Char('\n'),QStringLiteral("<br>"))+QStringLiteral("</qt>");}
bool sameRecipe(const FavoriteTool& a,const FavoriteTool& b)
{
    auto left=a,right=b;left.id=right.id=QUuid();left.name=right.name=QStringLiteral("工具");
    return favoriteToolsJson({left})==favoriteToolsJson({right});
}

class GeometryHandle final : public QToolButton {
public:
    using Gesture=std::function<void(int,const QPointF&)>;
    GeometryHandle(Gesture gesture,std::function<void(int,bool)> key,QWidget* parent)
        :QToolButton(parent),m_gesture(std::move(gesture)),m_key(std::move(key))
    {setAttribute(Qt::WA_AcceptTouchEvents);setAutoRaise(true);}
    void cancelContact(){m_mouse=m_touch=m_tablet=false;setDown(false);if(QWidget::mouseGrabber()==this)releaseMouse();}
protected:
    bool event(QEvent* event) override {
        if(event->type()==QEvent::TouchBegin||event->type()==QEvent::TouchUpdate||event->type()==QEvent::TouchEnd||event->type()==QEvent::TouchCancel){
            auto* touch=static_cast<QTouchEvent*>(event);
            if(event->type()==QEvent::TouchBegin){if(!isEnabled()||m_mouse||m_tablet||touch->points().isEmpty())return false;m_touch=true;setDown(true);m_last=touch->points().first().globalPosition();m_gesture(0,m_last);}
            else if(m_touch){if(!touch->points().isEmpty())m_last=touch->points().first().globalPosition();if(event->type()==QEvent::TouchUpdate)m_gesture(1,m_last);else{m_touch=false;setDown(false);m_gesture(event->type()==QEvent::TouchCancel?3:2,m_last);}}
            event->accept();return true;
        }
        if(event->type()==QEvent::UngrabMouse&&m_mouse){m_mouse=false;setDown(false);m_gesture(3,m_last);}
        if(event->type()==QEvent::Hide&&(m_mouse||m_touch||m_tablet)){m_mouse=m_touch=m_tablet=false;setDown(false);m_gesture(3,m_last);}
        return QToolButton::event(event);
    }
    void mousePressEvent(QMouseEvent* e) override {if(e->button()!=Qt::LeftButton||m_touch||m_tablet){e->ignore();return;}m_mouse=true;m_last=e->globalPosition();setDown(true);grabMouse();m_gesture(0,m_last);e->accept();}
    void mouseMoveEvent(QMouseEvent* e) override {if(!m_mouse){QToolButton::mouseMoveEvent(e);return;}m_last=e->globalPosition();m_gesture(1,m_last);e->accept();}
    void mouseReleaseEvent(QMouseEvent* e) override {if(!m_mouse||e->button()!=Qt::LeftButton){e->ignore();return;}m_mouse=false;m_last=e->globalPosition();setDown(false);releaseMouse();m_gesture(2,m_last);e->accept();}
    void tabletEvent(QTabletEvent* e) override {
        if(e->type()==QEvent::TabletPress&&isEnabled()&&!m_mouse&&!m_touch){m_tablet=true;m_last=e->globalPosition();m_gesture(0,m_last);setDown(true);}
        else if(e->type()==QEvent::TabletMove&&m_tablet){m_last=e->globalPosition();m_gesture(1,m_last);}
        else if(e->type()==QEvent::TabletRelease&&m_tablet){m_tablet=false;m_last=e->globalPosition();setDown(false);m_gesture(2,m_last);}
        else{e->ignore();return;}e->accept();
    }
    void keyPressEvent(QKeyEvent* e) override {
        if(e->key()==Qt::Key_Escape){m_gesture(3,m_last);m_mouse=m_touch=m_tablet=false;setDown(false);if(QWidget::mouseGrabber()==this)releaseMouse();e->accept();}
        else if(e->key()==Qt::Key_Up||e->key()==Qt::Key_Down||e->key()==Qt::Key_Left||e->key()==Qt::Key_Right){m_key(e->key(),e->modifiers().testFlag(Qt::ShiftModifier));e->accept();}
        else QToolButton::keyPressEvent(e);
    }
private:
    Gesture m_gesture;std::function<void(int,bool)> m_key;QPointF m_last;bool m_mouse=false,m_touch=false,m_tablet=false;
};

// The dialog owns an isolated draft. Saving uses the host's normal protected
// preference transaction. Merely browsing choices never changes the tool.
class FavoriteEditor final : public QDialog {
public:
    enum Outcome {Cancelled=0,SavePreset=1,UseTool=2,Manage=3};
    FavoriteEditor(const FavoriteTool& initial,bool library,bool writable,bool usable,QWidget* parent)
        :QDialog(parent),m_original(initial),m_color(initial.color),m_library(library)
    {
        setWindowTitle(library?QStringLiteral("工具与选项"):QStringLiteral("收藏工具选项"));
        setMinimumWidth(360);auto* box=new QVBoxLayout(this);m_form=new QFormLayout;m_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        m_name=new QLineEdit(initial.name);m_name->setMaxLength(80);m_form->addRow(QStringLiteral("预设名称"),m_name);
        m_kind=new QComboBox;
        for(auto kind:{InkCanvas::Tool::Pen,InkCanvas::Tool::Highlighter,InkCanvas::Tool::ObjectEraser,InkCanvas::Tool::TextBox,InkCanvas::Tool::Note,InkCanvas::Tool::TextSelect})m_kind->addItem(favoriteToolName(kind),int(kind));
        m_kind->addItem(uiIcon(QStringLiteral("select"),palette()),favoriteToolName(InkCanvas::Tool::Select),int(InkCanvas::Tool::Select));
        m_kind->addItem(uiIcon(QStringLiteral("lasso"),palette()),QStringLiteral("套索圈选"),LassoChoice);
        m_kind->addItem(favoriteToolName(InkCanvas::Tool::Pan),int(InkCanvas::Tool::Pan));
        for(auto kind:ShapeTools)m_kind->addItem(favoriteToolName(kind),int(kind));
        for(auto kind:{TextMarkupKind::Highlight,TextMarkupKind::Underline,TextMarkupKind::Squiggly,TextMarkupKind::StrikeOut})m_kind->addItem(textMarkupKindName(kind),MarkupOffset+int(kind));
        const int initialChoice=initial.markupKind?MarkupOffset+int(*initial.markupKind):
            initial.lassoSelection?LassoChoice:int(initial.tool);
        m_kind->setCurrentIndex(m_kind->findData(initialChoice));
        if(m_kind->currentIndex()<0)m_kind->setCurrentIndex(0);
        m_kind->setEnabled(library);m_form->addRow(QStringLiteral("工具"),m_kind);
        m_colorButton=new QPushButton(QStringLiteral("选择颜色…"));m_form->addRow(QStringLiteral("颜色"),m_colorButton);
        m_width=new QDoubleSpinBox;m_width->setSuffix(QStringLiteral(" pt"));m_width->setSingleStep(0.5);m_form->addRow(QStringLiteral("粗细"),m_width);
        m_opacity=new QDoubleSpinBox;m_opacity->setSuffix(QStringLiteral("%"));m_form->addRow(QStringLiteral("不透明度"),m_opacity);
        m_fillButton=new QPushButton(QStringLiteral("选择颜色…"));m_form->addRow(QStringLiteral("填充颜色"),m_fillButton);
        m_fillOpacity=new QSpinBox;m_fillOpacity->setRange(0,100);m_fillOpacity->setSuffix(QStringLiteral("%"));m_fillOpacity->setSpecialValueText(QStringLiteral("无填充"));m_form->addRow(QStringLiteral("填充不透明度"),m_fillOpacity);
        m_pressure=new QCheckBox(QStringLiteral("启用笔压"));m_form->addRow(m_pressure);
        m_sensitivity=new QSpinBox;m_sensitivity->setRange(0,100);m_form->addRow(QStringLiteral("笔压灵敏度"),m_sensitivity);
        m_mode=new QComboBox;m_mode->addItem(QStringLiteral("整笔擦除"),QStringLiteral("whole"));m_mode->addItem(QStringLiteral("局部擦除"),QStringLiteral("partial"));m_form->addRow(QStringLiteral("橡皮模式"),m_mode);
        m_radius=new QDoubleSpinBox;m_radius->setRange(1,100);m_radius->setSuffix(QStringLiteral(" pt"));m_form->addRow(QStringLiteral("橡皮半径"),m_radius);
        m_family=new QFontComboBox;m_form->addRow(QStringLiteral("字体"),m_family);
        m_size=new QDoubleSpinBox;m_size->setRange(4,144);m_size->setSuffix(QStringLiteral(" pt"));m_form->addRow(QStringLiteral("字号"),m_size);
        m_bold = new QCheckBox(QStringLiteral("粗体"));
        m_italic = new QCheckBox(QStringLiteral("斜体"));
        m_form->addRow(m_bold);
        m_form->addRow(m_italic);
        m_continuous=new QCheckBox(QStringLiteral("持续使用"));m_form->addRow(m_continuous);
        auto* body=new QWidget;body->setLayout(m_form);auto* scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);scroll->setWidget(body);box->addWidget(scroll,1);
        auto* buttons=new QDialogButtonBox;
        auto finish=[this](Outcome result){const auto candidate=value();QString error;if(!validFavoriteTools({candidate},&error)){QMessageBox::warning(this,QStringLiteral("无法使用工具"),error);return;}done(result);};
        auto* save=buttons->addButton(library?QStringLiteral("加入工具栏"):QStringLiteral("保存预设"),QDialogButtonBox::AcceptRole);save->setEnabled(writable);connect(save,&QPushButton::clicked,this,[finish]{finish(SavePreset);});
        if(library){auto* use=buttons->addButton(QStringLiteral("使用"),QDialogButtonBox::ActionRole);use->setEnabled(usable);connect(use,&QPushButton::clicked,this,[finish]{finish(UseTool);});}
        else{auto* manage=buttons->addButton(QStringLiteral("管理收藏…"),QDialogButtonBox::ActionRole);manage->setEnabled(writable);connect(manage,&QPushButton::clicked,this,[this]{done(Manage);});}
        buttons->addButton(QDialogButtonBox::Cancel);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);box->addWidget(buttons);
        connect(m_colorButton,&QPushButton::clicked,this,[this]{const auto c=QColorDialog::getColor(m_color,this,QStringLiteral("工具颜色"));if(c.isValid()){m_color=c;updateColor();}});
        connect(m_fillButton,&QPushButton::clicked,this,[this]{const auto c=QColorDialog::getColor(m_fillColor,this,QStringLiteral("填充颜色"));if(c.isValid()){m_fillColor=c;if(m_fillOpacity->value()==0)m_fillOpacity->setValue(DefaultShapeFillOpacityPercent);updateColor();}});
        connect(m_kind,&QComboBox::currentIndexChanged,this,[this]{loadKind(false);});loadKind(true);
        resize(410,570);
    }
    FavoriteTool value()const {
        // Display rounding must not rewrite an untouched preset's exact
        // opacity, especially one-byte alpha values near zero.
        const auto opacityValue = [this](qreal original) {
            qreal scale = 1;
            for (int digit = 0; digit < m_opacity->decimals(); ++digit) scale *= 10;
            const qreal displayed = std::clamp(qRound64(original * 100 * scale) / scale,
                                               m_opacity->minimum(), m_opacity->maximum());
            return qFuzzyCompare(m_opacity->value() + 1, displayed + 1) ? original : m_opacity->value() / 100;
        };
        ToolPreferences tools=m_original.tools;tools.opacity=opacityValue(m_original.tools.opacity);tools.pressureEnabled=m_pressure->isChecked();tools.pressureSensitivity=m_sensitivity->value();tools.eraserMode=m_mode->currentData().toString();tools.eraserRadiusPt=m_radius->value();tools.textFamily=m_family->currentFont().family();tools.textSizePt=m_size->value();
        const bool single=!m_continuous->isChecked();tools.penSingleUse=tools.eraserSingleUse=tools.textSingleUse=single;const int selected=m_kind->currentData().toInt();
        QString name=m_name->text().trimmed();if(name.isEmpty())name=m_kind->currentText();FavoriteTool result;
        if(selected>=MarkupOffset){result=captureReviewFavorite(TextMarkupKind(selected-MarkupOffset),m_color,name,single);result.tools.opacity=std::clamp(tools.opacity,1.0/255,1.0);}
        else{const auto tool=toolForChoice(selected);if(tool==InkCanvas::Tool::Highlighter){tools.highlighterColor=m_color;tools.highlighterWidthPt=m_width->value();tools.highlighterOpacity=qRound(m_opacity->value());tools.highlighterSingleUse=single;}
            if (tool == InkCanvas::Tool::Note) {
                auto& n = tools.note;
                const int originalAlpha = n.foreground.alpha();
                const int originalFillAlpha = n.background.alpha();
                n.foreground = m_color;
                n.foreground.setAlpha(std::clamp(qRound(opacityValue(originalAlpha / 255.0) * 255), 1, 255));
                n.background = m_fillColor;
                n.background.setAlpha(m_fillOpacity->value() == std::max(1, qRound(originalFillAlpha * 100.0 / 255))
                    ? originalFillAlpha : qRound(m_fillOpacity->value() * 255 / 100.0));
                n.family = tools.textFamily;
                n.sizePt = tools.textSizePt;
                n.bold = m_bold->isChecked();
                n.italic = m_italic->isChecked();
                n.singleUse = single;
            } else if (tool == InkCanvas::Tool::TextBox) {
                tools.textBold = m_bold->isChecked();
                tools.textItalic = m_italic->isChecked();
            }
            if(const auto shape=InkCanvas::shapeKind(tool)){
                const auto& originalStyle=m_original.tools.shapeToolPreference(*shape).style;
                auto& pref=tools.shapeToolPreference(*shape);pref.singleUse=single;pref.style.widthPt=m_width->value();pref.style.strokeColor=m_color;
                pref.style.strokeColor.setAlpha(std::clamp(qRound(opacityValue(originalStyle.strokeColor.alphaF())*255),1,255));
                if(isAreaShape(*shape)){
                    pref.style.fillColor=m_fillColor;
                    const int displayedFill=std::clamp(qRound(originalStyle.fillColor.alphaF()*100),m_fillOpacity->minimum(),m_fillOpacity->maximum());
                    pref.style.fillColor.setAlpha(m_fillOpacity->value()==displayedFill?originalStyle.fillColor.alpha():qRound(m_fillOpacity->value()*255/100.0));
                }
            }
            result=captureFavorite(tool,tools,m_color,m_width->value(),name,selected==LassoChoice);
        }result.id=m_original.id;return result;
    }
private:
    static InkCanvas::Tool toolForChoice(int choice)
    {
        if(choice==LassoChoice)return InkCanvas::Tool::Select;
        return choice>=MarkupOffset?InkCanvas::Tool::TextSelect:InkCanvas::Tool(choice);
    }
    void updateColor(){m_colorButton->setIcon(uiIcon(QStringLiteral("plus"),palette(),m_color));m_colorButton->setText(m_color.name().toUpper());m_fillButton->setIcon(uiIcon(QStringLiteral("plus"),palette(),m_fillColor));m_fillButton->setText(m_fillColor.name().toUpper());}
    void loadKind(bool original) {
        const int selection=m_kind->currentData().toInt();const bool markup=selection>=MarkupOffset;
        const auto tool=toolForChoice(selection);const auto shape=InkCanvas::shapeKind(tool);
        const bool pen=tool==InkCanvas::Tool::Pen,highlighter=tool==InkCanvas::Tool::Highlighter,eraser=tool==InkCanvas::Tool::ObjectEraser,note=tool==InkCanvas::Tool::Note;
        const bool text = note || tool == InkCanvas::Tool::TextBox;
        const bool fill = note || (shape && isAreaShape(*shape));
        m_form->setRowVisible(m_bold, text);
        m_form->setRowVisible(m_italic, text);
        m_fillOpacity->setMinimum(note ? 1 : 0);
        m_fillOpacity->setSpecialValueText(note ? QString() : QStringLiteral("无填充"));
        m_form->setRowVisible(m_colorButton,pen||highlighter||text||markup||shape.has_value());m_form->setRowVisible(m_width,pen||highlighter||shape.has_value());m_form->setRowVisible(m_opacity,pen||highlighter||text||markup||shape.has_value());m_form->setRowVisible(m_fillButton,fill);m_form->setRowVisible(m_fillOpacity,fill);m_form->setRowVisible(m_pressure,pen);m_form->setRowVisible(m_sensitivity,pen);m_form->setRowVisible(m_mode,eraser);m_form->setRowVisible(m_radius,eraser);m_form->setRowVisible(m_family,text);m_form->setRowVisible(m_size,text);m_form->setRowVisible(m_continuous,pen||highlighter||eraser||text||markup||shape.has_value());
        m_width->setRange(highlighter?MinHighlighterWidthPt:0.5,highlighter?MaxHighlighterWidthPt:24);m_opacity->setDecimals(highlighter||shape?0:2);m_opacity->setRange(highlighter||shape?1.0:(markup || note)?100.0/255:0.0,100);
        const auto& t=m_original.tools;bool single=false;m_color=m_original.color;m_width->setValue(original?m_original.widthPt:2.5);m_opacity->setValue(t.opacity*100);
        m_pressure->setChecked(t.pressureEnabled);m_sensitivity->setValue(t.pressureSensitivity);m_mode->setCurrentIndex(m_mode->findData(t.eraserMode));m_radius->setValue(t.eraserRadiusPt);m_family->setCurrentFont(QFont(t.textFamily));m_size->setValue(t.textSizePt);
        if(pen)single=t.penSingleUse;if(highlighter){m_color=t.highlighterColor;m_width->setValue(t.highlighterWidthPt);m_opacity->setValue(t.highlighterOpacity);single=t.highlighterSingleUse;}if(eraser)single=t.eraserSingleUse;if(text)single=t.textSingleUse;if(markup)single=original&&m_original.reviewSingleUse;
        m_bold->setChecked(note ? t.note.bold : t.textBold);
        m_italic->setChecked(note ? t.note.italic : t.textItalic);
        if (note) {
            m_color = t.note.foreground;
            m_color.setAlpha(255);
            m_fillColor = t.note.background;
            m_fillColor.setAlpha(255);
            m_opacity->setValue(t.note.foreground.alphaF() * 100);
            m_fillOpacity->setValue(qRound(t.note.background.alphaF() * 100));
            m_family->setCurrentFont(QFont(t.note.family));
            m_size->setValue(t.note.sizePt);
            single = t.note.singleUse;
        }
        if(shape){const auto& pref=t.shapeToolPreference(*shape);m_color=pref.style.strokeColor;m_color.setAlpha(255);m_width->setValue(pref.style.widthPt);m_opacity->setValue(pref.style.strokeColor.alphaF()*100);m_fillColor=pref.style.fillColor;m_fillColor.setAlpha(255);m_fillOpacity->setValue(qRound(pref.style.fillColor.alphaF()*100));single=pref.singleUse;}
        m_continuous->setChecked(!single);if(!original&&m_library)m_name->setText(m_kind->currentText());updateColor();
    }
    static constexpr int MarkupOffset=100;
    static constexpr int LassoChoice=-1;
    FavoriteTool m_original;QColor m_color,m_fillColor{Qt::black};bool m_library;
    QCheckBox* m_bold = nullptr;
    QCheckBox* m_italic = nullptr;
    QFormLayout* m_form=nullptr;QLineEdit* m_name=nullptr;QComboBox* m_kind=nullptr;QPushButton* m_colorButton=nullptr;QDoubleSpinBox* m_width=nullptr;QDoubleSpinBox* m_opacity=nullptr;QPushButton* m_fillButton=nullptr;QSpinBox* m_fillOpacity=nullptr;QCheckBox* m_pressure=nullptr;QSpinBox* m_sensitivity=nullptr;QComboBox* m_mode=nullptr;QDoubleSpinBox* m_radius=nullptr;QFontComboBox* m_family=nullptr;QDoubleSpinBox* m_size=nullptr;QCheckBox* m_continuous=nullptr;
};
}

FavoritesBar::FavoritesBar(QWidget* parent):QWidget(parent),m_viewport(parent)
{
    setObjectName(QStringLiteral("propernotesFavoritesBar"));setAttribute(Qt::WA_StyledBackground);setAutoFillBackground(true);
    setStyleSheet(QStringLiteral("QWidget#propernotesFavoritesBar{border:1px solid palette(mid);border-radius:12px;background:palette(window);} QToolButton{border:0;border-radius:7px;padding:0;} QToolButton:hover{background:palette(alternate-base);} QToolButton:checked{background:palette(highlight);}"));
    auto* layout=new QBoxLayout(QBoxLayout::TopToBottom,this);layout->setSizeConstraint(QLayout::SetNoConstraint);
    auto handle=[this,layout](int kind,const QString& label,const QString& icon){auto* b=new GeometryHandle([this,kind](int phase,const QPointF& point){handleGesture(kind,phase,point);},[this,kind](int key,bool fast){keyboardGeometry(kind,key,fast);},this);b->setToolTip(label);b->setAccessibleName(label);b->setIcon(uiIcon(icon,palette()));configureReaderIconButton(b);b->setCursor(kind==MoveHandle?Qt::SizeAllCursor:Qt::SizeVerCursor);layout->addWidget(b,0,Qt::AlignHCenter);return b;};
    // Resize zones belong to the border, not to the list of toolbar buttons.
    auto edge=[this](int kind,const QString& label){
        auto* b=new GeometryHandle([this,kind](int phase,const QPointF& point){handleGesture(kind,phase,point);},
            [this,kind](int key,bool fast){keyboardGeometry(kind,key,fast);},this);
        b->setToolTip(label);b->setAccessibleName(label);b->setCursor(Qt::SizeVerCursor);
        b->setFocusPolicy(Qt::StrongFocus);
        b->setStyleSheet(QStringLiteral("QToolButton,QToolButton:hover,QToolButton:pressed,QToolButton:checked{"
            "background:transparent;border:0;border-radius:0;padding:0;margin:0;}"
            "QToolButton:focus{border:1px dotted palette(highlight);}"));
        return b;
    };
    m_topResize=edge(TopHandle,QStringLiteral("拖动工具栏上边缘调整高度，或使用上下方向键"));
    m_crossStart=edge(CrossStartHandle,QStringLiteral("调整工具栏粗细"));
    m_crossEnd=edge(CrossEndHandle,QStringLiteral("调整工具栏粗细"));
    auto button=[this,layout](const QString& label,const QString& icon){auto* b=new QToolButton(this);b->setAutoRaise(true);configureReaderIconButton(b);b->setIcon(uiIcon(icon,palette()));b->setToolTip(label);b->setAccessibleName(label);layout->addWidget(b,0,Qt::AlignHCenter);return b;};
    m_pan=button(QStringLiteral("平移"),QStringLiteral("hand"));m_pan->setCheckable(true);
    m_select=button(QStringLiteral("矩形框选／移动（右键切换选择方式）"),QStringLiteral("select"));
    m_select->setCheckable(true);
    m_select->setContextMenuPolicy(Qt::CustomContextMenu);
    m_selectMore=button(QStringLiteral("批注选择方式和选项"),QStringLiteral("ellipsis"));m_selectMore->hide();
    auto separator=[this,layout]{auto* line=new QFrame(this);m_separators.append(line);layout->addWidget(line);};separator();
    m_scroll=new QScrollArea(this);m_scroll->setObjectName(QStringLiteral("favoritesScroll"));m_scroll->setWidgetResizable(true);m_scroll->setFrameShape(QFrame::NoFrame);m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);m_scroll->setMinimumHeight(0);m_scroll->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Expanding);
    m_entries=new QWidget;m_entriesLayout=new QBoxLayout(QBoxLayout::TopToBottom,m_entries);m_scroll->setWidget(m_entries);m_scroll->viewport()->installEventFilter(this);QScroller::grabGesture(m_scroll->viewport(),QScroller::TouchGesture);layout->addWidget(m_scroll,1);separator();
    m_add=button(QStringLiteral("工具与选项：加入工具栏或使用"),QStringLiteral("plus"));m_move=handle(MoveHandle,QStringLiteral("移动工具栏，或使用方向键"),QStringLiteral("move"));
    m_bottomResize=edge(BottomHandle,QStringLiteral("拖动工具栏下边缘调整高度，或使用上下方向键"));
    connect(m_pan,&QToolButton::clicked,this,[this]{if(m_activationEnabled)Q_EMIT fixedToolRequested(InkCanvas::Tool::Pan);});
    connect(m_select,&QToolButton::clicked,this,[this]{if(m_activationEnabled)Q_EMIT fixedToolRequested(InkCanvas::Tool::Select);});
    connect(m_select,&QToolButton::customContextMenuRequested,this,[this](const QPoint& point){
        if(m_activationEnabled)Q_EMIT selectionOptionsRequested(m_select->mapToGlobal(point));
    });
    connect(m_selectMore,&QToolButton::clicked,this,[this]{
        if(m_activationEnabled)Q_EMIT selectionOptionsRequested(m_selectMore->mapToGlobal(QPoint(0,m_selectMore->height())));
    });
    connect(m_add,&QToolButton::clicked,this,&FavoritesBar::openLibrary);
    m_visibilityAction=new QAction(QStringLiteral("显示收藏工具栏"),this);m_visibilityAction->setCheckable(true);connect(m_visibilityAction,&QAction::triggered,this,&FavoritesBar::setUserVisible);
    m_collapseAction = new QAction(QStringLiteral("折叠收藏工具栏"), this);
    m_collapseAction->setCheckable(true);
    connect(m_collapseAction, &QAction::triggered, this, [this](bool collapsed) {
        if (m_hostClosing || m_readingFocus) return;
        if (m_gesture) handleGesture(m_gesture->kind, 3, m_gesture->origin);
        m_layoutTimer.stop();
        m_collapseOverride = collapsed;
        const auto next = currentLayout();
        syncVisibility();
        Q_EMIT barPreferencesEdited(next);
    });
    m_expandButton = new QToolButton(parent);
    m_expandButton->setAccessibleName(QStringLiteral("展开收藏工具栏"));
    m_expandButton->setToolTip(m_expandButton->accessibleName());
    m_expandButton->setStyleSheet(QStringLiteral("QToolButton{border:1px solid palette(mid);border-radius:10px;background:palette(window);}QToolButton:hover{background:palette(alternate-base);}"));
    m_expandButton->hide();
    connect(m_expandButton.data(), &QToolButton::clicked, m_collapseAction, &QAction::trigger);
    m_layoutTimer.setSingleShot(true);m_layoutTimer.setInterval(300);connect(&m_layoutTimer,&QTimer::timeout,this,&FavoritesBar::recordLayout);
    m_avoidanceTimer.setSingleShot(true);m_avoidanceTimer.setInterval(0);
    connect(&m_avoidanceTimer,&QTimer::timeout,this,[this]{
        if(m_hostClosing)return;
        if(m_gesture && crossHandle(m_gesture->kind) && !m_floating)return;
        if(m_gesture)handleGesture(m_gesture->kind,3,m_gesture->origin);
        constrainGeometry();
    });
    parent->installEventFilter(this);qApp->installEventFilter(this);setContextMenuPolicy(Qt::CustomContextMenu);connect(this,&QWidget::customContextMenuRequested,this,[this](const QPoint& point){showMenu(mapToGlobal(point));});resize(DefaultFavoritesBarThickness,420);syncPlacementControls();rebuild();syncVisibility();
}
void FavoritesBar::setDockHosts(QWidget* viewport,QWidget* leftHost,QWidget* rightHost,QWidget* topHost,QWidget* bottomHost)
{
    if(!viewport||!leftHost||!rightHost)return;
    if(m_viewport&&m_viewport!=viewport)m_viewport->removeEventFilter(this);
    m_viewport=viewport;m_leftHost=leftHost;m_rightHost=rightHost;m_topHost=topHost;m_bottomHost=bottomHost;
    m_viewport->installEventFilter(this);
    if(!m_dockPreview){
        m_dockPreview=new QLabel(viewport);m_dockPreview->setAlignment(Qt::AlignCenter);
        m_dockPreview->setWordWrap(true);m_dockPreview->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_dockPreview->setStyleSheet(QStringLiteral("border:2px solid palette(highlight);border-radius:8px;background:palette(alternate-base);padding:8px;"));
        m_dockPreview->hide();
    }
    applyPlacement(m_preferences.floating,m_preferences.side);
}
void FavoritesBar::setReservedOverlays(const QList<QWidget*>& overlays)
{
    QList<QPointer<QWidget>> next;
    for(auto* overlay:overlays){
        if(!overlay||overlay==this||overlay==m_viewport)continue;
        bool found=false;for(const auto& known:next)found|=known==overlay;
        if(found)continue;
        next.append(overlay);
    }
    if(next!=m_reservedOverlays){
        for(const auto& overlay:m_reservedOverlays)if(overlay)overlay->removeEventFilter(this);
        m_reservedOverlays=next;
        for(const auto& overlay:m_reservedOverlays)if(overlay)overlay->installEventFilter(this);
    }
    // Calling again with the same widgets also invalidates hidden HUD geometry,
    // whose move/resize events may otherwise be delayed until their next show.
    scheduleAvoidanceReflow();
}
void FavoritesBar::scheduleAvoidanceReflow()
{
    const auto rectangles=reservedOverlayRects();
    if(rectangles==m_reservedGeometry)return;
    m_reservedGeometry=rectangles;m_avoidanceTimer.start();
}
void FavoritesBar::setFavorites(const QVector<FavoriteTool>& favorites)
{
    if(!validFavoriteTools(favorites))return;if(favoriteToolsJson(favorites)==favoriteToolsJson(m_favorites))return;
    if(favorites.size()>m_favorites.size()){for(const auto& favorite:favorites)if(indexOf(favorite.id)<0)m_revealId=favorite.id;}
    m_favorites=favorites;rebuild();
}
void FavoritesBar::setCurrentTool(InkCanvas::Tool tool,const ToolPreferences& tools,const QColor& color,qreal width,bool lasso)
{setCurrentTool(captureFavorite(tool,tools,color,width,QStringLiteral("当前工具"),lasso));}
void FavoritesBar::setCurrentTool(const FavoriteTool& current){m_currentTool=current;setActiveFavoriteId(m_activeId);}
void FavoritesBar::setActiveFavoriteId(const QUuid& id)
{
    const bool changed=m_activeId!=id;m_activeId=id;
    for(auto it=m_buttons.begin();it!=m_buttons.end();++it){const int i=indexOf(it.key());const bool active=it.key()==id&&i>=0&&sameRecipe(m_favorites[i],m_currentTool);it.value()->setChecked(active);m_moreButtons.value(it.key())->setVisible(active);}
    m_pan->setChecked(id.isNull()&&m_currentTool.tool==InkCanvas::Tool::Pan);m_select->setChecked(id.isNull()&&m_currentTool.tool==InkCanvas::Tool::Select);m_selectMore->setVisible(m_select->isChecked());constrainGeometry();
    if(changed&&m_buttons.contains(id)){QPointer<QWidget> row=m_buttons.value(id)->parentWidget();QTimer::singleShot(0,this,[this,row]{if(row)m_scroll->ensureWidgetVisible(row,0,0);});}
}
void FavoritesBar::setWritable(bool writable)
{
    std::optional<FavoritesBarPreferences> pending;
    const bool hadGesture=m_gesture.has_value();
    // An interrupted drag is not a completed layout change. Restore the last
    // committed placement before flushing a pending keyboard/migration save.
    if(!writable&&m_gesture)handleGesture(m_gesture->kind,3,m_gesture->origin);
    if(m_writable&&!writable&&(m_layoutTimer.isActive()||hadGesture)){m_layoutTimer.stop();pending=currentLayout();}
    m_writable=writable;if(!writable){m_gesture.reset();hideDockPreview();}syncPlacementControls();
    if(writable&&!m_hostClosing&&!m_gesture&&favoritesBarJson(currentLayout())!=favoritesBarJson(m_preferences))m_layoutTimer.start();
    if(pending&&!m_hostClosing&&favoritesBarJson(*pending)!=favoritesBarJson(m_preferences))Q_EMIT barPreferencesEdited(*pending);
}
void FavoritesBar::setActivationEnabled(bool enabled)
{m_activationEnabled=enabled;for(auto* b:m_buttons)b->setEnabled(enabled);m_pan->setEnabled(enabled);m_select->setEnabled(enabled);m_selectMore->setEnabled(enabled);m_add->setEnabled(enabled||m_writable);}
void FavoritesBar::setLassoSelection(bool lasso)
{
    if(lasso==m_lassoSelection)return;
    m_lassoSelection=lasso;
    const QString label=lasso?QStringLiteral("套索圈选／移动（右键切换选择方式）"):
        QStringLiteral("矩形框选／移动（右键切换选择方式）");
    m_select->setToolTip(label);
    m_select->setAccessibleName(label);
    m_select->setIcon(uiIcon(lasso?QStringLiteral("lasso"):QStringLiteral("select"),palette()));
}
void FavoritesBar::setPinned(bool pinned)
{if(!m_writable||m_hostClosing)return;if(m_gesture)handleGesture(m_gesture->kind,3,m_gesture->origin);hideDockPreview();m_layoutTimer.stop();auto preferences=currentLayout();preferences.pinned=pinned;Q_EMIT barPreferencesEdited(preferences);}
void FavoritesBar::syncPlacementControls()
{
    m_collapseAction->setEnabled(requestedVisible() && !m_hostClosing && !m_readingFocus);
    const bool unlocked=!m_preferences.pinned;m_move->setVisible(unlocked);m_topResize->setVisible(unlocked&&m_floating);m_bottomResize->setVisible(unlocked&&m_floating);m_move->setEnabled(m_writable);m_topResize->setEnabled(m_writable);m_bottomResize->setEnabled(m_writable);m_add->setEnabled(m_activationEnabled||m_writable);
    if(m_horizontal){setMinimumWidth(0);setMaximumWidth(QWIDGETSIZE_MAX);}
    else{setMinimumHeight(0);setMaximumHeight(QWIDGETSIZE_MAX);}
    if(auto* column=qobject_cast<QBoxLayout*>(layout())){
        column->setDirection(m_horizontal?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
        for(int index=0;index<column->count();++index)if(auto* button=qobject_cast<QToolButton*>(column->itemAt(index)->widget()))
            column->setAlignment(button,m_horizontal?Qt::AlignVCenter:Qt::AlignHCenter);
    }
    for(auto* separator:m_separators){
        separator->setMinimumSize(0,0);separator->setMaximumSize(QWIDGETSIZE_MAX,QWIDGETSIZE_MAX);
        separator->setFrameShape(m_horizontal?QFrame::VLine:QFrame::HLine);
    }
    m_entriesLayout->setDirection(m_horizontal?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
    m_scroll->setSizePolicy(m_horizontal?QSizePolicy::Expanding:QSizePolicy::Preferred,
        m_horizontal?QSizePolicy::Preferred:QSizePolicy::Expanding);
    m_topResize->setCursor(m_horizontal?Qt::SizeHorCursor:Qt::SizeVerCursor);
    m_bottomResize->setCursor(m_horizontal?Qt::SizeHorCursor:Qt::SizeVerCursor);
    m_topResize->setToolTip(m_horizontal?QStringLiteral("拖动工具栏左边缘调整长度，或使用左右方向键"):QStringLiteral("拖动工具栏上边缘调整高度，或使用上下方向键"));
    m_bottomResize->setToolTip(m_horizontal?QStringLiteral("拖动工具栏右边缘调整长度，或使用左右方向键"):QStringLiteral("拖动工具栏下边缘调整高度，或使用上下方向键"));
    m_topResize->setAccessibleName(m_topResize->toolTip());m_bottomResize->setAccessibleName(m_bottomResize->toolTip());
    applyToolMetrics();
    placeResizeEdges();
}
void FavoritesBar::applyToolMetrics()
{
    const int extent = thickness();
    if (m_horizontal) setFixedHeight(extent);
    else setFixedWidth(extent);
    // The 80-DIP default uses a 44-DIP control and a 24-DIP vector symbol.
    const auto scaled = [extent](int value) { return qRound(value * extent / qreal(DefaultFavoritesBarThickness)); };
    const int crossMargin = scaled(8);
    const int endMargin = !m_preferences.pinned && m_floating ? ResizeEdgeHeight : scaled(6);
    const int gap = std::max(1, scaled(2));
    auto* column = static_cast<QBoxLayout*>(layout());
    if (m_horizontal) column->setContentsMargins(endMargin, crossMargin, endMargin, crossMargin);
    else column->setContentsMargins(crossMargin, endMargin, crossMargin, endMargin);
    column->setSpacing(gap);
    m_entriesLayout->setSpacing(gap);
    if (m_horizontal) m_entriesLayout->setContentsMargins(gap, 0, gap, 0);
    else m_entriesLayout->setContentsMargins(0, gap, 0, gap);
    for (auto* separator : m_separators) {
        if (m_horizontal) separator->setFixedWidth(scaled(8));
        else separator->setFixedHeight(scaled(8));
    }
    const int buttonEdge = std::max(32, scaled(ReaderButtonSize));
    const int favoriteEdge = std::max(36, scaled(52));
    const int glyph = std::max(16, scaled(ReaderGlyphSize));
    const auto sizeButton = [glyph](QToolButton* button, int edge) {
        const QSize size(edge, edge);
        if (button->minimumSize() != size || button->maximumSize() != size) button->setFixedSize(size);
        if (button->iconSize() != QSize(glyph, glyph)) button->setIconSize(QSize(glyph, glyph));
    };
    for (auto* button : {m_pan, m_select, m_selectMore, m_add, m_move}) sizeButton(button, buttonEdge);
    for (auto* button : std::as_const(m_moreButtons)) sizeButton(button, buttonEdge);
    for (auto* button : std::as_const(m_buttons)) sizeButton(button, favoriteEdge);
    auto* bar = m_horizontal ? m_scroll->horizontalScrollBar() : m_scroll->verticalScrollBar();
    bar->setSingleStep(favoriteEdge + gap);
}
void FavoritesBar::placeResizeEdges()
{
    if(!m_topResize||!m_bottomResize||!m_crossStart||!m_crossEnd)return;
    const bool unlocked=!m_preferences.pinned;
    m_crossStart->setVisible(unlocked && (m_floating || m_side==trailingSide()));
    m_crossEnd->setVisible(unlocked && (m_floating || m_side==leadingSide()));
    const int grip=std::clamp(thickness()/12,4,10);
    // Corners belong to length handles when floating; the remaining rim adjusts thickness.
    const int inset=m_floating?ResizeEdgeHeight:0;
    const int span=std::max(0,(m_horizontal?width():height())-2*inset);
    m_crossStart->setGeometry(axisRect(QRect(0,inset,grip,span)));
    m_crossEnd->setGeometry(axisRect(QRect(thickness()-grip,inset,grip,span)));
    for(auto* edge : {m_crossStart,m_crossEnd}){
        edge->setEnabled(m_writable);
        edge->setCursor(m_horizontal?Qt::SizeVerCursor:Qt::SizeHorCursor);
        const QString label=m_horizontal?QStringLiteral("拖动边缘调整工具栏高度和图标大小"):
            QStringLiteral("拖动边缘调整工具栏宽度和图标大小");
        edge->setToolTip(label); edge->setAccessibleName(label);
        edge->raise();
    }
    if(m_horizontal){m_topResize->setGeometry(0,0,ResizeEdgeHeight,height());m_bottomResize->setGeometry(std::max(0,width()-ResizeEdgeHeight),0,ResizeEdgeHeight,height());}
    else{m_topResize->setGeometry(0,0,width(),ResizeEdgeHeight);m_bottomResize->setGeometry(0,std::max(0,height()-ResizeEdgeHeight),width(),ResizeEdgeHeight);}
    m_topResize->raise();m_bottomResize->raise();
}
void FavoritesBar::rebuild()
{
    const int scroll=(m_horizontal?m_scroll->horizontalScrollBar():m_scroll->verticalScrollBar())->value();m_buttons.clear();m_moreButtons.clear();while(auto* item=m_entriesLayout->takeAt(0)){if(auto* widget=item->widget()){widget->hide();widget->deleteLater();}delete item;}
    for(const auto& favorite:m_favorites){auto* row=new QWidget(m_entries);auto* layout=new QBoxLayout(m_horizontal?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom,row);layout->setContentsMargins(0,0,0,0);layout->setSpacing(0);auto* button=createFavoriteButton(favorite,row);button->setCheckable(true);button->setEnabled(m_activationEnabled);button->setToolTip(tooltip(favoriteDescription(favorite)));button->setAccessibleName(favoriteDescription(favorite));layout->addWidget(button,0,m_horizontal?Qt::AlignVCenter:Qt::AlignHCenter);m_buttons.insert(favorite.id,button);
        auto* more=new QToolButton(row);more->setAutoRaise(true);configureReaderIconButton(more);more->setIcon(uiIcon(QStringLiteral("ellipsis"),palette()));more->setToolTip(QStringLiteral("此收藏工具的选项"));more->setAccessibleName(more->toolTip());layout->addWidget(more,0,m_horizontal?Qt::AlignVCenter:Qt::AlignHCenter);m_moreButtons.insert(favorite.id,more);m_entriesLayout->addWidget(row);
        connect(button,&QToolButton::clicked,this,[this,id=favorite.id]{const int index=indexOf(id);if(index>=0&&m_activationEnabled){const auto favorite=m_favorites[index];Q_EMIT activated(favorite);}});connect(more,&QToolButton::clicked,this,[this,id=favorite.id]{editFavorite(id);});button->setContextMenuPolicy(Qt::CustomContextMenu);connect(button,&QWidget::customContextMenuRequested,this,[this,button,id=favorite.id](const QPoint& point){showMenu(button->mapToGlobal(point),id);});}
    m_entriesLayout->addStretch();applyToolMetrics();setActiveFavoriteId(m_activeId);
    const QUuid reveal=m_revealId;const bool horizontal=m_horizontal;m_revealId={};QTimer::singleShot(0,this,[this,scroll,reveal,horizontal]{if(horizontal!=m_horizontal)return;(m_horizontal?m_scroll->horizontalScrollBar():m_scroll->verticalScrollBar())->setValue(scroll);if(m_buttons.contains(reveal))m_scroll->ensureWidgetVisible(m_buttons.value(reveal)->parentWidget(),0,0);});
}
int FavoritesBar::indexOf(const QUuid& id)const{for(int i=0;i<m_favorites.size();++i)if(m_favorites[i].id==id)return i;return -1;}
void FavoritesBar::openLibrary()
{
    if(!m_activationEnabled&&!m_writable)return;auto seed=m_currentTool;seed.id=QUuid::createUuid();seed.name=favoriteToolName(seed);FavoriteEditor editor(seed,true,m_writable&&m_favorites.size()<128,m_activationEnabled,this);
    const int result=editor.exec();if(result!=FavoriteEditor::SavePreset&&result!=FavoriteEditor::UseTool)return;const auto favorite=editor.value();
    if(result==FavoriteEditor::SavePreset){if(!m_writable||m_favorites.size()>=128)return;auto candidate=m_favorites;candidate.append(favorite);if(m_activationEnabled)Q_EMIT activated(favorite);Q_EMIT favoritesEdited(candidate);}
    else if(m_activationEnabled)Q_EMIT activated(favorite);
}
void FavoritesBar::editFavorite(const QUuid& id)
{
    const int index=indexOf(id);if(index<0)return;FavoriteEditor editor(m_favorites[index],false,m_writable,false,this);const int result=editor.exec();if(result==FavoriteEditor::Manage){showMenu(mapToGlobal(QPoint(-180,40)),id);return;}if(result!=FavoriteEditor::SavePreset||!m_writable)return;const int current=indexOf(id);if(current<0)return;const auto favorite=editor.value();auto candidate=m_favorites;candidate[current]=favorite;if(m_activationEnabled)Q_EMIT activated(favorite);Q_EMIT favoritesEdited(candidate);
}
void FavoritesBar::showMenu(const QPoint& global,const QUuid& id)
{
    QMenu menu(this);auto* library=menu.addAction(QStringLiteral("工具与选项…"));connect(library,&QAction::triggered,this,&FavoritesBar::openLibrary);const int index=indexOf(id);
    if(index>=0){menu.addSeparator();auto* edit=menu.addAction(QStringLiteral("编辑选项…"));connect(edit,&QAction::triggered,this,[this,id]{editFavorite(id);});auto* copy=menu.addAction(QStringLiteral("复制收藏"));copy->setEnabled(m_writable&&m_favorites.size()<128);connect(copy,&QAction::triggered,this,[this,id]{const int i=indexOf(id);if(i<0||!m_writable||m_favorites.size()>=128)return;auto candidate=m_favorites;auto copy=candidate[i];copy.id=QUuid::createUuid();copy.name=copy.name.left(74);if(!copy.name.isEmpty()&&copy.name.back().isHighSurrogate())copy.name.chop(1);copy.name+=QStringLiteral(" 副本");candidate.insert(i+1,copy);Q_EMIT favoritesEdited(candidate);});
        auto* earlier=menu.addAction(m_horizontal?QStringLiteral("左移"):QStringLiteral("上移"));auto* later=menu.addAction(m_horizontal?QStringLiteral("右移"):QStringLiteral("下移"));earlier->setEnabled(m_writable&&index>0);later->setEnabled(m_writable&&index+1<m_favorites.size());connect(earlier,&QAction::triggered,this,[this,id]{auto candidate=m_favorites;const int i=indexOf(id);if(m_writable&&i>0){candidate.move(i,i-1);Q_EMIT favoritesEdited(candidate);}});connect(later,&QAction::triggered,this,[this,id]{auto candidate=m_favorites;const int i=indexOf(id);if(m_writable&&i>=0&&i+1<candidate.size()){candidate.move(i,i+1);Q_EMIT favoritesEdited(candidate);}});
        auto* remove=menu.addAction(QStringLiteral("移除收藏"));remove->setEnabled(m_writable);connect(remove,&QAction::triggered,this,[this,id]{const int i=indexOf(id);if(i<0||!m_writable)return;auto candidate=m_favorites;candidate.removeAt(i);Q_EMIT favoritesEdited(candidate);});}
    menu.addSeparator();
    auto* direction=menu.addMenu(QStringLiteral("工具栏方向"));
    for(const bool horizontal:{false,true}){
        auto* action=direction->addAction(horizontal?QStringLiteral("水平"):QStringLiteral("垂直"));
        action->setCheckable(true);
        action->setChecked(m_horizontal==horizontal);
        action->setEnabled(m_writable);
        connect(action,&QAction::triggered,this,[this,horizontal]{
            if(!m_writable||m_hostClosing||m_horizontal==horizontal)return;
            if(m_gesture)handleGesture(m_gesture->kind,3,m_gesture->origin);
            auto candidate=currentLayout();
            candidate.orientation=horizontal?QStringLiteral("horizontal"):QStringLiteral("vertical");
            candidate.side=horizontal?candidate.horizontalAnchor:candidate.floatingAnchor;
            m_layoutTimer.stop();
            Q_EMIT barPreferencesEdited(candidate);
        });
    }
    const QList<QPair<QString,QString>> placements{
        {QStringLiteral("停靠到顶部"),QStringLiteral("top")},
        {QStringLiteral("停靠到底部"),QStringLiteral("bottom")},
        {QStringLiteral("停靠到左侧"),QStringLiteral("left")},
        {QStringLiteral("停靠到右侧"),QStringLiteral("right")},
        {QStringLiteral("设为悬浮"),QString()}};
    for(const auto& placement:placements){
        auto* action=menu.addAction(placement.first);action->setCheckable(true);
        action->setChecked(placement.second.isEmpty()?m_floating:!m_floating&&m_side==placement.second);
        action->setEnabled(m_writable&&!m_preferences.pinned&&(placement.second.isEmpty()||dockHostForSide(placement.second)));
        connect(action,&QAction::triggered,this,[this,side=placement.second]{requestDockPlacement(side);});
    }
    menu.addSeparator();menu.addAction(m_collapseAction);auto* hide=menu.addAction(QStringLiteral("隐藏收藏工具栏"));connect(hide,&QAction::triggered,this,[this]{setUserVisible(false);});menu.exec(global);
}
void FavoritesBar::setBarPreferences(const FavoritesBarPreferences& preferences,bool forcePlacement)
{
    if(!validFavoritesBarPreferences(preferences)||m_hostClosing)return;
    if(m_gesture)handleGesture(m_gesture->kind,3,m_gesture->origin);
    const QScopedValueRollback<bool> applying(m_applying,true);
    if(forcePlacement){m_layoutTimer.stop();m_visibilityOverride.reset();m_collapseOverride.reset();}
    // Tool activation reapplies the stored preferences. Keep a lazy migration
    // or a queued user move when the incoming persisted placement is unchanged.
    const bool samePlacement=preferences.geometry==m_preferences.geometry
        &&preferences.verticalThickness==m_preferences.verticalThickness
        &&preferences.floatingAnchor==m_preferences.floatingAnchor
        &&preferences.floatingEdgeOffset==m_preferences.floatingEdgeOffset
        &&preferences.floatingVerticalRatio==m_preferences.floatingVerticalRatio
        &&preferences.floatingPositionInitialized==m_preferences.floatingPositionInitialized;
    const bool sameHorizontal=preferences.horizontalGeometry==m_preferences.horizontalGeometry
        &&preferences.horizontalThickness==m_preferences.horizontalThickness
        &&preferences.horizontalAnchor==m_preferences.horizontalAnchor
        &&preferences.horizontalEdgeOffset==m_preferences.horizontalEdgeOffset
        &&preferences.horizontalRatio==m_preferences.horizontalRatio
        &&preferences.horizontalPositionInitialized==m_preferences.horizontalPositionInitialized;
    const bool sameMode=preferences.floating==m_preferences.floating&&preferences.side==m_preferences.side
        &&preferences.orientation==m_preferences.orientation;
    const bool keepPending=!forcePlacement&&samePlacement&&sameHorizontal&&sameMode;
    const bool floating=keepPending?m_floating:preferences.floating;
    const QString side=keepPending?m_side:preferences.side;
    if(forcePlacement||!samePlacement||!m_verticalPlacement.initialized)
        m_verticalPlacement={QRect(preferences.geometry.topLeft(),QSize(preferences.verticalThickness,preferences.geometry.height())),preferences.floatingAnchor,
            preferences.floatingEdgeOffset,preferences.floatingVerticalRatio,preferences.floatingPositionInitialized};
    if(forcePlacement||!sameHorizontal||!m_horizontalPlacement.initialized)
        m_horizontalPlacement={QRect(preferences.horizontalGeometry.topLeft(),QSize(preferences.horizontalGeometry.width(),preferences.horizontalThickness)),preferences.horizontalAnchor,
            preferences.horizontalEdgeOffset,preferences.horizontalRatio,preferences.horizontalPositionInitialized};
    const bool horizontal=preferences.orientation==QStringLiteral("horizontal");
    const bool orientationChanged=m_horizontal!=horizontal;m_horizontal=horizontal;
    m_preferences=preferences;
    if(m_visibilityOverride&&*m_visibilityOverride==preferences.visible)m_visibilityOverride.reset();
    if (m_collapseOverride && *m_collapseOverride == preferences.collapsed) m_collapseOverride.reset();
    m_gesture.reset();hideDockPreview();
    if(orientationChanged){m_avoidanceTimer.stop();syncPlacementControls();rebuild();}
    applyPlacement(floating,side);syncVisibility();
}
void FavoritesBar::applyPlacement(bool floating,const QString& side)
{
    if(!m_viewport||m_hostClosing)return;
    const QScopedValueRollback<bool> applying(m_applying,true);
    const QString validSide=(side==leadingSide()||side==trailingSide())?side:placement().anchor;
    QWidget* dock=dockHostForSide(validSide);
    floating=floating||!dock;
    QWidget* target=floating?m_viewport.data():dock;
    if(parentWidget()!=target){
        if(parentWidget()&&parentWidget()->layout())parentWidget()->layout()->removeWidget(this);
        setParent(target);
        if(!floating&&target->layout())target->layout()->addWidget(this);
    }
    m_floating=floating;m_side=validSide;
    if(!floating)m_noFloatingSpace=false;
    setSizePolicy(m_horizontal?(floating?QSizePolicy::Preferred:QSizePolicy::Expanding):QSizePolicy::Fixed,
        m_horizontal?QSizePolicy::Fixed:(floating?QSizePolicy::Preferred:QSizePolicy::Expanding));
    syncPlacementControls();syncDockHosts();
    if(floating)constrainGeometry();
    syncVisibility();
}
QWidget* FavoritesBar::dockHostForSide(const QString& side)const
{
    if(side==QStringLiteral("top"))return m_topHost.data();
    if(side==QStringLiteral("bottom"))return m_bottomHost.data();
    if(side==QStringLiteral("left"))return m_leftHost.data();
    if(side==QStringLiteral("right"))return m_rightHost.data();
    return nullptr;
}
void FavoritesBar::requestDockPlacement(const QString& side)
{
    if(!m_writable||m_preferences.pinned||m_hostClosing)return;
    const bool floating=side.isEmpty();
    if(!floating&&!dockHostForSide(side))return;
    if(floating==m_floating&&(floating||m_side==side))return;
    if(m_gesture)handleGesture(m_gesture->kind,3,m_gesture->origin);
    auto candidate=currentLayout();
    candidate.floating=floating;
    if(!floating){
        candidate.side=side;
        candidate.orientation=isHorizontalDock(side)?QStringLiteral("horizontal"):QStringLiteral("vertical");
    }
    m_layoutTimer.stop();
    Q_EMIT barPreferencesEdited(candidate);
}
void FavoritesBar::syncDockHosts()
{
    const bool visible=paletteVisible();
    for(const auto& host : {m_leftHost,m_rightHost}) if(host)host->setFixedWidth(m_verticalPlacement.geometry.width());
    for(const auto& host : {m_topHost,m_bottomHost}) if(host)host->setFixedHeight(m_horizontalPlacement.geometry.height());
    if(m_leftHost)m_leftHost->setVisible(visible&&!m_floating&&m_side==QStringLiteral("left"));
    if(m_rightHost)m_rightHost->setVisible(visible&&!m_floating&&m_side==QStringLiteral("right"));
    if(m_topHost)m_topHost->setVisible(visible&&!m_floating&&m_side==QStringLiteral("top"));
    if(m_bottomHost)m_bottomHost->setVisible(visible&&!m_floating&&m_side==QStringLiteral("bottom"));
    if(m_leftHost&&m_leftHost->parentWidget()&&m_leftHost->parentWidget()->parentWidget()
        &&m_leftHost->parentWidget()->parentWidget()->layout())m_leftHost->parentWidget()->parentWidget()->layout()->activate();
    if(m_leftHost&&m_leftHost->parentWidget()&&m_leftHost->parentWidget()->layout())
        m_leftHost->parentWidget()->layout()->activate();
}
int FavoritesBar::minimumPaletteHeight()const
{
    // Only actual layout rows consume space. The transparent edge zones are
    // already contained in the margins and must never add 44px button rows.
    const auto* column=qobject_cast<QBoxLayout*>(layout());
    if(!column)return 160;
    const auto margins=column->contentsMargins();
    int height=(m_horizontal?margins.left()+margins.right():margins.top()+margins.bottom())+thickness(),visible=0;
    for(int i=0;i<column->count();++i){
        const auto* item=column->itemAt(i);const auto* widget=item->widget();
        if(!widget||widget->isHidden())continue;
        ++visible;if(widget!=m_scroll)height+=m_horizontal?widget->width():widget->height();
    }
    return height+std::max(0,visible-1)*column->spacing();
}
QRect FavoritesBar::axisRect(const QRect& rectangle)const
{return m_horizontal?QRect(rectangle.y(),rectangle.x(),rectangle.height(),rectangle.width()):rectangle;}
QPoint FavoritesBar::axisPoint(const QPoint& point)const
{return m_horizontal?QPoint(point.y(),point.x()):point;}
QSize FavoritesBar::axisViewportSize()const
{
    if(!m_viewport)return {};
    if(m_horizontal)return QSize(m_viewport->height(),m_viewport->width()-8);
    return QSize(m_viewport->width(),m_viewport->height()-(m_viewport->width()<420?140:84));
}
QString FavoritesBar::leadingSide()const{return m_horizontal?QStringLiteral("top"):QStringLiteral("left");}
QString FavoritesBar::trailingSide()const{return m_horizontal?QStringLiteral("bottom"):QStringLiteral("right");}
int FavoritesBar::thickness() const
{
    return axisRect(placement().geometry).width();
}
void FavoritesBar::constrainGeometry()
{
    updateExpandButton();
    if (!paletteVisible()) { hide(); return; }
    if(!m_viewport||m_hostClosing||!m_floating||m_gesture)return;
    const QScopedValueRollback<bool> applying(m_applying,true);
    const bool initialized=initializeFloatingPosition();
    applyFittedFloatingGeometry(relativeFloatingGeometry());
    if(initialized&&m_writable)m_layoutTimer.start();
}
QRect FavoritesBar::viewportBoundedGeometry(const QRect& geometry)const
{
    if(!m_viewport)return geometry;
    const QRect requested=axisRect(geometry);const QSize area=axisViewportSize();
    const int availableHeight=std::min(1600,std::max(80,area.height()-8));
    const int minimum=std::min(minimumPaletteHeight(),availableHeight);
    const int height=std::clamp(requested.height(),minimum,availableHeight);
    const int cross=thickness();
    return axisRect(QRect(std::clamp(requested.x(),8,std::max(8,area.width()-cross-8)),
        std::clamp(requested.y(),8,std::max(8,area.height()-height)),cross,height));
}
QList<QRect> FavoritesBar::reservedOverlayRects()const
{
    QList<QRect> result;
    if(!m_viewport)return result;
    for(const auto& overlay:m_reservedOverlays){
        if(!overlay||overlay->window()!=m_viewport->window())continue;
        // Deliberately ignore visibility: auto-hidden HUDs still need their
        // space when they reappear. Their owner keeps hidden geometry current.
        const QPoint origin=m_viewport->mapFromGlobal(overlay->mapToGlobal(QPoint(0,0)));
        const QRect rectangle=QRect(origin,overlay->size()).adjusted(-8,-8,8,8).intersected(m_viewport->rect());
        if(!rectangle.isEmpty())result.append(rectangle);
    }
    return result;
}
QRect FavoritesBar::boundedFloatingGeometry(const QRect& geometry)const
{
    if(!m_viewport)return geometry;
    const QRect wanted=axisRect(viewportBoundedGeometry(geometry));
    const QSize area=axisViewportSize();const int bottom=area.height(); // exclusive
    // Preserve every fixed control and one touch-sized part of the scroll
    // viewport. If that cannot fit, hiding is safer than clipping Add/Move.
    const int usableHeight=std::max(80,minimumPaletteHeight()-thickness()+m_pan->width());
    if(area.width()<wanted.width()+16||bottom-8<usableHeight)return {};
    const auto reserved=reservedOverlayRects();
    // The cross-axis position belongs to the user and their edge anchor.
    // Work in vertical coordinates (transposed for a horizontal toolbar):
    // shorten/shift only along the main axis, never search another column/row.
    const int x=wanted.x();
    QList<QPair<int,int>> blocks;
    for(const auto& physical:reserved){
        const QRect rectangle=axisRect(physical);
        if(x>rectangle.right()||wanted.right()<rectangle.left())continue;
        const int first=std::max(8,rectangle.top()),last=std::min(bottom,rectangle.bottom()+1);
        if(first<last)blocks.append(qMakePair(first,last));
    }
    std::sort(blocks.begin(),blocks.end(),[](const auto& left,const auto& right){
        return left.first==right.first?left.second<right.second:left.first<right.first;
    });
    QRect best;
    int bestYDistance=0;
    auto consider=[&](int first,int last){
        const int height=std::min(wanted.height(),last-first);
        if(height<usableHeight)return;
        const int y=std::clamp(wanted.y(),first,last-height);
        const int yDistance=std::abs(y-wanted.y());
        if(best.isEmpty()||height>best.height()||(height==best.height()&&yDistance<bestYDistance)){
            best=QRect(x,y,wanted.width(),height);bestYDistance=yDistance;
        }
    };
    int cursor=8;
    for(const auto& block:blocks){
        if(block.first>cursor)consider(cursor,block.first);
        cursor=std::max(cursor,block.second);
    }
    if(cursor<bottom)consider(cursor,bottom);
    return best.isEmpty()?QRect():axisRect(best);
}
void FavoritesBar::applyFittedFloatingGeometry(const QRect& fitted)
{
    m_noFloatingSpace=fitted.isEmpty();
    if(m_noFloatingSpace){hide();return;}
    setGeometry(fitted);
    setVisible(paletteVisible());raise();
}
bool FavoritesBar::initializeFloatingPosition()
{
    auto& saved=placement();
    if(saved.initialized||!m_viewport||!m_floating||!m_viewport->isVisible())return false;
    const QSize area=axisViewportSize();
    // Startup widgets can still have their constructor's 100x30 size. Require
    // room for the minimum visible rectangle, not for the desired full height:
    // a formerly tall toolbar must also migrate in an ordinary small window.
    if(area.width()<thickness()+16||area.height()<88)return false;
    const QRect legacy=axisRect(viewportBoundedGeometry(saved.geometry));
    const int left=legacy.x(),right=area.width()-legacy.x()-legacy.width();
    saved.anchor=left<right?leadingSide():trailingSide();
    saved.edgeOffset=std::clamp(std::min(left,right),8,100000);
    const int travel=area.height()-legacy.height()-8;
    if(travel>0)saved.ratio=std::clamp(qreal(legacy.y()-8)/travel,qreal(0),qreal(1));
    saved.initialized=true;
    return true;
}
QRect FavoritesBar::relativeFloatingGeometry()const
{
    const auto& saved=placement();
    if(!saved.initialized||!m_viewport)return boundedFloatingGeometry(saved.geometry);
    const QSize area=axisViewportSize();
    const QRect fitted=axisRect(viewportBoundedGeometry(axisRect(QRect(QPoint(8,8),axisRect(saved.geometry).size()))));
    const int travel=std::max(0,area.height()-fitted.height()-8);
    const int x=saved.anchor==leadingSide()?saved.edgeOffset:area.width()-fitted.width()-saved.edgeOffset;
    return boundedFloatingGeometry(axisRect(QRect(x,8+qRound(saved.ratio*travel),fitted.width(),fitted.height())));
}
void FavoritesBar::rememberFloatingGeometry(bool resizeHeight)
{
    if(!m_viewport||!m_floating)return;
    auto& saved=placement();const QSize area=axisViewportSize();const QRect placed=axisRect(geometry());
    if(!resizeHeight){
        const int left=placed.x(),right=area.width()-placed.x()-placed.width();
        saved.anchor=left<right?leadingSide():trailingSide();
        saved.edgeOffset=std::clamp(std::min(left,right),8,100000);
    }
    const int travel=area.height()-placed.height()-8;
    // A small window can leave no travel at all. It must not erase a remembered
    // vertical ratio, nor reduce the desired height during a move-only action.
    if(travel>0)saved.ratio=std::clamp(qreal(placed.y()-8)/travel,qreal(0),qreal(1));
    saved.initialized=true;
    saved.geometry=axisRect(QRect(placed.topLeft(),QSize(thickness(),resizeHeight?placed.height():axisRect(saved.geometry).height())));
}
void FavoritesBar::showDockPreview(const QPointF& global,const QRect& proposed)
{
    m_dockCandidate.clear();
    if(!m_dockPreview||!m_viewport)return;
    const QSize area=m_viewport->size();
    if(area.isEmpty()){hideDockPreview();return;}
    const QPoint pointer=m_viewport->mapFromGlobal(global.toPoint());
    // The existing pair of edges snaps the palette's near edge. To turn the
    // palette, the pointer itself must approach the perpendicular edge.
    int nearest=0;
    const auto consider=[&](const QString& side,int pointerDistance,int paletteDistance,int along){
        const bool horizontal=isHorizontalDock(side);
        const bool sameAxis=horizontal==m_horizontal;
        const int acrossExtent=horizontal?area.height():area.width();
        const int alongExtent=horizontal?area.width():area.height();
        const int allowance=sameAxis&&!m_floating?thickness()+DockSnapDistance:DockSnapDistance;
        if(!dockHostForSide(side)||pointerDistance<-allowance||pointerDistance>acrossExtent+allowance
            ||along<-DockSnapDistance||along>alongExtent+DockSnapDistance
            ||(sameAxis?paletteDistance:pointerDistance)>DockSnapDistance)return;
        const int distance=std::abs(pointerDistance);
        if(m_dockCandidate.isEmpty()||distance<nearest||(distance==nearest&&sameAxis)){
            nearest=distance;
            m_dockCandidate=side;
        }
    };
    consider(QStringLiteral("left"),pointer.x(),proposed.left(),pointer.y());
    consider(QStringLiteral("right"),area.width()-1-pointer.x(),area.width()-1-proposed.right(),pointer.y());
    consider(QStringLiteral("top"),pointer.y(),proposed.top(),pointer.x());
    consider(QStringLiteral("bottom"),area.height()-1-pointer.y(),area.height()-1-proposed.bottom(),pointer.x());
    if(!m_dockCandidate.isEmpty()){
        if(isHorizontalDock(m_dockCandidate)){
            const bool top=m_dockCandidate==QStringLiteral("top");
            const int height=std::min(m_horizontalPlacement.geometry.height(),area.height());
            m_dockPreview->setText(top?QStringLiteral("停靠顶部"):QStringLiteral("停靠底部"));
            m_dockPreview->setGeometry(0,top?0:area.height()-height,area.width(),height);
        }else{
            const bool left=m_dockCandidate==QStringLiteral("left");
            const int width=std::min(m_verticalPlacement.geometry.width(),area.width());
            m_dockPreview->setText(left?QStringLiteral("停靠\n左侧"):QStringLiteral("停靠\n右侧"));
            m_dockPreview->setGeometry(left?0:area.width()-width,0,width,area.height());
        }
    }else if(m_gesture&&!m_gesture->startedFloating){
        m_dockPreview->setText(QStringLiteral("悬浮"));const QRect fitted=boundedFloatingGeometry(proposed);
        if(fitted.isEmpty()){m_dockPreview->hide();return;}m_dockPreview->setGeometry(fitted);
    }
    else{m_dockPreview->hide();return;}
    m_dockPreview->show();m_dockPreview->raise();
}
void FavoritesBar::hideDockPreview()
{
    m_dockCandidate.clear();if(m_dockPreview)m_dockPreview->hide();
}
void FavoritesBar::setLiveThickness(int value)
{
    auto& saved=placement().geometry;
    if(m_horizontal)saved.setHeight(value);else saved.setWidth(value);
    applyToolMetrics();
    placeResizeEdges();
    if(!m_floating)syncDockHosts();
}
void FavoritesBar::resizeAcross(int kind,const QRect& start,int delta)
{
    const QRect original=axisRect(start);
    const int proposed=std::clamp(original.width()+(kind==CrossStartHandle?-delta:delta),
                                  MinFavoritesBarThickness,MaxFavoritesBarThickness);
    const int previous=thickness();
    if(previous==proposed)return;
    const QScopedValueRollback<bool> applying(m_applying,true);
    const QRect before=geometry();
    setLiveThickness(proposed);
    if(!m_floating)return;
    // Keep the opposite edge still. Let the existing layout shorten the long
    // axis if this wider column would overlap the page counter or a corner HUD.
    const int left=kind==CrossStartHandle?original.right()-proposed+1:original.left();
    const QRect requested(left,original.y(),proposed,axisRect(placement().geometry).height());
    const QRect fitted=boundedFloatingGeometry(axisRect(requested));
    if(fitted.isEmpty()){
        setLiveThickness(previous);
        applyFittedFloatingGeometry(before);
    }else applyFittedFloatingGeometry(fitted);
}
void FavoritesBar::rememberCrossAnchor()
{
    if(!m_floating)return;
    const QRect actual=axisRect(geometry());
    const int left=actual.left(),right=axisViewportSize().width()-actual.right()-1;
    auto& saved=placement();
    saved.anchor=left<right?leadingSide():trailingSide();
    saved.edgeOffset=std::clamp(std::min(left,right),8,100000);
    saved.initialized=true;
    // Keep the preferred length and its ratio even if a corner temporarily reduced it.
    saved.geometry.moveTopLeft(geometry().topLeft());
}
void FavoritesBar::handleGesture(int kind,int phase,const QPointF& global)
{
    if(phase==3){
        if(m_gesture){
            const auto gesture=*m_gesture;m_gesture.reset();hideDockPreview();
            QToolButton* handles[]{m_move,m_topResize,m_bottomResize,m_crossStart,m_crossEnd};
            static_cast<GeometryHandle*>(handles[gesture.kind])->cancelContact();
            if(crossHandle(gesture.kind)){
                const QScopedValueRollback<bool> applying(m_applying,true);
                setLiveThickness(axisRect(gesture.geometry).width());
            }
            if(gesture.startedFloating&&m_floating)constrainGeometry();
        }
        return;
    }
    if(phase==2){
        if(!m_gesture||m_gesture->kind!=kind)return;
        // Some devices publish a final position only on release.
        if((global-m_gesture->origin).toPoint().manhattanLength()>=8)handleGesture(kind,1,global);
        if(!m_gesture)return;
        const auto gesture=*m_gesture;
        // Preserve the input receiver until release. Docked drags use a ghost
        // preview so reparenting cannot cancel a mouse, pen or touch sequence.
        m_gesture.reset();const QString candidate=m_dockCandidate;hideDockPreview();
        if(kind==MoveHandle&&gesture.moved){
            if(!candidate.isEmpty()){
                if(gesture.startedFloating)constrainGeometry();
                requestDockPlacement(candidate);
                return;
            }
            if(!gesture.startedFloating){
                applyPlacement(true,m_side);
                const QRect proposed(m_viewport->mapFromGlobal(global.toPoint())-gesture.grabOffset,placement().geometry.size());
                const QScopedValueRollback<bool> applying(m_applying,true);
                const QRect fitted=boundedFloatingGeometry(proposed);
                if(fitted.isEmpty())applyPlacement(false,m_side);
                else{applyFittedFloatingGeometry(fitted);rememberFloatingGeometry(false);}
            }else if(geometry()!=gesture.geometry)rememberFloatingGeometry(false);
        }
        else if(crossHandle(kind)){
            if(gesture.moved && thickness()!=axisRect(gesture.geometry).width())rememberCrossAnchor();
            if(m_floating)constrainGeometry();
        }
        else if(kind!=MoveHandle&&gesture.moved&&geometry()!=gesture.geometry)rememberFloatingGeometry(true);
        recordLayout();return;
    }
    if(m_preferences.pinned||!m_writable||m_hostClosing||!m_viewport)return;
    if(phase==0){
        if(kind!=MoveHandle&&!crossHandle(kind)&&!m_floating)return;
        constrainGeometry();
        // This start snapshot already incorporates the current overlays. A
        // previously queued reflow must not cancel a contact that began later.
        m_reservedGeometry=reservedOverlayRects();m_avoidanceTimer.stop();
        m_layoutTimer.stop();hideDockPreview();
        const int floatingMoveInset=ResizeEdgeHeight+m_move->width()/2+1;
        QRect floatingFit=boundedFloatingGeometry(placement().geometry);
        if(floatingFit.isEmpty())floatingFit=viewportBoundedGeometry(placement().geometry);
        const QPoint offset=m_floating?m_viewport->mapFromGlobal(global.toPoint())-geometry().topLeft()
            :axisPoint(QPoint(thickness()/2,std::max(m_move->width(),axisRect(floatingFit).height()-floatingMoveInset)));
        m_gesture=Gesture{kind,global,geometry(),offset,m_floating,false};return;
    }
    if(!m_gesture||m_gesture->kind!=kind)return;
    const auto start=m_gesture->geometry;const QPoint delta=(global-m_gesture->origin).toPoint();
    if(delta.manhattanLength()>=8)m_gesture->moved=true;
    if(!m_gesture->moved)return;
    if(crossHandle(kind)){
        resizeAcross(kind,start,axisPoint(delta).x());
        return;
    }
    if(kind==MoveHandle){
        const QRect proposed=m_gesture->startedFloating?start.translated(delta)
            :QRect(m_viewport->mapFromGlobal(global.toPoint())-m_gesture->grabOffset,placement().geometry.size());
        if(m_gesture->startedFloating){
            const QRect fitted=boundedFloatingGeometry(proposed);
            // Keep the contact and last safe position while the pointer crosses
            // a blocked column; a later horizontal move can reach a valid one.
            if(!fitted.isEmpty()){const QScopedValueRollback<bool> applying(m_applying,true);applyFittedFloatingGeometry(fitted);}
        }
        showDockPreview(global,proposed);return;
    }
    const int bottom=axisViewportSize().height();const QRect axisStart=axisRect(start);const int movement=axisPoint(delta).y();
    const int minimum=std::min(minimumPaletteHeight(),std::max(80,bottom-8));QRect proposed=axisStart;
    if(kind==BottomHandle)proposed.setHeight(std::clamp(axisStart.height()+movement,minimum,std::max(minimum,bottom-axisStart.top())));
    else{const int end=std::min(axisStart.bottom()+1,bottom);const int top=std::clamp(axisStart.top()+movement,8,std::max(8,end-minimum));proposed.setTop(top);proposed.setBottom(end-1);}
    const QRect fitted=boundedFloatingGeometry(axisRect(proposed));
    if(!fitted.isEmpty()){const QScopedValueRollback<bool> applying(m_applying,true);applyFittedFloatingGeometry(fitted);}
}
void FavoritesBar::keyboardGeometry(int kind,int key,bool accelerated)
{
    if(m_preferences.pinned||!m_writable||m_hostClosing||m_gesture)return;
    if(crossHandle(kind)){
        const int direction=m_horizontal?(key==Qt::Key_Up?-1:key==Qt::Key_Down?1:0):
            (key==Qt::Key_Left?-1:key==Qt::Key_Right?1:0);
        const int previous=thickness();
        if(direction)resizeAcross(kind,geometry(),direction*(accelerated?8:1));
        if(thickness()!=previous){
            rememberCrossAnchor();
            if(m_floating)constrainGeometry();
            m_layoutTimer.start();
        }
        return;
    }
    if(kind!=MoveHandle&&(m_horizontal?(key==Qt::Key_Up||key==Qt::Key_Down):(key==Qt::Key_Left||key==Qt::Key_Right)))return;
    QPointer<QWidget> previousFocus=QApplication::focusWidget();
    const bool startedFloating=m_floating;
    if(!m_floating){
        applyPlacement(true,m_side);
        if(m_noFloatingSpace){
            // An unsuccessful placement retains the old dock rectangle. Do
            // not interpret that rectangle as a floating keyboard position.
            applyPlacement(false,m_side);
            if(previousFocus&&(previousFocus==this||isAncestorOf(previousFocus)))previousFocus->setFocus(Qt::OtherFocusReason);
            return;
        }
    }
    const QRect before=geometry();
    const int step=accelerated?24:8;QRect proposed=before;
    const QPoint delta(key==Qt::Key_Left?-step:key==Qt::Key_Right?step:0,key==Qt::Key_Up?-step:key==Qt::Key_Down?step:0);
    if(kind==MoveHandle)proposed.translate(delta);
    else{
        QRect axis=axisRect(proposed);const int movement=axisPoint(delta).y();
        if(kind==TopHandle)axis.setTop(std::min(axis.bottom()-minimumPaletteHeight()+1,axis.top()+movement));
        else axis.setHeight(std::max(minimumPaletteHeight(),axis.height()+movement));
        proposed=axisRect(axis);
    }
    const QRect fitted=boundedFloatingGeometry(proposed);
    if(fitted.isEmpty()){
        // Reject an unsafe key step instead of hiding a toolbar whose current
        // column still has room. An unsuccessful undock returns to its host.
        if(!startedFloating)applyPlacement(false,m_side);
        else constrainGeometry();
    }else{
        const QScopedValueRollback<bool> applying(m_applying,true);
        applyFittedFloatingGeometry(fitted);
        if(geometry()!=before)rememberFloatingGeometry(kind!=MoveHandle);
    }
    if(previousFocus&&(previousFocus==this||isAncestorOf(previousFocus)))previousFocus->setFocus(Qt::OtherFocusReason);
    if(!fitted.isEmpty())m_layoutTimer.start();
}
FavoritesBarPreferences FavoritesBar::currentLayout()const
{
    auto p=m_preferences;p.visible=requestedVisible();p.floating=m_floating;p.side=m_side;
    p.collapsed = requestedCollapsed();
    p.orientation=m_horizontal?QStringLiteral("horizontal"):QStringLiteral("vertical");
    const auto& vertical=m_verticalPlacement;const auto& horizontal=m_horizontalPlacement;
    // A drag is a preview until release. An unrelated settings snapshot must
    // keep the last committed size if a gesture is still in flight.
    const bool previewing=m_gesture && crossHandle(m_gesture->kind);
    p.verticalThickness=previewing&&!m_horizontal?m_gesture->geometry.width():vertical.geometry.width();
    p.geometry=QRect(std::clamp(vertical.geometry.x(),-100000,100000),std::clamp(vertical.geometry.y(),-100000,100000),p.verticalThickness,std::clamp(vertical.geometry.height(),80,1600));
    p.floatingAnchor=vertical.anchor;p.floatingEdgeOffset=vertical.edgeOffset;
    p.floatingVerticalRatio=vertical.ratio;p.floatingPositionInitialized=vertical.initialized;
    p.horizontalThickness=previewing&&m_horizontal?m_gesture->geometry.height():horizontal.geometry.height();
    p.horizontalGeometry=QRect(std::clamp(horizontal.geometry.x(),-100000,100000),std::clamp(horizontal.geometry.y(),-100000,100000),std::clamp(horizontal.geometry.width(),80,1600),p.horizontalThickness);
    p.horizontalAnchor=horizontal.anchor;p.horizontalEdgeOffset=horizontal.edgeOffset;
    p.horizontalRatio=horizontal.ratio;p.horizontalPositionInitialized=horizontal.initialized;
    return p;
}
void FavoritesBar::recordLayout()
{
    if(m_applying||!m_writable||m_hostClosing||(!isVisible()&&!m_noFloatingSpace))return;const auto p=currentLayout();if(favoritesBarJson(p)!=favoritesBarJson(m_preferences))Q_EMIT barPreferencesEdited(p);
}
bool FavoritesBar::requestedVisible()const{return m_visibilityOverride.value_or(m_preferences.visible);}
bool FavoritesBar::paletteVisible() const
{
    return requestedVisible() && !m_hostClosing && !m_readingFocus && !requestedCollapsed();
}

void FavoritesBar::updateExpandButton()
{
    if (!m_expandButton || !m_viewport) return;
    if (!requestedCollapsed() || !requestedVisible() || m_hostClosing || m_readingFocus) {
        m_expandButton->hide();
        return;
    }
    // A collapsed dock consumes no permanent page space. Use a separate
    // viewport button so resizing it cannot overwrite the expanded geometry.
    const bool leading = (m_floating ? placement().anchor : m_side) == leadingSide();
    m_expandButton->setArrowType(m_horizontal ? (leading ? Qt::DownArrow : Qt::UpArrow)
                                               : (leading ? Qt::RightArrow : Qt::LeftArrow));
    const QRect area = axisRect(m_viewport->rect());
    const auto reserved = reservedOverlayRects();
    const int x = leading ? 4 : area.width() - 48;
    for (int delta = 0; delta <= area.height() / 2; delta += 8) {
        for (int sign : {1, -1}) {
            const QRect candidate = axisRect(QRect(x, (area.height() - 44) / 2 + sign * delta, 44, 44));
            if (!m_viewport->rect().contains(candidate)) continue;
            if (std::any_of(reserved.cbegin(), reserved.cend(), [&](const QRect& r) { return r.intersects(candidate); })) continue;
            m_expandButton->setGeometry(candidate);
            m_expandButton->show();
            m_expandButton->raise();
            return;
        }
    }
    m_expandButton->hide();
}

void FavoritesBar::setReadingFocus(bool focused)
{
    if (m_readingFocus == focused) return;
    if (m_gesture) handleGesture(m_gesture->kind, 3, m_gesture->origin);
    hideDockPreview();
    m_readingFocus = focused;
    syncVisibility();
}

void FavoritesBar::syncVisibility()
{
    m_visibilityAction->setChecked(requestedVisible());
    m_visibilityAction->setEnabled(!m_readingFocus);
    m_collapseAction->setEnabled(requestedVisible() && !m_hostClosing && !m_readingFocus);
    m_collapseAction->setChecked(requestedCollapsed());
    syncDockHosts();
    if (m_floating && paletteVisible()) constrainGeometry();
    else setVisible(paletteVisible());
    updateExpandButton();
    if (isVisible()) raise();
}
void FavoritesBar::setUserVisible(bool visible){if(m_hostClosing)return;m_visibilityOverride=visible;auto candidate=currentLayout();m_layoutTimer.stop();syncVisibility();Q_EMIT barPreferencesEdited(candidate);}
void FavoritesBar::prepareForHostClose(){m_hostClosing=true;m_gesture.reset();hideDockPreview();m_layoutTimer.stop();m_avoidanceTimer.stop();syncDockHosts();updateExpandButton();hide();}
bool FavoritesBar::eventFilter(QObject* watched,QEvent* e)
{
    const auto type=e->type();
    if(type==QEvent::Move||type==QEvent::Resize||type==QEvent::Show||type==QEvent::Hide
        ||type==QEvent::LayoutRequest||type==QEvent::ParentChange||type==QEvent::StyleChange||type==QEvent::FontChange){
        for(const auto& overlay:m_reservedOverlays)if(overlay==watched){scheduleAvoidanceReflow();break;}
    }
    if(m_gesture&&(e->type()==QEvent::ShortcutOverride||e->type()==QEvent::KeyPress)&&static_cast<QKeyEvent*>(e)->key()==Qt::Key_Escape){
        e->accept();
        if(e->type()==QEvent::KeyPress)handleGesture(m_gesture->kind,3,m_gesture->origin);
        return true;
    }
    if(m_gesture&&watched==window()&&e->type()==QEvent::WindowDeactivate)handleGesture(m_gesture->kind,3,m_gesture->origin);
    if(watched==m_scroll->viewport()&&e->type()==QEvent::Wheel){
        const auto* wheel=static_cast<QWheelEvent*>(e);auto* bar=m_horizontal?m_scroll->horizontalScrollBar():m_scroll->verticalScrollBar();
        const auto pixels=wheel->pixelDelta(),angles=wheel->angleDelta();
        const int pixel=m_horizontal&&pixels.x()!=0?pixels.x():pixels.y();
        const int angle=m_horizontal&&angles.x()!=0?angles.x():angles.y();
        const int delta=pixel!=0?pixel:qRound(angle*bar->singleStep()/120.0);bar->setValue(bar->value()-delta);e->accept();return true;
    }
    if(watched==m_viewport&&!m_applying&&(e->type()==QEvent::Resize||e->type()==QEvent::Show)){
        // A resize changes the drag coordinate space. Cancel an active contact
        // and reflow its last committed position rather than saving a jump.
        if(m_gesture&&!(crossHandle(m_gesture->kind)&&!m_floating))handleGesture(m_gesture->kind,3,m_gesture->origin);
        constrainGeometry();
    }
    return QWidget::eventFilter(watched,e);
}
bool FavoritesBar::event(QEvent* e)
{
    const auto type=e->type();const bool result=QWidget::event(e);
    if(type==QEvent::Resize)placeResizeEdges();
    if(m_scroll&&(type==QEvent::PaletteChange||type==QEvent::ApplicationPaletteChange)){m_pan->setIcon(uiIcon(QStringLiteral("hand"),palette()));m_select->setIcon(uiIcon(m_lassoSelection?QStringLiteral("lasso"):QStringLiteral("select"),palette()));m_selectMore->setIcon(uiIcon(QStringLiteral("ellipsis"),palette()));m_add->setIcon(uiIcon(QStringLiteral("plus"),palette()));m_move->setIcon(uiIcon(QStringLiteral("move"),palette()));rebuild();}return result;
}
void FavoritesBar::closeEvent(QCloseEvent* e){if(!m_hostClosing)setUserVisible(false);e->accept();}
}
