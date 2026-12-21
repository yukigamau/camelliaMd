module;
#include <QtWidgets/QtWidgets>

export module cam.ui:files_view;
export import :app_resources;
export import :scrollbar;

export {
// Resolve shell icons only for rows that are actually painted.
class FileIcons final: public QStyledItemDelegate {
    mutable QFileIconProvider provider;
    mutable QCache<QString,QIcon> cache{256};
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem* opt,const QModelIndex& idx) const override{
        QStyledItemDelegate::initStyleOption(opt,idx);
        if(!opt->icon.isNull()) return;
        QFileInfo info(idx.data(Qt::UserRole).toString());
        auto key=info.filePath();
        if(!cache.contains(key)){
            auto icon=provider.icon(info);
            if(icon.isNull()) icon=provider.icon(info.isDir()?QFileIconProvider::Folder:QFileIconProvider::File);
            cache.insert(key,new QIcon(icon));
        }
        opt->icon=*cache.object(key);
        opt->features|=QStyleOptionViewItem::HasDecoration;
        opt->decorationSize={20,20};
    }
};

class FilesView final:public QListWidget {
    QString directory,document;
public:
    std::function<void(QString)> open;
    FilesView(){
        setObjectName("folderFiles");
        setIconSize({20,20});
        setUniformItemSizes(true);
        setMouseTracking(true);
        setItemDelegate(new FileIcons(this));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBar(new EditorScrollBar(this));
        setTextElideMode(Qt::ElideMiddle);
        setStyleSheet("QListWidget::item {padding:6px;} QListWidget::item:hover {background:rgba(128,140,155,45);} QListWidget::item:selected {background:rgba(128,140,155,80);}");
        connect(this,&QListWidget::itemActivated,this,[this](QListWidgetItem* item){
            auto path=item->data(Qt::UserRole).toString();
            if(QFileInfo(path).isDir()){directory=path;populate();}
            else if(open&&path!=document) open(path);
        });
    }
    void setDocument(QString file){
        if(file==document&&!directory.isEmpty()) return;
        document=file;
        directory=file.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation):QFileInfo(file).absolutePath();
        if(isVisible()) populate();
    }
    void showEvent(QShowEvent* e) override{
        QListWidget::showEvent(e);
        populate();
    }
    void populate(){
        clear();
        QDir dir(directory);
        auto add=[&](QString label,QString path,bool md){
            auto row=new QListWidgetItem(md?markdownIcon():QIcon(),label,this);
            row->setData(Qt::UserRole,path);
            row->setToolTip(QDir::toNativeSeparators(path));
            if(path==document) setCurrentItem(row);
            return row;
        };
        QDir parent(dir);
        bool up=parent.cdUp();
        auto first=add("..",parent.absolutePath(),false);
        if(!up) first->setFlags(Qt::NoItemFlags);
        const auto entries=dir.entryInfoList(QDir::AllEntries|QDir::NoDotAndDotDot,QDir::Name|QDir::IgnoreCase);
        for(bool markdown:{true,false}){
            for(const auto& info:entries){
                bool md=isMarkdownFile(info.fileName())&&info.isFile();
                if(markdown==md) add(info.fileName(),info.absoluteFilePath(),md);
            }
        }
        scrollToTop();
    }
};
}
