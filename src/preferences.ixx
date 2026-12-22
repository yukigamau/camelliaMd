module;
#include <QtWidgets/QtWidgets>

export module cam.ui:preferences;
export import :appearance;
export import :ui_font;
export import :toggle;
export import :font_choice;
export import :reading;
export import :backdrop;
export import :settings_nav;
export import :toolbar;
export import :popup_glass;

export {
namespace appearance {
class GlassColorDialog final:public QColorDialog {
    void paintEvent(QPaintEvent* event) override{
        QColorDialog::paintEvent(event);
        if(!surface.isNull()){QPainter p(this);p.drawPixmap(rect(),surface);}
    }
public:
    using QColorDialog::QColorDialog;
    QPixmap surface;
};
inline QColor chooseColorDialog(QWidget* parent,QColor initial,const QString& title){
    GlassColorDialog dialog(initial,parent);
    dialog.setWindowTitle(title);
    dialog.setOption(QColorDialog::DontUseNativeDialog);
    dialog.ensurePolished();dialog.adjustSize();
    auto owner=parent->window();
    dialog.move(owner->mapToGlobal(owner->rect().center()-dialog.rect().center()));
    auto surface=PopupGlass::capture(owner,&dialog);dialog.surface=surface;
    QPalette palette=dialog.palette();palette.setBrush(QPalette::Window,QBrush(surface));
    dialog.setPalette(palette);dialog.setAutoFillBackground(true);
    dialog.setStyleSheet("QColorDialog{background:transparent;} QLabel{background:transparent;}");
    for(auto label:dialog.findChildren<QLabel*>()){
        auto text=label->text();text.remove('&');
        if(text.contains("HTML",Qt::CaseInsensitive)||text.contains("Hex",Qt::CaseInsensitive))
            label->setText("&Hex(H)：");
    }
    return dialog.exec()==QDialog::Accepted?dialog.selectedColor():QColor();
}
class AccentSpin final:public QSpinBox {
public:
    AccentSpin(){
        setFrame(false);
        setStyleSheet("QSpinBox{background:transparent;border:1px solid #777;border-radius:4px;padding:3px 14px 3px 5px;} QSpinBox::up-button,QSpinBox::down-button{background:transparent;border:0;width:13px;}");
    }
    void paintEvent(QPaintEvent* event) override{
        QSpinBox::paintEvent(event);
        if(hasFocus()||lineEdit()->hasFocus()){
            QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
            auto accent=QColor(window()->property("accent").toString());
            p.setPen(QPen(accent.isValid()?accent:theme::rose,1));p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),4,4);
        }
    }
};
class BrightnessSlider final:public QSlider {
public:
    BrightnessSlider():QSlider(Qt::Horizontal){setMinimumHeight(30);}
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto accent=QColor(window()->property("accent").toString());
        auto ink=palette().windowText().color();
        auto x=[this](int n){return 8+QStyle::sliderPositionFromValue(minimum(),maximum(),n,width()-16);};
        int y=height()/2-(minimum()<0?3:0);
        ink.setAlpha(110);
        p.setPen(QPen(ink,3,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(x(minimum()),y,x(maximum()),y);
        p.setPen(QPen(accent,3,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(x(minimum()),y,x(value()),y);
        p.setPen(QPen(ink,1));
        if(minimum()<0) for(int tick:{-50,0,50}) p.drawLine(x(tick),y+8,x(tick),y+12);
        p.setBrush(accent);
        p.setPen(QPen(palette().windowText().color(),hasFocus()?2:1));
        p.drawEllipse(QPoint(x(value()),y),6,6);
    }
};

class Preferences final: public QWidget {
    bool loading=false;
public:
    Styles styles;
    Reading history;
    QCheckBox *resume,*blur[4];
    QLineEdit *accent,*imagePath;
    QSlider* brightness;
    std::function<void(QString)> openRecent;
    QToolButton *blank,*sample;
    QToolButton* browse;
    QWidget* information;
    QFontComboBox* uiFont;
    QCheckBox *mode,*follow;
    Styles alternate;
    bool styleLight;
    QCheckBox *breaks,*automatic,*doubleBreak,*imageEnabled,*sameImageFolder;
    QLineEdit* imageFolder;
    QSpinBox* minutes;
    QPushButton* back;
    std::function<void()> discard;
    QListWidget* nav;
    Preferences(Styles values,bool light,const QFont& ui,bool marked,QAction* saveAs,const Backdrop& bg,const Reading& visits,bool autoResume)
        :styles(std::move(values)),history(visits),styleLight(light){
    setObjectName("preferences");
    auto root=new QHBoxLayout(this);
    root->setContentsMargins(0,0,0,0);
    auto sidebar=new QWidget;
    sidebar->setObjectName("side");
    auto left=new QVBoxLayout(sidebar);
    left->setContentsMargins(0,0,0,6);
    left->setSpacing(0);
    back=new NavigationButton({},light,true);
    back->setObjectName("back");
    left->addWidget(back);
    nav=new QListWidget;
    nav->setObjectName("sections");
    nav->addItems({"开始","常规","界面外观","组件样式","信息","另存为…"});
    left->addWidget(nav,1);
    new NavigationDelegate(nav,light,true);
    sidebar->setFixedWidth(184);
    root->addWidget(sidebar);
    root->setSpacing(0);
    auto boundary=new QFrame;
    boundary->setObjectName("navBoundary");boundary->setFixedWidth(1);
    boundary->setStyleSheet("background:rgba(140,140,140,115);");
    root->addWidget(boundary);
    auto main=new QVBoxLayout;
    main->setContentsMargins(20,18,24,18);
    main->setSpacing(18);
    root->addLayout(main,1);
    auto heading=new QLabel;
    heading->setStyleSheet("font-size:22px;font-weight:bold;");
    main->addWidget(heading);
    auto pages=new QStackedWidget;
    auto scroll=new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(pages);
    main->addWidget(scroll,1);
    auto general=new QWidget;
    auto options=new QFormLayout(general);
    options->setVerticalSpacing(18);
    auto separatorRow=[options]{
        auto rule=new QFrame;
        rule->setFixedHeight(1);
        rule->setStyleSheet("background:rgba(130,130,130,70);");
        options->addRow(rule);
    };
    auto themes=new QHBoxLayout;
    follow=new Switch("跟随系统");
    follow->setObjectName("followSystem");
    mode=new Switch("深色模式");
    mode->setObjectName("themeChoice");
    mode->setChecked(!light);
    themes->addWidget(follow);
    themes->addSpacing(24);
    themes->addWidget(mode);
    themes->addStretch();
    options->addRow("主题",themes);
    separatorRow();
    breaks=new Switch("显示换行标记");
    breaks->setChecked(marked);
    options->addRow("文档",breaks);
    doubleBreak=new Switch("双换行");
    doubleBreak->setObjectName("doubleBreak");
    doubleBreak->setToolTip("正文按 Enter 开始新段落，方向键跳过段间空行");
    options->addRow("",doubleBreak);
    sameImageFolder=new Switch("保存在同一文件夹");
    sameImageFolder->setObjectName("sameImageFolder");
    options->addRow("图片文件夹",sameImageFolder);
    imageFolder=new QLineEdit("images");
    imageFolder->setObjectName("imageFolder");
    imageFolder->setValidator(new QRegularExpressionValidator(QRegularExpression(R"re([^<>:"/\\|?*]+)re"),imageFolder));
    auto childLabel=new QLabel("子文件夹名：");
    auto childRow=new QHBoxLayout;childRow->addWidget(childLabel);childRow->addWidget(imageFolder,1);
    options->addRow("",childRow);
    connect(sameImageFolder,&QCheckBox::toggled,imageFolder,[imageFolder=imageFolder,childLabel](bool on){
        imageFolder->setEnabled(!on);childLabel->setEnabled(!on);
    });
    separatorRow();
    automatic=new Switch("自动保存");
    automatic->setObjectName("autoSetting");
    minutes=new AccentSpin;
    minutes->setObjectName("saveInterval");
    minutes->setRange(1,1440);minutes->setSuffix(" 分钟");
    auto interval=new QHBoxLayout;
    interval->addWidget(automatic);interval->addSpacing(18);
    interval->addWidget(new QLabel("每隔"));interval->addWidget(minutes);interval->addStretch();
    options->addRow("保存",interval);
    connect(automatic,&QCheckBox::toggled,minutes,&QSpinBox::setEnabled);
    options->addRow("",new QLabel("仅自动保存已有路径的文档。未命名文档请先按 Ctrl+S。"));
    separatorRow();
    auto keys=new QGridLayout;
    keys->setHorizontalSpacing(22);
    keys->setVerticalSpacing(9);
    auto keyRow=[keys](QString chord,QString action){
        int row=keys->count()?keys->rowCount():0;
        if(row){
            auto rule=new QFrame;
            rule->setFixedHeight(1);
            rule->setStyleSheet("background:rgba(130,130,130,55);");
            keys->addWidget(rule,row++,0,1,2);
        }
        auto key=new QLabel(chord);
        key->setStyleSheet("font-weight:600;");
        keys->addWidget(key,row,0,Qt::AlignLeft);
        keys->addWidget(new QLabel(action),row,1);
    };
    keyRow("Ctrl + F","搜索文档（点击放大镜切换源码搜索）");
    keyRow("Ctrl + /","切换源码");
    keyRow("Ctrl + \\","显示或隐藏视图");
    keyRow("Ctrl + 0","恢复 100% 缩放");
    keyRow("Ctrl + Shift + 8","显示或隐藏换行标记");
    keys->setColumnStretch(1,1);
    auto keyTitle=new QLabel("快捷键");
    keyTitle->setAlignment(Qt::AlignLeft|Qt::AlignTop);
    options->addRow(keyTitle,keys);
    options->setAlignment(keyTitle,Qt::AlignTop);
    separatorRow();
    options->addRow("版本",new QLabel("camelliaMd  0.2.0    ·    Windows x64"));
    pages->addWidget(general);
    auto fonts=new QWidget;
    auto fontPanel=new QVBoxLayout(fonts);
    fontPanel->setSpacing(16);
    fontPanel->addWidget(new QLabel("应用于工具栏、菜单、状态栏和设置。正文与大纲沿用文档样式。"));
    uiFont=new FontChoice;
    uiFont->setObjectName("uiFont");
    fontPanel->addWidget(new QLabel("界面字体"));
    uiFont->setCurrentFont(QFont(ui.family()));
    fontPanel->addWidget(uiFont);
    auto appearanceForm=new QFormLayout;
    fontPanel->addLayout(appearanceForm);
    accent=new QLineEdit(bg.accent);
    accent->setObjectName("accent");
    accent->setPlaceholderText("默认玫红 · "+theme::rose.name().toUpper());
    accent->setClearButtonEnabled(true);
    accent->setValidator(new QRegularExpressionValidator(QRegularExpression("(#[0-9a-fA-F]{6})?"),accent));
    auto chooseColor=new QPushButton("选择颜色…");
    chooseColor->setObjectName("chooseAccent");
    auto colorsRow=new QHBoxLayout;
    colorsRow->addWidget(accent);colorsRow->addWidget(chooseColor);
    appearanceForm->addRow("强调色",colorsRow);
    connect(chooseColor,&QPushButton::clicked,this,[=,this]{
        auto value=chooseColorDialog(this,accent->text().isEmpty()?theme::rose:QColor(accent->text()),"强调色");
        if(value.isValid())accent->setText(value.name());
    });
    imagePath=new QLineEdit(bg.file);
    imagePath->setObjectName("wallpaper");
    imagePath->setReadOnly(true);
    imagePath->setPlaceholderText("使用主题背景");
    auto choose=new QPushButton("选择图片…");
    auto remove=new QPushButton("移除");
    auto fileRow=new QHBoxLayout;
    imageEnabled=new Switch("");
    imageEnabled->setObjectName("imageEnabled");
    imageEnabled->setAccessibleName("启用背景图片");
    imageEnabled->setChecked(bg.enabled);
    fileRow->addWidget(imageEnabled);
    fileRow->addWidget(imagePath);fileRow->addWidget(choose);fileRow->addWidget(remove);
    appearanceForm->addRow("背景图片",fileRow);
    connect(remove,&QPushButton::clicked,imagePath,&QLineEdit::clear);
    connect(choose,&QPushButton::clicked,this,[this]{
        auto file=QFileDialog::getOpenFileName(this,"选择背景图片",imagePath->text(),"图片 (*.png *.jpg *.jpeg *.bmp *.gif)");
        if(file.isEmpty()) return;
        if(!QImageReader(file).canRead()) QMessageBox::warning(this,"背景图片","无法读取图片。");
        else {imagePath->setText(file);imageEnabled->setChecked(true);}
    });
    auto glass=new QGridLayout;
    QStringList labels={"设置页面","标题栏、工具栏和底栏","视图","编辑区"};
    for(int i=0;i<4;++i){
        blur[i]=new Switch(labels[i]);
        blur[i]->setObjectName("blur"+QString::number(i));
        blur[i]->setChecked(bg.glass[i]);
        glass->addWidget(blur[i],i/2,i%2);
    }
    appearanceForm->addRow("亚克力",glass);
    auto amount=new QHBoxLayout;
    brightness=new BrightnessSlider;
    brightness->setObjectName("brightness");
    brightness->setRange(-100,100);
    brightness->setTickInterval(50);
    brightness->setTickPosition(QSlider::TicksBelow);
    brightness->setFocusPolicy(Qt::StrongFocus);
    auto spin=new AccentSpin;
    spin->setObjectName("brightnessValue");
    spin->setRange(-100,100);
    connect(spin,&QSpinBox::valueChanged,brightness,&QSlider::setValue);
    connect(brightness,&QSlider::valueChanged,spin,&QSpinBox::setValue);
    brightness->setValue(bg.brightness);
    amount->addWidget(brightness);amount->addWidget(spin);
    appearanceForm->addRow("背景明暗",amount);
    fontPanel->addStretch();
    pages->addWidget(fonts);
    auto components=new QWidget;
    pages->addWidget(components);
    auto recent=historyPanel(&history,[this](QString file){if(openRecent) openRecent(file);});
    resume=new Switch("直接打开上次位置");
    resume->setObjectName("resume");
    resume->setChecked(autoResume);
    static_cast<QVBoxLayout*>(recent->layout())->insertWidget(1,resume);
    auto start=new QWidget;
    auto home=new QVBoxLayout(start);
    home->setContentsMargins(0,0,0,0);
    home->setSpacing(10);
    auto create=new QHBoxLayout;
    create->setSpacing(16);
    auto tile=[&](QString id,QString label,QIcon icon){
        auto button=new QToolButton;
        button->setObjectName(id);
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setIcon(icon);
        button->setIconSize({86,86});
        button->setText(label);
        button->setFixedSize(140,132);
        button->setCursor(Qt::PointingHandCursor);
        create->addWidget(button);
        return button;
    };
    blank=tile("blankDocument","空白文档",markdownIcon());
    sample=tile("sampleDocument","示例",qApp->windowIcon());
    browse=tile("browseDocument","打开本地文件",toolbar::icon(toolbar::Symbol::Open,light));
    create->addStretch();
    home->addLayout(create);
    auto line=new QFrame;
    line->setFixedHeight(1);line->setStyleSheet("background:rgba(130,130,130,115);");
    home->addWidget(line);
    auto openRow=new QHBoxLayout;
    auto title=new QLabel("历史记录");
    title->setStyleSheet("font-weight:600;font-size:18px;");
    openRow->addWidget(title);
    openRow->addStretch();
    home->addLayout(openRow);
    recent->layout()->setContentsMargins(0,0,0,0);
    recent->findChild<QTreeWidget*>()->setMinimumHeight(135);
    home->addWidget(recent,1);
    pages->insertWidget(0,start);
    for(auto area:QList<QAbstractScrollArea*>{nav,scroll}) area->setVerticalScrollBar(new EditorScrollBar(area));
    auto about=new QLabel;
    about->setObjectName("aboutText");
    about->setTextFormat(Qt::RichText);
    about->setTextInteractionFlags(Qt::TextBrowserInteraction);
    about->setOpenExternalLinks(true);
    const auto licenses=QUrl::fromLocalFile(QCoreApplication::applicationDirPath()+"/licenses");
    const auto linkColor=theme::ink(QColor("#66ccff"),light).name();
    about->setText(QString(
        "<p>本程序为【山茶花】系列作品</p>"
        "<p>camelliaMd &nbsp; 0.2.0 &nbsp; · &nbsp; Windows x64</p>"
        "<p>离线 Markdown 编辑器</p>"
        "<p>Qt Widgets &nbsp; / &nbsp; MD4C &nbsp; / &nbsp; MicroTeX &nbsp; / &nbsp; Mermaid &nbsp; / &nbsp; Tree-sitter</p>"
        "<p>第三方许可见程序目录中的 <a style='color:%1' href='%2'>licenses</a> 文件夹。</p>"
        "<p>开源仓库：<a style='color:%1' href='https://github.com/yukigamau/camelliaMd'>github.com/yukigamau/camelliaMd</a></p>")
        .arg(linkColor,licenses.toString(QUrl::FullyEncoded).toHtmlEscaped()));
    about->setAlignment(Qt::AlignLeft|Qt::AlignTop);
    about->setWordWrap(true);
    auto info=new QWidget;
    auto content=new QVBoxLayout(info);
    content->setContentsMargins(0,0,0,0);
    content->setSpacing(14);
    information=new QWidget;
    content->addWidget(information);
    auto split=new QFrame;
    split->setFixedHeight(1);
    split->setStyleSheet("background:rgba(130,130,130,115);");
    content->addWidget(split);
    auto aboutTitle=new QLabel("关于");
    aboutTitle->setStyleSheet("font-size:20px;font-weight:600;");
    content->addWidget(aboutTitle);
    content->addWidget(about);
    content->addStretch();
    pages->addWidget(info);
    connect(nav,&QListWidget::itemClicked,this,[=,this](QListWidgetItem* item){
        if(nav->row(item)==5){back->click();if(!isVisible()) saveAs->trigger();}
    });
    connect(nav,&QListWidget::itemActivated,this,[=,this](QListWidgetItem* item){
        if(isVisible()&&nav->row(item)==5){back->click();if(!isVisible()) saveAs->trigger();}
    });
    connect(nav,&QListWidget::currentRowChanged,this,[=,this](int n){
        if(n<0||n==5) return;
        scroll->verticalScrollBar()->setValue(0);
        pages->setCurrentIndex(n);
        heading->setText(n==0?QString("新建"):n==4?QString("文件"):n==3?QString("组件样式   ·   ")+(styleLight?"浅色":"深色"):nav->item(n)->text());
    });
    nav->setCurrentRow(0);
    auto row=new QHBoxLayout(components);
    row->setSpacing(16);
    auto list=new QListWidget;
    list->setObjectName("components");
    list->setVerticalScrollBar(new EditorScrollBar(list));
    list->setFixedWidth(145);
    new NavigationDelegate(list,light,false);
    for(auto spec:specs) list->addItem(spec.title);
    auto componentNav=new QVBoxLayout;
    componentNav->setSpacing(0);
    row->addLayout(componentNav);
    componentNav->addWidget(list,1);
    auto separator=new QFrame;
    separator->setObjectName("settingsRule");
    separator->setFixedHeight(1);
    componentNav->addSpacing(9);
    componentNav->addWidget(separator);
    componentNav->addSpacing(9);
    auto panel=new QVBoxLayout;
    row->addLayout(panel,1);
    auto form=new QFormLayout;
    panel->addLayout(form);
    auto family=new FontChoice;

    auto fontTitle=new QLabel("字体");fontTitle->setStyleSheet("font-size:17px;font-weight:600;");
    form->addRow(fontTitle);
    family->setObjectName("family");family->setMinimumContentsLength(8);family->setMinimumWidth(105);
    auto sameBody=new Switch("同正文"),sameUI=new Switch("同界面");
    sameBody->setObjectName("sameBody");sameUI->setObjectName("sameUI");
    auto familyRow=new QHBoxLayout;familyRow->setSpacing(6);familyRow->addWidget(family,1);familyRow->addWidget(sameBody);familyRow->addWidget(sameUI);
    form->addRow("字体",familyRow);
    auto colors=new QHBoxLayout;
    auto color=new QLineEdit;
    color->setObjectName("hex");
    color->setValidator(new QRegularExpressionValidator(QRegularExpression("#[0-9a-fA-F]{6}"),color));
    auto pick=new QPushButton("选择颜色…");
    colors->addWidget(color,1);
    colors->addWidget(pick);
    form->addRow("文字颜色",colors);
    auto flags=new QHBoxLayout;
    auto bold=new Switch("粗体");
    bold->setObjectName("bold");
    auto italic=new Switch("斜体");
    italic->setObjectName("italic");
    flags->addWidget(bold);flags->addWidget(italic);flags->addStretch();
    form->addRow("字形",flags);
    auto preview=new QLabel;
    preview->setProperty("ownTypeface",true);
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumHeight(108);
    panel->addWidget(preview);
    auto paragraphRule=new QFrame;paragraphRule->setFixedHeight(1);paragraphRule->setObjectName("settingsRule");
    panel->addWidget(paragraphRule);
    auto paragraphTitle=new QLabel("段落");paragraphTitle->setStyleSheet("font-size:17px;font-weight:600;");
    panel->addWidget(paragraphTitle);
    auto indent=new Switch("首行缩进两个全角字符");
    indent->setObjectName("paragraphIndent");panel->addWidget(indent);
    panel->addStretch();
    auto command=[&](QString label){
        auto b=new NavigationButton(label,light,false,true);
        b->setFixedWidth(list->width());
        componentNav->addWidget(b);
        return b;
    };
    auto reset=command("恢复此项默认值");
    reset->setObjectName("resetStyle");
    auto in=command("导入样式…");
    auto out=command("导出样式…");
    new QShortcut(QKeySequence(Qt::Key_Escape),this,[this]{if(discard) discard();});
    auto show=[=,this]{
        int i=list->currentRow();
        if(i<0) return;
        loading=true;
        auto spec=specs[i];
        auto body=styles.value(Body);
        auto s=styles.value(i);
        auto resolved=resolve(styles,uiFont->currentFont().family());
        int mode=fontSource(s,i);
        auto font=QFont(resolved.value(i).family,12);
        sameBody->setEnabled(i!=Body);sameBody->setChecked(mode==1);
        sameUI->setChecked(mode==2);family->setEnabled(mode==0);
        indent->setChecked(s.indent);
        if(spec.bold) font.setBold(true);
        if(spec.italic) font.setItalic(true);
        font=resolved.value(i).font(font);
        auto ink=s.color;
        if(!ink.isValid()) ink=spec.color?theme::ink(QColor(spec.color),styleLight):body.color;
        if(!ink.isValid()) ink=theme::ink(Qt::white,styleLight);
        family->setCurrentFont(font);
        bold->setChecked(font.bold());italic->setChecked(font.italic());
        color->setText(ink.name());
        preview->setText(i==Code?"int main() { return 0; }":"山茶花开  Camellia 123");
        pick->setToolTip(i==Code?"自定义代码块颜色会关闭语法配色；恢复默认可重新启用。":"选择文字颜色");
        loading=false;
    };
    auto update=[=,this]{
        if(loading) return;
        bool valid=color->hasAcceptableInput();
        color->setToolTip(valid?QString():QString("请输入 #RRGGBB 格式的颜色"));
        if(!valid) return;
        auto f=QFont(resolve(styles,uiFont->currentFont().family()).value(list->currentRow()).family,15);
        f.setPointSize(15);f.setBold(bold->isChecked());f.setItalic(italic->isChecked());
        preview->setFont(f);
        preview->setStyleSheet(QString("color:%1;background:%2;border-radius:6px;")
            .arg(color->text(),styleLight?"#ffffff":"#000000"));
    };
    QObject::connect(list,&QListWidget::currentRowChanged,this,[=,this]{show();update();});
    QObject::connect(family,&QFontComboBox::currentFontChanged,this,[=,this](const QFont& f){
        if(!loading&&family->isEnabled()){auto& s=styles[list->currentRow()];s.family=f.family();s.fontSource=0;update();}
    });
    QObject::connect(bold,&QCheckBox::toggled,this,[=,this](bool v){
        if(!loading){styles[list->currentRow()].bold=v;update();}
    });
    QObject::connect(italic,&QCheckBox::toggled,this,[=,this](bool v){
        if(!loading){styles[list->currentRow()].italic=v;update();}
    });
    QObject::connect(color,&QLineEdit::textChanged,this,[=,this]{
        if(loading) return;
        if(color->hasAcceptableInput()) styles[list->currentRow()].color=QColor(color->text());
        update();
    });
    auto inherit=[=,this](int mode,bool on){
        if(loading||list->currentRow()<0)return;
        auto& s=styles[list->currentRow()];
        if(on){s.fontSource=mode;}
        else if(fontSource(s,list->currentRow())==mode){s.fontSource=0;s.family=family->currentFont().family();}
        show();update();
    };
    connect(sameBody,&QCheckBox::toggled,this,[inherit](bool v){inherit(1,v);});
    connect(sameUI,&QCheckBox::toggled,this,[inherit](bool v){inherit(2,v);});
    connect(indent,&QCheckBox::toggled,this,[=,this](bool on){if(!loading&&list->currentRow()>=0)styles[list->currentRow()].indent=on;});
    connect(uiFont,&QFontComboBox::currentFontChanged,this,[=]{show();update();});
    connect(pick,&QPushButton::clicked,this,[=,this]{
        auto value=chooseColorDialog(this,QColor(color->text()),"文字颜色");
        if(value.isValid())color->setText(value.name());
    });
    QObject::connect(reset,&QPushButton::clicked,this,[=,this]{
        styles.remove(list->currentRow());show();update();
    });
    connect(out,&QPushButton::clicked,this,[this]{
        auto file=QFileDialog::getSaveFileName(this,"导出组件样式","styles.json","JSON (*.json)");
        if(!file.isEmpty()&&!exportStyles(file,styles)) QMessageBox::warning(this,"组件样式","导出失败。");
    });
    connect(in,&QPushButton::clicked,this,[=,this]{
        auto file=QFileDialog::getOpenFileName(this,"导入组件样式",{},"JSON (*.json)");
        if(file.isEmpty()) return;
        if(!importStyles(file,styles)) QMessageBox::warning(this,"组件样式","无法读取组件样式。");
        else {show();update();}
    });
    connect(mode,&QCheckBox::toggled,this,[=,this](bool dark){
        if(styleLight==!dark) return;
        styles.swap(alternate);
        styleLight=!dark;
        if(nav->currentRow()==3) heading->setText(QString("组件样式   ·   ")+(styleLight?"浅色":"深色"));
        show();update();
    });
    list->setCurrentRow(0);
    }
};
}
}
