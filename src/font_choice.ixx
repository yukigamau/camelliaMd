module;
#include <QtWidgets/QtWidgets>

export module cam.ui:font_choice;
export import :scrollbar;

export {
class FontChoice final:public QFontComboBox {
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
