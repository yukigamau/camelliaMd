module;
#include <QtWidgets/QtWidgets>

export module cam.ui:reading;
export import :app_resources;
export import :scrollbar;

export {
inline bool writeJson(const QString& file,const QJsonObject& object){
    QSaveFile out(file);
    auto data=QJsonDocument(object).toJson();
    return out.open(QIODevice::WriteOnly)&&out.write(data)==data.size()&&out.commit();
}
inline QJsonObject readJson(const QString& file){
    QFile input(file);
    if(!input.open(QIODevice::ReadOnly)||input.size()>16777216) return {};
    return QJsonDocument::fromJson(input.readAll()).object();
}
struct Visit {
    QString path;
    QDateTime closed;
    int block=0,line=0;
    bool starred=false;
    QString when() const{
        auto seconds=closed.secsTo(QDateTime::currentDateTimeUtc());
        if(seconds<60) return "刚刚";
        if(seconds<3600) return QString("%1 分钟前").arg(seconds/60);
        return closed.toLocalTime().toString("yyyy-MM-dd HH:mm");
    }
};
struct Reading {
    QHash<QString,Visit> entries;
    static QString key(const QString& p){return QDir::cleanPath(QFileInfo(p).absoluteFilePath()).toCaseFolded();}
    bool save(const QString& file) const{
        QJsonArray rows;
        for(const auto& v:entries)
            rows.append(QJsonObject{{"path",v.path},{"closed",v.closed.toUTC().toString(Qt::ISODateWithMs)},
                         {"block",v.block},{"line",v.line},{"favorite",v.starred}});
        return writeJson(file,{{"format","camellia.history.1"},{"entries",rows}});
    }
    bool load(const QString& file,bool merge=false){
        const auto data=readJson(file);
        if(data["format"]!="camellia.history.1"||!data["entries"].isArray()) return false;
        Reading next;
        if(merge) next=*this;
        for(auto item:data["entries"].toArray()){
            auto o=item.toObject();
            Visit v{QDir::fromNativeSeparators(o["path"].toString()),QDateTime::fromString(o["closed"].toString(),Qt::ISODateWithMs),
                    o["block"].toInt(-1),o["line"].toInt(-1),o["favorite"].toBool()};
            if(!QDir::isAbsolutePath(v.path)||v.path.startsWith(':')||!v.closed.isValid()||v.block<0||v.line<0||!o["favorite"].isBool()) return false;
            auto& old=next.entries[key(v.path)];
            bool star=old.starred||v.starred;
            if(!old.closed.isValid()||old.closed<v.closed) old=v;
            old.starred=star;
        }
        *this=std::move(next);
        return true;
    }
};
class RecentDelegate final:public QStyledItemDelegate {
    QTreeWidget* tree;
public:
    int hovered=-1;
    explicit RecentDelegate(QTreeWidget* view):QStyledItemDelegate(view),tree(view){
        tree->viewport()->installEventFilter(this);
    }
    bool eventFilter(QObject*,QEvent* event) override{
        if(event->type()==QEvent::MouseMove||event->type()==QEvent::Leave){
            auto row=event->type()==QEvent::Leave?-1:tree->indexAt(static_cast<QMouseEvent*>(event)->position().toPoint()).row();
            if(row!=hovered){hovered=row;tree->viewport()->update();}
        }
        return false;
    }
    void paint(QPainter* p,const QStyleOptionViewItem& option,const QModelIndex& index) const override{
        auto area=option.rect;
        auto ink=tree->palette().color(QPalette::Text);
        auto muted=ink;muted.setAlpha(180);
        auto accent=QColor(tree->window()->property("accent").toString());
        if(!accent.isValid()) accent=ink.lightness()>128?QColor("#91b9eb"):QColor("#185792");
        const bool hover=index.row()==hovered;
        p->save();
        p->setClipRect(area);
        auto border=ink;border.setAlpha(65);
        if(hover){
            auto wash=ink;wash.setAlpha(20);
            p->fillRect(area,wash);
            p->setPen(border);
            p->drawLine(area.topLeft(),area.topRight());
            if(index.column()==0) p->drawLine(area.topLeft(),area.bottomLeft());
            if(index.column()==2) p->drawLine(area.topRight(),area.bottomRight());
        }
        p->setPen(border);p->drawLine(area.bottomLeft(),area.bottomRight());
        auto text=index.data().toString();
        auto font=option.font;
        if(index.column()==0){
            QFileInfo file(index.data(Qt::UserRole).toString());
            auto icon=isMarkdownFile(file.fileName())?markdownIcon():QFileIconProvider().icon(QFileIconProvider::File);
            icon.paint(p,QRect(area.left()+10,area.center().y()-14,28,28));
            area.adjust(50,9,-8,-9);
            p->setPen(ink);font.setBold(true);p->setFont(font);
            p->drawText(area,Qt::AlignLeft|Qt::AlignTop,p->fontMetrics().elidedText(file.fileName(),Qt::ElideMiddle,area.width()));
            font=option.font;
            font.setPointSizeF(qMax(8.,font.pointSizeF()-1));
            p->setFont(font);p->setPen(muted);
            p->drawText(area,Qt::AlignLeft|Qt::AlignBottom,p->fontMetrics().elidedText(file.absolutePath().replace("/","  »  "),Qt::ElideMiddle,area.width()));
        }else if(index.column()==1){
            if(hover||text=="★"||option.state&QStyle::State_HasFocus){
                font.setPixelSize(22);p->setFont(font);p->setPen(text=="★"?accent:ink);
                p->drawText(area,Qt::AlignCenter,text);
            }
        }else{
            p->setPen(muted);p->drawText(area,Qt::AlignLeft|Qt::AlignVCenter,text);
        }
        p->restore();
    }
};
inline QWidget* historyPanel(Reading* history,std::function<void(QString)> open){
    auto panel=new QWidget;
    auto layout=new QVBoxLayout(panel);
    auto tools=new QHBoxLayout;
    layout->addLayout(tools);
    auto clear=new QPushButton("清空历史记录");
    auto importBtn=new QPushButton("导入历史记录");
    auto exportBtn=new QPushButton("导出历史记录");
    for(auto b:{clear,importBtn,exportBtn}) tools->addWidget(b);
    tools->addStretch();
    auto tabs=new QTabBar;
    tabs->addTab("最近");tabs->addTab("收藏夹");
    tabs->setExpanding(false);tabs->setDrawBase(false);
    layout->addWidget(tabs);
    auto tree=new QTreeWidget;
    tree->setObjectName("recentFiles");
    tree->setItemDelegate(new RecentDelegate(tree));
    tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    tree->viewport()->setAttribute(Qt::WA_Hover);
    tree->viewport()->setCursor(Qt::PointingHandCursor);
    tree->setRootIsDecorated(false);tree->setMouseTracking(true);
    tree->setVerticalScrollBar(new EditorScrollBar(tree));
    tree->setHeaderLabels({"名称","","上次关闭日期"});
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    tree->setColumnWidth(1,50);tree->setColumnWidth(2,170);
    tree->setSelectionMode(QAbstractItemView::NoSelection);
    tree->setTextElideMode(Qt::ElideMiddle);
    layout->addWidget(tree,1);
    auto refresh=[=]{
        tree->clear();
        auto sorted=history->entries.values();
        std::sort(sorted.begin(),sorted.end(),[](const Visit& a,const Visit& b){return a.closed>b.closed;});
        for(const auto& v:sorted){
            if(tabs->currentIndex()&&!v.starred) continue;
            QFileInfo f(v.path);
            auto row=new QTreeWidgetItem(tree,{f.fileName()+"\n"+QDir::toNativeSeparators(f.absolutePath()),v.starred?"★":"☆",v.when()});
            row->setData(0,Qt::UserRole,v.path);

            row->setToolTip(0,QDir::toNativeSeparators(v.path));row->setToolTip(1,v.starred?"取消收藏":"收藏");
            row->setToolTip(2,v.closed.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"));
            row->setSizeHint(0,{0,qMax(60,tree->fontMetrics().height()*2+16)});
        }
    };
    QObject::connect(tabs,&QTabBar::currentChanged,panel,refresh);
    auto activate=[=](QTreeWidgetItem* row,int col){
        QString file=row->data(0,Qt::UserRole).toString();
        if(col!=1){open(file);return;}
        auto& v=history->entries[Reading::key(file)];
        v.starred=!v.starred;
        refresh();
    };
    QObject::connect(tree,&QTreeWidget::itemClicked,panel,activate);
    new QShortcut(QKeySequence(Qt::Key_Return),tree,[=]{
        if(auto row=tree->currentItem()) activate(row,tree->currentColumn());
    },Qt::WidgetWithChildrenShortcut);
    QObject::connect(clear,&QPushButton::clicked,panel,[=]{
        if(QMessageBox::question(panel,"清空历史记录","清空所有阅读位置和收藏？文档不会被删除。")==QMessageBox::Yes){
            history->entries.clear();refresh();
        }
    });
    for(bool writing:{true,false}) QObject::connect(writing?exportBtn:importBtn,&QPushButton::clicked,panel,[=]{
        auto file=writing?QFileDialog::getSaveFileName(panel,"导出历史记录","history.json","JSON (*.json)"):
                          QFileDialog::getOpenFileName(panel,"导入历史记录",{},"JSON (*.json)");
        if(file.isEmpty()) return;
        if(!(writing?history->save(file):history->load(file,true))) QMessageBox::warning(panel,"历史记录","读写失败或文件格式错误。");
        else refresh();
    });
    refresh();
    return panel;
}
}
