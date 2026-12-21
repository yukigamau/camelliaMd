module;
#include <QtWidgets/QtWidgets>

export module cam.ui:scrollbar;

export {
// Keep QScrollBar's native input, hit testing and accessibility.
class EditorScrollBar final : public QScrollBar {
public:
    explicit EditorScrollBar(QWidget* parent):QScrollBar(Qt::Vertical,parent),editor(parent) {
        setMouseTracking(true);
        setStyleSheet(R"(
            QScrollBar:vertical { width:15px; margin:15px 0; border:0; background:transparent; }
            QScrollBar::handle:vertical { min-height:30px; background:transparent; }
            QScrollBar::sub-line:vertical { subcontrol-origin:margin;subcontrol-position:top;height:15px; }
            QScrollBar::add-line:vertical { subcontrol-origin:margin;subcontrol-position:bottom;height:15px; }
        )");
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QStyleOptionSlider o;
        initStyleOption(&o);
        QPainter g(this);
        auto surface=editor->property("glassImage").value<QPixmap>();
        auto owner=editor;
        if(surface.isNull()){
            owner=window();
            surface=owner->property("glassImage").value<QPixmap>();
        }
        if(!surface.isNull()) g.drawPixmap(-mapTo(owner,QPoint()),surface);
        g.setRenderHint(QPainter::Antialiasing);
        g.setPen(Qt::NoPen);
        // Derive all shades from the live editor palette, including hover/press.
        const auto colors=editor->palette();
        const auto paper=colors.color(QPalette::Base);
        const auto ink=colors.color(QPalette::Text);
        auto shade=[&](double amount){
            return QColor::fromRgbF(
                paper.redF()+(ink.redF()-paper.redF())*amount,
                paper.greenF()+(ink.greenF()-paper.greenF())*amount,
                paper.blueF()+(ink.blueF()-paper.blueF())*amount);
        };

        auto area=[&](QStyle::SubControl sc){
            return style()->subControlRect(QStyle::CC_ScrollBar,&o,sc,this);
        };
        auto active=[&](QStyle::SubControl sc){return underMouse()&&area(sc).contains(mapFromGlobal(QCursor::pos()));};
        QRectF thumb=area(QStyle::SC_ScrollBarSlider).adjusted(3,2,-3,-2);
        g.setBrush(shade(isSliderDown() ? .58 : active(QStyle::SC_ScrollBarSlider) ? .44 : .27));
        g.drawRoundedRect(thumb,thumb.width()/2,thumb.width()/2);
        for(auto sc:{QStyle::SC_ScrollBarSubLine,QStyle::SC_ScrollBarAddLine}){
            const auto c=QRectF(area(sc)).center();
            const double sign=sc==QStyle::SC_ScrollBarSubLine?-1:1;
            g.setBrush(shade(active(sc) ? .68 : .39));
            g.drawPolygon(QPolygonF{c+QPointF(-4,-sign*2),c+QPointF(4,-sign*2),c+QPointF(0,sign*3)});
        }
    }
private:
    QWidget* editor;
};
}
