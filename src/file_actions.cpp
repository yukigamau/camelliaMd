module;
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include <md4c.h>
#include <qt_windows.h>

module cam.ui;
import cam.document;
import cam.markdown;

namespace {
using E=cam::Encoding;
const QStringList encodings{"自动","UTF-8","UTF-8 BOM","UTF-16 LE","UTF-16 BE","GB18030","GBK","Big5","Windows-1252"};
class CodecList final:public QListWidget {
public:
    using QListWidget::QListWidget;
    void paintEvent(QPaintEvent* e) override{
        {QPainter p(viewport());p.drawPixmap(0,0,property("glassImage").value<QPixmap>());}
        QListWidget::paintEvent(e);
    }
};
}
void Window::buildStatusBar(){
    statusBar()->addPermanentWidget(new QLabel("Markdown"));
    auto button=[this](QString label,QString id){
        auto b=new QToolButton;
        b->setObjectName(id);b->setText(label);b->setCursor(Qt::PointingHandCursor);
        statusBar()->addPermanentWidget(b);
        return b;
    };
    encodingButton=button("UTF-8","encoding");
    connect(encodingButton,&QToolButton::clicked,this,[this]{pickEncoding();});
    auto less=button("−","zoomOut");
    auto slider=new appearance::BrightnessSlider;
    slider->setObjectName("zoomSlider");
    slider->setMinimumHeight(0);slider->setFixedSize(122,20);
    slider->setRange(50,250);slider->setValue(100);
    statusBar()->addPermanentWidget(slider);
    auto more=button("＋","zoomIn");
    auto percent=button("100%","zoomPercent");
    percent->setMinimumWidth(60);
    percent->setToolTip("输入缩放比例或恢复 100%   Ctrl+0");
    connect(less,&QToolButton::clicked,this,[this]{edit->setZoom(edit->zoomPercent()-10);});
    connect(more,&QToolButton::clicked,this,[this]{edit->setZoom(edit->zoomPercent()+10);});
    connect(slider,&QSlider::valueChanged,edit,&Editor::setZoom);
    edit->zoomChanged=[slider,percent](int n){slider->setValue(n);percent->setText(QString::number(n)+"%");};
    connect(percent,&QToolButton::clicked,this,[this,percent]{
        QMenu pop(this);
        auto field=new QSpinBox;
        field->setObjectName("customZoom");
        field->setRange(50,250);field->setSuffix("%");field->setValue(edit->zoomPercent());
        field->setKeyboardTracking(false);
        field->setStyleSheet("QSpinBox{background:transparent;border:1px solid "+property("accent").toString()+";padding:6px;}");
        auto item=new QWidgetAction(&pop);item->setDefaultWidget(field);pop.addAction(item);
        pop.addAction("恢复 100%",this,[this]{edit->setZoom(100);});
        connect(field,&QSpinBox::valueChanged,edit,&Editor::setZoom);
        connect(field,&QSpinBox::editingFinished,&pop,&QMenu::close);
        QTimer::singleShot(0,field,[field]{field->setFocus();field->selectAll();});
        pop.exec(percent->mapToGlobal(QPoint(percent->width()-pop.sizeHint().width(),-pop.sizeHint().height())));
    });
}
void Window::updateAccess(){
    auto attrs=GetFileAttributesW(path.toStdWString().c_str());
    edit->setReadOnly(!path.isEmpty()&&attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_READONLY));
    encodingButton->setText(encodings[int(file.encoding)]);
}
void Window::endPicker(){
    if(!encodingList) return;
    encodingList->hide();encodingList->deleteLater();encodingList=nullptr;
    QSignalBlocker block(caption->search);
    caption->search->setText(savedSearch);caption->search->setPlaceholderText(savedHint);
    caption->skip->setVisible(true);
}
void Window::filterEncoding(){
    int first=-1;
    for(int i=0;i<encodingList->count();++i){
        auto item=encodingList->item(i);
        item->setHidden(!item->text().contains(caption->search->text(),Qt::CaseInsensitive));
        if(!item->isHidden()&&first<0) first=i;
    }
    encodingList->setCurrentRow(first);
}
void Window::pickEncoding(int mode){
    endPicker();
    auto input=caption->search;
    savedSearch=input->text();savedHint=input->placeholderText();
    searchDelay.stop();
    auto list=encodingList=new CodecList(this);
    list->setObjectName("encodingOptions");
    list->setProperty("mode",mode);
    list->setFocusPolicy(Qt::NoFocus);
    list->setVerticalScrollBar(new EditorScrollBar(list));
    caption->skip->setVisible(false);input->clear();
    input->setPlaceholderText(mode==3?"选择 Tab 转换方式":mode==0?"选择操作":mode==1?"选择重新打开的编码":"选择保存编码");
    if(!mode){
        list->addItems({tr("通过编码重新打开"),tr("通过编码保存")});
        if(path.isEmpty()) list->item(0)->setFlags(Qt::NoItemFlags);
    }else if(mode==3)list->addItems({"正文开头 Tab → 四个空格","正文开头四个空格 → Tab","正文中间和末尾 Tab → &#9;","代码块开头 Tab → 四个空格","代码块开头四个空格 → Tab"});
    else list->addItems(encodings.mid(1));
    QColor accent(property("accent").toString());
    list->setStyleSheet(QString("QListWidget{background:transparent;color:%1;border:1px solid %2;outline:0;}"
        "QListWidget::item{padding:8px;} QListWidget::item:selected{background:%2;color:%3;}"
        "QListWidget::item:disabled{color:#888;}").arg(background.light?"#222":"#eee",accent.name(),accent.lightness()>140?"#151515":"white"));
    int width=qMax(input->width(),220);
    auto origin=input->mapTo(this,QPoint(0,input->height()+3));
    if(!input->isVisible()){input->setGeometry((this->width()-width)/2,5,width,30);input->show();input->raise();origin=input->mapTo(this,QPoint(0,33));}
    list->ensurePolished();
    int required=list->count()*(list->sizeHintForRow(0)+1)+6;
    list->setGeometry(origin.x(),origin.y(),width,qMin(height()-origin.y()-12,required));
    if(required<=height()-origin.y()-12) list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setProperty("glassImage",PopupGlass::capture(this,list));
    list->setCurrentRow(!mode&&path.isEmpty()?1:0);
    connect(list,&QListWidget::itemClicked,this,[this]{acceptEncoding();});
    list->show();list->raise();input->setFocus();
}
void Window::acceptEncoding(){
    if(!encodingList||!encodingList->currentItem()||!(encodingList->currentItem()->flags()&Qt::ItemIsEnabled)) return;
    int action=encodingList->currentRow()+1,mode=encodingList->property("mode").toInt();
    endPicker();
    if(!mode){pickEncoding(action);return;}
    edit->setFocus();
    if(mode==3){edit->convertTabs(action);return;}
    changeEncoding(E(action),mode==1);
}
void Window::changeEncoding(E codec,bool reopen) try{
    if(reopen){
        if(!path.isEmpty()&&confirm()) load(path,codec);
        return;
    }
    QString target=path;
    if(target.isEmpty()||edit->isReadOnly()){
        target=QFileDialog::getSaveFileName(this,"另存为",path.isEmpty()?"未命名.md":path,"Markdown (*.md);;所有文件 (*)");
        if(target.isEmpty()) return;
    }
    if(target==path&&!file.matchesDisk(path.toStdWString())){
        QMessageBox::warning(this,"编码转换","原文件已在外部修改，请先核对内容。");return;
    }
    file.convert(target.toStdWString(),source().toStdWString(),codec);
    path=QFileInfo(target).absoluteFilePath();
    edit->setBase(QFileInfo(path).absolutePath());
    static_cast<Outline*>(regions[2])->files->setDocument(path);
    edit->document()->setModified(false);updateAccess();broadcastSaved();status();
    statusBar()->showMessage("已保存为 "+encodings[int(codec)],3000);
}catch(...){
    QMessageBox::warning(this,"转换失败","目标编码无法保留全部字符，或文件无法写入。原文件未修改。");
}

namespace {
QString countCharacters(QString s){
    s.remove(QRegularExpression("\\s+"));
    return QLocale().toString(s.toUcs4().size());
}
QString plainContent(const QString& text){
    QString out;
    for(auto& e:cam::parse(text.toStdString(),true)){
        if(e.kind!=cam::Event::content) continue;
        auto value=QString::fromStdString(e.value);
        if(e.type==MD_TEXT_HTML||e.type==MD_TEXT_ENTITY){
            value.remove(QRegularExpression("<[^>]*>"));
            value=QTextDocumentFragment::fromHtml(mdhtml::text(value)).toPlainText();
        }
        out+=value;
    }
    return out;
}
QIcon systemGlyph(int code,bool light){
    QPixmap pix(96,96);pix.fill(Qt::transparent);
    QPainter p(&pix);
    QFont f("Segoe MDL2 Assets");f.setPixelSize(74);p.setFont(f);
    p.setPen(light?QColor("#222222"):QColor("#eeeeee"));
    p.drawText(pix.rect(),Qt::AlignCenter,QString(QChar(code)));
    return QIcon(pix);
}
}
void Window::updateWordCount(){
    if(!words)return;
    auto text=source();
    words->setText("字数 "+countCharacters(countMarkup?text:plainContent(text))+(countMarkup?"（含标注）":"（不含标注）"));
}
void Window::populateInformation(QWidget* host){
    if(host->layout()){
        auto old=host->layout()->takeAt(0);
        old->widget()->hide();old->widget()->deleteLater();delete old;
    }else{
        auto outer=new QVBoxLayout(host);outer->setContentsMargins(0,0,0,0);
    }
    auto content=new QWidget;
    host->layout()->addWidget(content);
    auto layout=new QVBoxLayout(content);
    layout->setContentsMargins(0,0,0,0);layout->setSpacing(13);
    auto grid=new QGridLayout;
    grid->setHorizontalSpacing(28);grid->setVerticalSpacing(8);
    layout->addLayout(grid);
    auto pair=[&](int row,QString title,QString label,QString value){
        if(!title.isEmpty()) grid->addWidget(new QLabel(title),row,0,Qt::AlignTop);
        auto key=new QLabel(label);key->setStyleSheet("font-weight:600;");
        grid->addWidget(key,row,1);
        auto v=new QLabel(value);v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(v,row,2);
        if(row!=8){
            auto line=new QFrame;line->setFixedHeight(1);line->setStyleSheet("background:rgba(130,130,130,72);");
            grid->addWidget(line,row+1,title.isEmpty()?0:1,1,title.isEmpty()?3:2);
        }
    };
    auto raw=source();
    QFileInfo disk(path);
    bool local=!path.isEmpty()&&disk.isFile();
    auto date=[](QDateTime time){return time.isValid()?time.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"):QString("—");};
    pair(0,"大小",local?"磁盘文件":"未保存",QLocale().toString(local?disk.size():qint64(raw.toUtf8().size()))+" 字节");
    pair(2,"字数","包含标注",countCharacters(raw));
    pair(4,"","不包含标注",countCharacters(plainContent(raw)));
    pair(6,"相关日期","上次修改时间",date(disk.lastModified()));
    pair(8,"","创建时间",date(disk.birthTime()));
    grid->setColumnStretch(2,1);
    auto buttons=new QHBoxLayout;
    auto locate=new QPushButton(toolbar::icon(toolbar::Symbol::Open,background.light),"打开文件位置");
    auto copyPath=new QPushButton(systemGlyph(0xe71b,background.light),"复制本地路径");
    copyPath->setObjectName("copyPath");
    buttons->addWidget(locate);buttons->addWidget(copyPath);buttons->addStretch();
    locate->setEnabled(local);copyPath->setEnabled(local);
    connect(locate,&QPushButton::clicked,content,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));});
    connect(copyPath,&QPushButton::clicked,content,[this,copyPath]{qApp->clipboard()->setText(QDir::toNativeSeparators(path));copyPath->setText("已复制路径");});
    layout->addLayout(buttons);
    auto action=[&](QString id,int code,QString label,QLayout* detail){
        auto row=new QHBoxLayout;
        row->setSpacing(20);
        auto tile=new QToolButton;
        tile->setObjectName(id);tile->setText(label);
        tile->setIcon(systemGlyph(code,background.light));tile->setIconSize({34,34});
        tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);tile->setFixedSize(118,82);
        tile->setCursor(Qt::PointingHandCursor);
        if((id=="protect"&&!local)||(id=="moveDocument"&&(!local||edit->isReadOnly()))){
            auto opacity=new QGraphicsOpacityEffect(tile);
            opacity->setOpacity(0.36);
            tile->setGraphicsEffect(opacity);
        }
        tile->setStyleSheet("QToolButton{border:1px solid rgba(143,143,143,155);border-radius:5px;} QToolButton:hover{border-color:"+property("accent").toString()+";}");
        row->addWidget(tile);row->addLayout(detail);row->addStretch();
        layout->addLayout(row);
        return tile;
    };
    auto details=[](QString text){
        auto box=new QVBoxLayout;box->addWidget(new QLabel(text));return box;
    };
    updateAccess();
    auto protect=action("protect",0xe72e,"保护文档",details(!local?"保存到本地后可设置只读":edit->isReadOnly()?"当前文档为只读，点击解除保护":"当前文档可编辑，点击设为只读"));
    protect->setEnabled(local);
    connect(protect,&QToolButton::clicked,content,[this,host]{
        if(edit->document()->isModified()){
            if(QMessageBox::question(this,"保护文档","先保存当前修改，再设为只读？")!=QMessageBox::Yes||!save(path)) return;
        }
        auto name=path.toStdWString();
        auto attrs=GetFileAttributesW(name.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES||!SetFileAttributesW(name.c_str(),attrs^FILE_ATTRIBUTE_READONLY)){
            QMessageBox::warning(this,"保护文档","无法修改文件的只读属性。");return;
        }
        populateInformation(host);status();
    });
    auto carry=new Switch("移动时带上文本内链接或引用的本地资源");
    auto copy=new Switch("携带资源时使用复制而非剪切");
    carry->setObjectName("carry");copy->setObjectName("copyResources");
    copy->setChecked(true);copy->setEnabled(false);
    carry->setEnabled(local&&!edit->isReadOnly());
    connect(carry,&QCheckBox::toggled,copy,&QCheckBox::setEnabled);
    auto options=new QVBoxLayout;options->addWidget(carry);options->addWidget(copy);
    auto move=action("moveDocument",0xe8de,"移动文档",options);
    move->setEnabled(carry->isEnabled());
    connect(move,&QToolButton::clicked,content,[this,carry,copy,host]{
        moveDocument(carry->isChecked(),copy->isChecked());if(regions[0]) populateInformation(host);
    });
    auto encoding=action("convertEncoding",0xe8d2,"字符编码",details("当前编码    "+encodings[int(file.encoding)]));
    connect(encoding,&QToolButton::clicked,content,[this]{
        static_cast<appearance::Preferences*>(regions[0])->back->click();
        if(!regions[0]) pickEncoding(2);
    });
}
namespace {
// Only transfer regular files with relative paths inside the document tree.
// A document must not be able to silently move unrelated local files.
QStringList resources(QString text,QString origin){
    QStringList paths;
    auto collect=[&](QString href){
        auto name=QDir::cleanPath(QDir::fromNativeSeparators(QUrl::fromPercentEncoding(href.section('#',0,0).section('?',0,0).toUtf8())));
        if(name.contains(':')||name.startsWith('/')||name.startsWith("../")||name=="..") return;
        QFileInfo info(QDir(origin),name);
        if(!info.isFile()||info.isSymLink()||!info.canonicalFilePath().startsWith(origin+"/",Qt::CaseInsensitive)) return;
        if(!paths.contains(name,Qt::CaseInsensitive)) paths<<name;
    };
    static const QRegularExpression html(R"re(<(?:img|a|audio|source|video)\b[^>]*?\s(?:href|src)\s*=\s*["']([^"']+)["'])re",QRegularExpression::CaseInsensitiveOption);
    for(auto& e:cam::parse(text.toStdString(),true)){
        if(e.kind==cam::Event::spanStart&&(e.type==MD_SPAN_IMG||e.type==MD_SPAN_A)) collect(QString::fromStdString(e.value));
        if(e.kind==cam::Event::content&&e.type==MD_TEXT_HTML){
            auto it=html.globalMatch(QString::fromStdString(e.value));
            while(it.hasNext()) collect(it.next().captured(1));
        }
    }
    return paths;
}
}
void Window::moveDocument(bool carry,bool copy){
    auto destination=QFileDialog::getExistingDirectory(this,"移动文档到",QFileInfo(path).absolutePath());
    if(destination.isEmpty()) return;
    relocate(destination,carry,copy);
}
bool Window::relocate(QString destination,bool carry,bool copy) try{
    if(path.isEmpty()||edit->isReadOnly()) return false;
    QFileInfo doc(path);
    auto origin=doc.canonicalPath();
    destination=QDir(destination).canonicalPath();
    if(destination.isEmpty()||origin.isEmpty()||doc.isSymLink()||!origin.compare(destination,Qt::CaseInsensitive)) return false;
    if(!file.matchesDisk(path.toStdWString())){
        QMessageBox::warning(this,"移动文档","原文件已在外部修改，请先核对内容。");return false;
    }
    auto names=carry?resources(source(),origin):QStringList{};
    names.removeIf([&](const QString& name){return !name.compare(doc.fileName(),Qt::CaseInsensitive);});
    auto target=destination+"/"+doc.fileName();
    auto warn=[&](QString error){QMessageBox::warning(this,"移动文档",error);return false;};
    if(QFileInfo::exists(target)) return warn("目标目录已有同名文档。");
    for(auto name:names){
        auto dest=destination+"/"+name;
        if(QFileInfo::exists(dest)) return warn("目标已存在，未覆盖：\n"+dest);
        QDir parent=QFileInfo(dest).dir();
        while(!parent.exists()){
            const auto up=QFileInfo(parent.absolutePath()).absolutePath();
            if(up==parent.absolutePath()) return warn("资源目录不可访问。");
            parent=QDir(up);
        }
        auto real=parent.canonicalPath()+"/";
        if(!real.startsWith(destination+"/",Qt::CaseInsensitive)) return warn("无法确认资源目录：\n"+dest);
    }
    if(!names.isEmpty()){
        QMessageBox msg(QMessageBox::Question,"移动文档",QString("同时%1以下 %2 个资源？%3\n").arg(copy?"复制":"移动").arg(names.size())
            .arg(copy?"":"原位置将不再保留这些文件，其他文档可能受影响。")+names.mid(0,8).join("\n"),QMessageBox::Ok|QMessageBox::Cancel,this);
        msg.setTextFormat(Qt::PlainText);msg.setDetailedText(names.join("\n"));msg.setDefaultButton(QMessageBox::Cancel);
        if(msg.exec()!=QMessageBox::Ok) return false;
    }
    if(edit->document()->isModified()&&!save(path)) return false;
    QStringList created;
    auto rollback=[&]{for(auto name:created) QFile::remove(destination+"/"+name);};
    for(auto name:names){
        auto dest=destination+"/"+name;
        if(!QDir().mkpath(QFileInfo(dest).absolutePath())||!QFile::copy(origin+"/"+name,dest)){
            rollback();return warn("资源复制失败，原文件已保留：\n"+name);
        }
        created<<name;
    }
    if(!QFile::rename(path,target)){rollback();return warn("文档移动失败，原文件已保留。");}
    QStringList retained;
    if(!copy) for(auto name:names){
        QFile src(origin+"/"+name),dst(destination+"/"+name);
        bool same=src.open(QIODevice::ReadOnly)&&dst.open(QIODevice::ReadOnly)&&src.size()==dst.size();
        while(same&&!src.atEnd()){
            auto chunk=src.read(65536);
            same=!chunk.isEmpty()&&chunk==dst.read(65536);
        }
        src.close();dst.close();
        if(!same||!src.remove()) retained<<name;
    }
    auto page=static_cast<appearance::Preferences*>(regions[0]);
    auto& visits=page?page->history:history;
    auto visit=visits.entries.take(Reading::key(path));
    visit.path=target;visit.closed=QDateTime::currentDateTimeUtc();
    visits.entries.insert(Reading::key(target),visit);
    history=visits;history.save(historyFile);
    path=target;edit->setBase(destination);
    static_cast<Outline*>(regions[2])->files->setDocument(path);
    edit->project();broadcastSaved();status();
    if(!retained.isEmpty()) warn("以下资源仍保留原件：\n"+retained.join("\n"));
    if(page) page->back->click();
    return true;
}catch(...){QMessageBox::warning(this,"移动文档","无法核对原文件，请检查路径和权限。");return false;}
