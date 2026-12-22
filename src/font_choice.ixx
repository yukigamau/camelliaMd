module;
#include <QtWidgets/QtWidgets>

export module cam.ui:font_choice;
export import :scrollbar;

export {
class FontChoice final:public QFontComboBox {
    void paintEvent(QPaintEvent* event) override{
        QFontComboBox::paintEvent(event);
        QStyleOptionComboBox option;initStyleOption(&option);
        auto rect=style()->subControlRect(QStyle::CC_ComboBox,&option,QStyle::SC_ComboBoxArrow,this);
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        QPen pen(palette().color(isEnabled()?QPalette::Active:QPalette::Disabled,QPalette::Text));
        pen.setWidthF(1.25);pen.setCapStyle(Qt::RoundCap);pen.setJoinStyle(Qt::RoundJoin);p.setPen(pen);
        QPointF center=rect.isValid()?QPointF(rect.center()):QPointF(width()-12,height()/2);
        QPolygonF arrow;arrow<<center+QPointF(-4,-2)<<center+QPointF(0,2)<<center+QPointF(4,-2);p.drawPolyline(arrow);
    }
    bool eventFilter(QObject* obj,QEvent* event) override{
        if(obj==lineEdit()&&event->type()==QEvent::MouseButtonRelease&&
                static_cast<QMouseEvent*>(event)->button()==Qt::LeftButton){
            QTimer::singleShot(0,this,[this]{
                if(!lineEdit()->hasFocus()) return;
                auto search=completer();
                search->setCompletionPrefix({});
                search->complete();
                int index=currentIndex();
                if(index>=0){
                    auto list=search->popup();
                    list->setCurrentIndex(list->model()->index(index,0));
                    list->scrollTo(list->currentIndex(),QAbstractItemView::PositionAtCenter);
                }
            });
        }
        return QFontComboBox::eventFilter(obj,event);
    }
public:
    FontChoice(){
        setEditable(true);
        setStyleSheet("QFontComboBox::drop-down{background:transparent;border:none;width:24px;} QFontComboBox::down-arrow{image:none;width:12px;height:9px;} QFontComboBox:disabled{color:#888;} QFontComboBox QLineEdit{border:none;background:transparent;}");
        setInsertPolicy(NoInsert);
        setMaxVisibleItems(12);
        setSizeAdjustPolicy(AdjustToMinimumContentsLengthWithIcon);
        setMinimumContentsLength(15);
        setMaximumWidth(520);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        auto search=new QCompleter(model(),this);
        search->setCaseSensitivity(Qt::CaseInsensitive);
        search->setFilterMode(Qt::MatchContains);
        search->setCompletionMode(QCompleter::PopupCompletion);
        setCompleter(search);
        lineEdit()->installEventFilter(this);
        for(auto list:{view(),search->popup()}){
            list->setVerticalScrollBar(new EditorScrollBar(list));
            list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        }
        connect(lineEdit(),&QLineEdit::editingFinished,this,[this]{
            auto n=findText(currentText(),Qt::MatchFixedString);
            if(n>=0) setCurrentIndex(n);
            else setEditText(itemText(currentIndex()));
        });
    }
    void showPopup() override{
        auto popup=view()->window();
        if(popup!=window()) popup->setFixedWidth(width());
        QFontComboBox::showPopup();
        popup=view()->window();
        if(popup!=window()){
            popup->setFixedWidth(width());
            popup->move(mapToGlobal(QPoint()).x(),popup->y());
        }
    }
    void resizeEvent(QResizeEvent* e) override{
        QFontComboBox::resizeEvent(e);
        if(completer()) completer()->popup()->setFixedWidth(width());
    }
};
}
