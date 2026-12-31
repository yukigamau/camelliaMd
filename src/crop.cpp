#include "crop.h"
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>

namespace {
class Crop : public QWidget {
public:
    QImage image;
    QRectF selection;
    QPointF grabOffset;
    bool dragging=false;
    QSlider *zoom=nullptr;
    QRectF bounds() const {
        QSizeF extent=image.size();
        extent.scale(size()-QSize(24,24),Qt::KeepAspectRatio);
        return QRectF((width()-extent.width())/2,(height()-extent.height())/2,extent.width(),extent.height());
    }
    QRectF frame() const {
        auto r=bounds();
        return QRectF(r.x()+selection.x()*r.width(),r.y()+selection.y()*r.height(),
                      selection.width()*r.width(),selection.height()*r.height());
    }
    void place(QPointF center) {
        selection.moveLeft(qBound(0.,center.x()-selection.width()/2,1.-selection.width()));
        selection.moveTop(qBound(0.,center.y()-selection.height()/2,1.-selection.height()));
        update();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(),QColor("#15171a"));
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(bounds(),image);
        auto box=frame();
        QPainterPath mask;
        mask.addRect(bounds()); mask.addRect(box);
        p.fillPath(mask,QColor(0,0,0,155));
        p.setPen(QPen(Qt::white,2)); p.drawRect(box);
        p.setPen(QColor(255,255,255,120));
        for(int i:{1,2}){
            auto x=box.left()+box.width()*i/3, y=box.top()+box.height()*i/3;
            p.drawLine(QPointF(x,box.top()),QPointF(x,box.bottom()));
            p.drawLine(QPointF(box.left(),y),QPointF(box.right(),y));
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(e->button()!=Qt::LeftButton) return;
        dragging=true;
        grabOffset=frame().contains(e->position()) ? e->position()-frame().center() : QPointF();
        mouseMoveEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(!dragging) return;
        auto r=bounds();
        auto c=e->position()-grabOffset-r.topLeft();
        place({c.x()/r.width(),c.y()/r.height()});
    }
    void mouseReleaseEvent(QMouseEvent*) override {dragging=false;}
    void wheelEvent(QWheelEvent *e) override {zoom->setValue(zoom->value()+e->angleDelta().y()/12);}
};
}
bool chooseCrop(QWidget *owner,const QString &file,QRectF &selection, QSlider *scale){
    QDialog dialog(owner);
    dialog.setProperty("accent", owner->window()->property("accent"));
    scale->setParent(&dialog);
    scale->setObjectName("cropZoom");
    dialog.setWindowTitle(uiText("裁剪背景"));
    auto layout=new QVBoxLayout(&dialog);
    auto canvas=new Crop;
    layout->addWidget(canvas,1);
    QImageReader reader(file);
    reader.setAutoTransform(true);
    auto size=reader.size();
    if(size.width()>4096 || size.height()>4096) reader.setScaledSize(size.scaled(4096,4096,Qt::KeepAspectRatio));
    canvas->image=reader.read();
    if(canvas->image.isNull()){
        QMessageBox::warning(owner,uiText("背景图片"),uiText("无法读取图片。"));
        return false;
    }
    canvas->setCursor(Qt::SizeAllCursor);
    canvas->setMinimumSize(300,180);
    canvas->zoom=scale;
    scale->setRange(100,800);
    auto full=QSizeF(owner->window()->size()).scaled(canvas->image.size(),Qt::KeepAspectRatio);
    QSizeF base(full.width()/canvas->image.width(),full.height()/canvas->image.height());
    canvas->selection=selection.isValid()?selection:QRectF(0,0,1,1);
    auto adjust=[=](int n){
        auto center=canvas->selection.center();
        canvas->selection.setSize(base*(100./n));
        canvas->place(center);
    };
    scale->setValue(qRound(100*base.width()/canvas->selection.width()));
    adjust(scale->value());
    QObject::connect(scale,&QSlider::valueChanged,canvas,adjust);
    layout->addWidget(new QLabel(uiText("拖动选框，滚轮缩放")));
    layout->addWidget(scale);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(uiText("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(uiText("取消"));
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons->addButton(uiText("重置"),QDialogButtonBox::ResetRole),&QPushButton::clicked,canvas,[=]{
        scale->setValue(100);
        canvas->place({.5,.5});
    });
    dialog.resize(720,520);
    if(dialog.exec()!=QDialog::Accepted) return false;
    selection=canvas->selection;
    return true;
}
