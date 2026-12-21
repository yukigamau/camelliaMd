module;
#include <QtWidgets/QtWidgets>

export module cam.ui:popup_glass;
export import :backdrop;
export import :theme;

export {
// Only sample our own window, once when opening the popup. The cached surface
// does not need to be blurred again on every hover or scroll.
class PopupGlass final:public QObject {
    QWidget* host;
    bool preparing=false;
public:
    static QPixmap capture(QWidget* host,QWidget* w){
        const bool light=host->property("lightUI").toBool();
        auto area=QRect(host->mapFromGlobal(w->mapToGlobal(QPoint())),w->size()).intersected(host->rect());
        Backdrop glass;
        glass.light=light;
        if(!area.isEmpty()) glass.image=host->grab(area).toImage();
        QPixmap result(w->size());
        result.fill(light?QColor("#eef2f6"):QColor("#222226"));
        QPainter p(&result);
        if(!glass.image.isNull()){
            glass.prepare(w->size(),0);
            p.drawImage(QPoint(),glass.frost);
        }
        p.fillRect(w->rect(),light?QColor(255,255,255,58):QColor(15,15,18,58));
        p.end();
        return result;
    }
    explicit PopupGlass(QWidget* owner):QObject(owner),host(owner){
        qApp->installEventFilter(this);
    }
    bool eventFilter(QObject* obj,QEvent* e) override{
        if((e->type()!=QEvent::Show&&e->type()!=QEvent::Paint)||!obj->isWidgetType()) return false;
        auto w=static_cast<QWidget*>(obj);
        if(!w->isWindow()||w->windowType()!=Qt::Popup) return false;
        if(e->type()==QEvent::Paint){
            if(w->property("glassOwner").value<QObject*>()==host){
                QPainter p(w);
                p.drawPixmap(w->rect(),w->property("glassImage").value<QPixmap>());
            }
            return false;
        }
        if(preparing||!host->isVisible()||w->size().isEmpty()) return false;
        auto parent=w->parentWidget();
        // A submenu is a second top-level window. Follow its popup
        // parents across window boundaries to the owning editor.
        if(parent){
            auto ancestor=parent;
            while(ancestor&&ancestor!=host&&ancestor->property("glassOwner").value<QObject*>()!=host)
                ancestor=ancestor->parentWidget();
            if(!ancestor) return false;
        }
        if(!parent&&qApp->activeWindow()!=host) return false;
        if(!qobject_cast<QMenu*>(w)&&!qobject_cast<QAbstractItemView*>(w)&&!w->findChild<QAbstractItemView*>()) return false;
        QScopedValueRollback<bool> guard(preparing,true);
        const bool light=host->property("lightUI").toBool();
        auto result=capture(host,w);
        w->setProperty("glassOwner",QVariant::fromValue<QObject*>(host));
        w->setProperty("glassImage",result);
        auto style=theme::style(R"(
            QMenu,QAbstractItemView,QFrame,QAbstractItemView QWidget {
                background:transparent;color:#ffffff;outline:none;
                selection-background-color:#344d68;selection-color:#ffffff;}
            QMenu,QAbstractItemView {border:1px solid #383838;}
            QMenu {padding:5px;}
            QMenu::item {padding:7px 28px;}
            QMenu::item:disabled {color:#9a9a9a;}
            QMenu::separator {height:1px;background:#383838;margin:4px 6px;}
            QMenu::item:selected,QAbstractItemView::item:selected {background:#344d68;color:#ffffff;}
        )",light);
        auto accent=QColor(host->property("accent").toString());
        if(!accent.isValid()) accent=theme::rose;
        auto text=accent.lightness()>140?"#171717":"#ffffff";
        style+=QString("QAbstractItemView {selection-background-color:%1;selection-color:%2;}"
                       "QAbstractItemView::item:selected,QMenu::item:selected {background:%1;color:%2;}")
                       .arg(accent.name(),text);
        if(w->styleSheet()!=style) w->setStyleSheet(style);
        return false;
    }
};
}
