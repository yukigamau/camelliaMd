#include <QtWidgets/QtWidgets>
#include "locale_ui.h"
#include "ui.h"
#include "settings.h"
#include "touchstyle.h"
#include "editortouch.h"
#include "desktop.h"
void prepareHanFont(const QFont &font);
bool refreshHanFont();
#ifdef CAM_OHOS
#include <deviceinfo.h>
extern "C" void setSettingsBackHandler(void *, void (*)(void *));
#endif

namespace {
class Mobile : public QWidget
{
    Editor *edit = new Editor;
    Outline *sidebar = new Outline(edit);
    QTabBar *viewTabs = sidebar->findChild<QTabBar *>("viewTabs");
    bool pinned = true, showingOutline = false;
    Editor *preview = new Editor;
    int previewRevision = -1;
    QPushButton *inlineCode = nullptr;
    QLabel *title = new QLabel;
    QPushButton *mode = new QPushButton;
    QTimer refresh, checkpoint, settleBackdrop;
    QHBoxLayout *tools = nullptr;
    QString path, draft, ini;
    QPushButton *currentFolder = new QPushButton(uiText("当前文件夹"));
    QLabel *folderCaption = new QLabel;
    bool browsingLibrary = true;
    QByteArray original;
    cam::Document fileData;
    Backdrop backdrop;
    Reading history;
    bool reading = false;
    void remember() {
        if (path.isEmpty()) return;
        auto &v = history.entries[Reading::key(path)];
        v.path = path;
        v.closed = QDateTime::currentDateTimeUtc();
        v.cursor = edit->textCursor().position();
        v.block = edit->textCursor().blockNumber();
        history.save(ini + ".history.json");
    }
    void recent() {
        remember();
        auto entries = history.entries.values();
        std::sort(entries.begin(), entries.end(), [](const Visit &a, const Visit &b) { return a.closed > b.closed; });
        QMenu menu(this);
        for (const auto &v : entries) {
            auto action = menu.addAction(QFileInfo(v.path).fileName().replace("&", "&&") + "  ·  " + v.when());
            action->setData(v.path);
        }
        
        auto clear = menu.addAction(uiText("清空历史记录"));
        clear->setEnabled(!entries.isEmpty());
        auto choice = menu.exec(mapToGlobal(QPoint(8, 48)));
        if (choice == clear) {
            history.entries.clear();
            history.save(ini + ".history.json");
        } else if (choice && confirm()) load(choice->data().toString());
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), palette().window());
        backdrop.paint(p, this, 3);
    }
    void applySettings() {
        QSettings prefs(ini, QSettings::IniFormat);
        const bool light = harmony::lightMode(prefs);
        if (!harmony::phone()) ui::applyFont(this, prefs.value("view/font").toString());
        const auto canvas = backdrop.canvasSize;
        backdrop = {};
        backdrop.canvasSize = canvas;
        backdrop.load(prefs, light);
        edit->backdrop = &backdrop;
        auto colors = harmony::mobilePalette(light, QColor(backdrop.accent));
        const auto accent = colors.highlight().color();
        setStyleSheet(QString(
            "QWidget#mobileRoot{background:%6;} QPlainTextEdit{color:%3;background:%6;}"
            "QLabel,QMenu,QPushButton,QToolButton{font-size:15px;} QPushButton,QToolButton{border:none;border-radius:8px;"
            "padding:0 9px;min-height:42px;min-width:24px;background:transparent;}"
            "QPushButton:pressed,QToolButton:pressed,QMenu::item:selected{background:%1;}"
            "QPushButton#mode{background:%1;color:%2;font-weight:bold;}"
            "QMenu{background:%8;border:1px solid %7;border-radius:10px;padding:5px;}"
            "QMenu::separator{height:0px;background:transparent;margin:0;}"
            "QMenu::item{padding:14px 12px;border-radius:7px;} QLabel{font-weight:bold;}"
            "QMenu#encodingMenu::item{padding:14px 34px 14px 12px;}"
            "QTabBar#viewTabs::tab{background:transparent;color:%3;font-size:15px;"
            "padding:10px 12px;border:none;border-bottom:2px solid transparent;}"
            "QTabBar#viewTabs::tab:selected{border-bottom-color:%4;font-weight:bold;}"
            "QToolButton#closeView{font-size:20px;color:%3;}"
            "QWidget#outline{background:%5;border-radius:10px;}"
            "QTreeWidget#headings,QListWidget#folderFiles{border:none;background:transparent;outline:none;color:%3;}"
            "QLabel#emptyOutline{font-size:14px;font-weight:normal;color:%3;}"
            "QPushButton,QToolButton,QMenu,QLabel{color:%3;outline:none;}"
            "QToolButton::menu-indicator{image:none;width:0;}")
            .arg(light ? "#fbe4ec" : "#553044", light ? "#92294e" : "#ffbfd5",
                 colors.windowText().color().name(), accent.name(),
                 light ? "rgba(250,249,248,208)" : "rgba(34,34,38,208)",
                 colors.window().color().name(), light ? "#d5d4da" : "#49494f", light ? "#ffffff" : "#303036") +
            (backdrop.image.isNull() ? QString() : QString("QPlainTextEdit{background:transparent;}")));
        // Repolishing a stylesheet can restore the previous widget palette.
        setPalette(colors);
        edit->setPalette(colors);
        preview->setPalette(colors);
        edit->doubleBreak = prefs.value("view/doubleBreak", true).toBool();
        edit->literalTab = prefs.value("view/literalTab", true).toBool();
        edit->firstIndent = prefs.value("view/firstIndent", false).toBool();
        edit->setLineSpacing(prefs.value("view/lineSpacing", 1.).toDouble());
        edit->setShowBreaks(prefs.value("view/showBreaks", true).toBool());
        auto styles = harmony::mobileStyles(ini, light);
        edit->setAppearance(light, harmony::phone() ? styles : appearance::resolve(styles, font().family()));
        preview->backdrop = &backdrop;
        preview->firstIndent = edit->firstIndent;
        preview->setLineSpacing(edit->lineSpacing);
        preview->setAppearance(light, edit->componentStyles());
        preview->setShowBreaks(false);
        auto zoom = prefs.value("view/zoom", 100).toInt();
        edit->setZoom(zoom);
        preview->setZoom(zoom);
        prepareDocumentFonts(zoom);
        if (reading) refresh.start();
        sidebar->rebuild();
        update();
    }
    QStackedLayout *screens = nullptr;
    QWidget *editorPage = nullptr;
    bool openingSettings = false;
    void preferences() {
        if (openingSettings || screens->currentWidget() != editorPage) return;
        openingSettings = true;
        auto input = QGuiApplication::inputMethod();
        input->commit();
        if (edit->hasFocus()) edit->clearFocus();
        input->hide();
        // The keyboard and the ArkUI window finish resizing asynchronously.
        // Bound the wait in case the platform never reports the hidden state.
        QTimer::singleShot(0, this, [this, deadline = QDeadlineTimer(450)] {
            openSettingsWhenReady(deadline);
        });
    }
    void openSettingsWhenReady(QDeadlineTimer deadline) {
        auto input = QGuiApplication::inputMethod();
        if ((input->isVisible() || input->isAnimating()) && !deadline.hasExpired()) {
            QTimer::singleShot(16, this, [this, deadline] { openSettingsWhenReady(deadline); });
            return;
        }
        openingSettings = false;
        if (!isVisible()) return;
        fitKeyboard({});
        // A separate HarmonyOS dialog can retain platform insets or its old keyboard height.
        auto page = new harmony::Settings(this, ini, [this] { applySettings(); }, backdrop.image);
        screens->addWidget(page);
        screens->setCurrentWidget(page);
        page->setFocus();
        page->onBack = [this, page] {
#ifdef CAM_OHOS
            setSettingsBackHandler(nullptr, nullptr);
#endif
            screens->setCurrentWidget(editorPage);
            screens->removeWidget(page);
            page->deleteLater();
            applySettings();
            display();
        };
#ifdef CAM_OHOS
        // ArkUI invokes the callback on its UI thread. Only post work to the Qt thread.
        setSettingsBackHandler(page, [](void *context) {
            auto settings = static_cast<harmony::Settings *>(context);
            QMetaObject::invokeMethod(settings, &harmony::Settings::goBack, Qt::QueuedConnection);
        });
#endif
    }
    void exportFile() {
        const QStringList types{"HTML", "PDF", "DOCX"};
        auto choice = QInputDialog::getItem(this, uiText("导出"), uiText("文件"), types, 0, false);
        if (choice.isEmpty()) return;
        auto stem = path.isEmpty() ? QString("document") : QFileInfo(path).completeBaseName();
        auto dest = harmony::getSaveFileName(this, uiText("导出"), stem + "." + choice.toLower(),
                                              choice + " (*." + choice.toLower() + ")");
        if (!dest.isEmpty() && !exportMarkdown(dest, choice == "HTML" ? 0 : choice == "PDF" ? 4 : 6,
                                                path, source(), edit->componentStyles()))
            QMessageBox::warning(this, uiText("导出失败"), dest);
    }
    QString source() const {
        return edit->document()->toRawText().replace(QChar::ParagraphSeparator, '\n');
    }
    void updateTitle() {
        const QString name = path.isEmpty() ? QString(uiText("未命名.md")) : QFileInfo(path).fileName();
        title->setText((edit->document()->isModified() ? "* " : "") + name);
        setWindowTitle(title->text() + " · " + qApp->applicationDisplayName());
    }
    void render() {
        refresh.stop();
        if (!reading) return;
        const auto revision = edit->document()->revision();
        if (previewRevision != revision) {
            auto scroll = preview->verticalScrollBar();
            int y = scroll->value();
            preview->setPlainText(source());
            previewRevision = revision;
            preview->project();
            scroll->setValue(y);
        } else {
            preview->project();
        }
    }
    void display() {
        const bool wide = width() >= 760;
        if (wide) showingOutline = false;
        const bool showPanel = wide ? pinned && !reading : showingOutline;
        const bool opening = showPanel && sidebar->isHidden();
        if (showPanel) {
            if (wide) sidebar->setFixedWidth(260);
            else {
                sidebar->setMinimumWidth(0);
                sidebar->setMaximumWidth(QWIDGETSIZE_MAX);
            }
        }
        sidebar->setVisible(showPanel);
        // Hidden outlines deliberately skip document change notifications.
        if (opening) sidebar->rebuild();
        edit->setVisible(wide || (!reading && !showingOutline));
        preview->setVisible(reading);
        mode->setVisible(!showingOutline);
        if (tools)
            for (int i = 0; i < tools->count() - 1; ++i)
                tools->itemAt(i)->widget()->setEnabled(!showingOutline && (wide || !reading));
        mode->setText(uiText(!reading && edit->sourceMode() ? "源码" : "预览"));
        if (inlineCode) inlineCode->setVisible(width() >= 410);
        if (reading) {
            if (previewRevision != edit->document()->revision()) render();
            else refresh.start();
        } else refresh.stop();
    }
    void adjustKeyboard() {
        auto input = QGuiApplication::inputMethod();
        if (backdrop.canvasSize != size() && !input->isVisible() && !input->isAnimating())
            settleBackdrop.start();
        // Qt reports window coordinates. ArkUI may already have resized the window.
        fitKeyboard(input->isVisible() ? input->keyboardRectangle() : QRectF());
    }
    void fitKeyboard(QRectF area) {
        auto keyboard = area.intersected(QRectF(rect()));
        int overlap = keyboard.bottom() >= height() - 1 ? qRound(keyboard.height()) : 0;
        editorPage->layout()->setContentsMargins(8, 8, 8, 8 + overlap);
        editorPage->layout()->activate();
        if (edit->isVisible() && (overlap || edit->hasFocus())) {
            edit->ensureCursorVisible();
            if (!edit->viewport()->rect().contains(edit->cursorRect().center()))
                edit->centerCursor();
        }
    }
    void resizeEvent(QResizeEvent *event) override {
        QWidget::resizeEvent(event);
        // ArkUI can shrink the window before Qt announces the keyboard.
        // Keep the original crop through height-only changes, including dismissal.
        if (width() != backdrop.canvasSize.width() || height() >= backdrop.canvasSize.height())
            backdrop.canvasSize = size();
        QTimer::singleShot(0, this, &Mobile::adjustKeyboard);
        display();
    }
    bool write(const QString &file, const QByteArray &data) {
        QSaveFile out(file);
        return out.open(QIODevice::WriteOnly) && out.write(data) == data.size() && out.commit();
    }
    bool backup() {
        checkpoint.stop();
        if (!edit->document()->isModified()) {
            QFile::remove(draft);
            return true;
        }
        if (write(draft, source().toUtf8())) return true;
        title->setText(uiText("草稿保存失败"));
        return false;
    }
    void replace(const QString &name, const QByteArray &data, bool recovered = false, cam::Encoding codec = cam::Encoding::Auto) {
        auto incoming = cam::Document::decode(data.toStdString(), codec);
        if (incoming.text.find(L'\0') != std::wstring::npos) throw std::runtime_error("Binary document");
        checkpoint.stop();
        remember();
        path = name;
        original = data;
        fileData = std::move(incoming);
        preview->setBase(path.isEmpty() ? QString() : QFileInfo(path).absolutePath());
        edit->setBase(path.isEmpty() ? QString() : QFileInfo(path).absolutePath());
        edit->setPlainText(QString::fromStdWString(fileData.text));
        edit->moveCursor(QTextCursor::Start);
        browseFiles();
        if (!path.isEmpty() && QSettings(ini, QSettings::IniFormat).value("view/resume", true).toBool()) {
            auto c = edit->textCursor();
            c.setPosition(qBound(0, history.entries.value(Reading::key(path)).cursor, edit->document()->characterCount() - 1));
            edit->setTextCursor(c);
        }
        remember();
        edit->document()->setModified(recovered);
        if (!recovered) QFile::remove(draft);
        previewRevision = -1;
        preview->clear();
        preview->verticalScrollBar()->setValue(0);
        showingOutline = reading = false;
        display();
        if (!sidebar->isHidden()) sidebar->rebuild();
        updateTitle();
    }
    bool load(const QString &name, cam::Encoding codec = cam::Encoding::Auto) {
        QFile file(name);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, uiText("打开失败"), file.errorString());
            return false;
        }
        const auto bytes = file.readAll();
        try {
            if (file.error() != QFile::NoError) throw std::runtime_error("Read error");
            replace(name.startsWith(":/") ? QString() : name, bytes, false, codec);
            return true;
        } catch (const std::exception &) {
            QMessageBox::warning(this, uiText("打开失败"), QString(uiText("无法按选定编码读取文件。\n%1")).arg(name));
            return false;
        }
    }
    bool save(QString dest = {}, cam::Encoding codec = cam::Encoding::Auto) {
        if (dest.isEmpty()) {
            auto url = QFileDialog::getSaveFileUrl(this, uiText("另存为"),
                QUrl::fromLocalFile(path.isEmpty() ? uiText("未命名.md") : path), "Markdown (*.md)");
            if (url.isEmpty()) return false;
            dest = harmony::localPath(url);
            if (dest.isEmpty()) {
                QMessageBox::warning(this, qApp->applicationDisplayName(), uiText("保存失败"));
                return false;
            }
        }
        if (dest == path) {
            QFile existing(path);
            if (!existing.open(QIODevice::ReadOnly) || existing.readAll() != original || existing.error() != QFile::NoError) {
                QMessageBox::warning(this, uiText("保存失败"), uiText("文件已在外部修改，请另存为。"));
                return false;
            }
        }
        if (codec == cam::Encoding::Auto) codec = fileData.encoding;
        QByteArray bytes;
        cam::Document next;
        try {
            auto text = source().toStdWString();
            bytes = QByteArray::fromStdString(fileData.bytesAs(text, codec));
            next = cam::Document::decode(bytes.toStdString(), codec);
            if (next.text != text) throw std::runtime_error("Lossy conversion");
        } catch (const std::exception &) {
            backup();
            QMessageBox::warning(this, uiText("保存失败"), uiText("目标编码无法保留全部字符，或文件无法写入。原文件未修改。"));
            return false;
        }
        if (!write(dest, bytes)) {
            backup();
            QMessageBox::warning(this, uiText("保存失败"), dest);
            return false;
        }
        fileData = std::move(next);
        original = bytes;
        path = dest;
        browseFiles();
        remember();
        edit->setBase(QFileInfo(path).absolutePath());
        preview->setBase(QFileInfo(path).absolutePath());
        edit->document()->setModified(false);
        backup();
        updateTitle();
        return true;
    }
    QDir library() const {
        return QDir(QFileInfo(draft).absolutePath() + "/documents");
    }
    bool privateFile(const QString &name) const {
        if (name.isEmpty()) return false;
        const auto relative = QFileInfo(draft).dir().relativeFilePath(name);
        return !QDir::isAbsolutePath(relative) && relative != ".." && !relative.startsWith("../");
    }
    void browseFiles(bool local = false) {
        const bool external = !path.isEmpty() && !privateFile(path) && !QFileInfo(path).dir().isRoot();
        currentFolder->setVisible(external);
        browsingLibrary = local || !external;
        auto folder = browsingLibrary ? library() : QFileInfo(path).dir();
        if (browsingLibrary) folder.mkpath(".");
        sidebar->files->browseWithin(folder.absolutePath(), path);
    }
    void openSystem() {
        auto name = harmony::getOpenFileName(this, uiText("打开"), {}, "Markdown (*.md *.markdown *.txt);;All (*)");
        if (!name.isEmpty() && confirm()) load(name);
    }
    void setupFiles() {
        auto list = sidebar->files;
        auto stack = qobject_cast<QStackedWidget *>(list->parentWidget());
        const int index = stack->indexOf(list);
        stack->removeWidget(list);
        auto page = new QWidget;
        auto layout = new QVBoxLayout(page);
        layout->setContentsMargins(4, 0, 4, 0);
        auto row = new QHBoxLayout;
        row->setSpacing(1);
        auto home = new QPushButton(uiText("应用内文档"));
        auto system = new QPushButton(uiText("系统文件"));
        for (auto b : {home, currentFolder, system}) {
            b->setStyleSheet("QPushButton{font-size:13px;padding:0 4px;}"
                             "QPushButton:disabled{background:rgba(128,128,128,48);}");
            row->addWidget(b);
        }
        layout->addLayout(row);
        folderCaption->setTextFormat(Qt::PlainText);
        folderCaption->setWordWrap(true);
        folderCaption->setStyleSheet("font-size:13px;font-weight:normal;padding:4px;");
        layout->addWidget(folderCaption);
        layout->addWidget(list, 1);
        stack->insertWidget(index, page);
        // removeWidget explicitly hides the old page, even after reparenting.
        list->show();
        connect(home, &QPushButton::clicked, this, [this] { browseFiles(true); });
        connect(currentFolder, &QPushButton::clicked, this, [this] { browseFiles(); });
        connect(system, &QPushButton::clicked, this, [this] { openSystem(); });
        list->setFrameShape(QFrame::NoFrame);
        list->viewport()->setAutoFillBackground(false);
        list->setStyleSheet(list->styleSheet() + "QListWidget::item{padding:10px 6px;}");
        list->locationChanged = [this, home](QString relative, bool empty) {
            const bool atRoot = relative == "." || relative.isEmpty();
            home->setEnabled(!browsingLibrary || !atRoot);
            currentFolder->setEnabled(browsingLibrary || !atRoot);
            QString label = browsingLibrary ? uiText("应用内文档") : QFileInfo(path).dir().dirName();
            if (!atRoot) label += " / " + relative;
            if (atRoot && browsingLibrary) label.clear();
            if (path.isEmpty()) label = label.isEmpty() ? QString(uiText("未保存")) :
                QString(uiText("未保存")) + " · " + label;
            if (empty) {
                if (!label.isEmpty()) label += "\n";
                label += uiText(browsingLibrary && atRoot ? "暂无应用内文档" :
                                "没有可列出的文件，请使用系统文件选择器。");
            }
            folderCaption->setText(label);
            folderCaption->setVisible(!label.isEmpty());
        };
        list->open = [this](QString name) { if (confirm()) load(name); };
        QScroller::grabGesture(list->viewport(), QScroller::TouchGesture);
        browseFiles();
    }
    void saveLocal() {
        auto dir = library();
        auto proposed = path.isEmpty() ? QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss.md")
                                       : QFileInfo(path).fileName();
        auto name = QInputDialog::getText(this, uiText("保存到应用"), uiText("文件"),
                                          QLineEdit::Normal, proposed).trimmed();
        if (name.isEmpty()) return;
        if (!name.endsWith(".md", Qt::CaseInsensitive)) name += ".md";
        if (name.contains('/') || name.contains('\\') || name == ".md" || !dir.mkpath(".")) {
            QMessageBox::warning(this, uiText("保存失败"), name);
            return;
        }
        const auto dest = dir.filePath(name);
        if (QFileInfo::exists(dest) && dest != path) {
            QMessageBox::warning(this, uiText("保存失败"), uiText("文件已存在，请换一个名称。"));
            return;
        }
        save(dest);
    }
    void openLocal() {
        auto dir = library();
        const auto names = dir.entryList({"*.md"}, QDir::Files | QDir::NoSymLinks, QDir::Time);
        if (names.isEmpty()) {
            QMessageBox::information(this, qApp->applicationDisplayName(), uiText("暂无应用内文档"));
            return;
        }
        auto name = QInputDialog::getItem(this, qApp->applicationDisplayName(), uiText("应用内文档"), names, 0, false);
        if (!name.isEmpty() && confirm()) load(dir.filePath(name));
    }
    bool confirm() {
        if (!edit->document()->isModified()) return true;
        auto answer = QMessageBox::question(this, qApp->applicationDisplayName(), uiText("保存修改？"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save(path));
    }
    void closeEvent(QCloseEvent *event) override {
        // HarmonyOS may already have destroyed the window stage. A modal save
        // prompt here would ask Qt to create a subwindow without a parent.
        remember();
        if (backup()) event->accept();
        else event->ignore();
    }
    void wrap(const QString &mark) {
        auto c = edit->textCursor();
        QString selection = c.selectedText();
        c.insertText(mark + selection + mark);
        if (selection.isEmpty()) c.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, mark.size());
        edit->setTextCursor(c);
        edit->setFocus();
    }
    void outline() {
        if (width() >= 760) pinned = reading || !pinned;
        else {
            showingOutline = !showingOutline;
            if (showingOutline) {
                QGuiApplication::inputMethod()->commit();
                QGuiApplication::inputMethod()->hide();
                viewTabs->setCurrentIndex(0);
            }
        }
        reading = false;
        display();
    }

    static QHBoxLayout *addRow(QVBoxLayout *root) {
        auto layout = new QHBoxLayout;
        layout->setSpacing(3);
        root->addLayout(layout);
        return layout;
    }

    QPushButton *button(QHBoxLayout *bar, const QString &text, auto fn) {
        auto b = new QPushButton(text);
        bar->addWidget(b);
        connect(b, &QPushButton::clicked, this, fn);
        return b;
    }

    void setupHeader(QHBoxLayout *top) {
        auto files = new QToolButton;
        files->setStyleSheet("QToolButton{padding:0 5px;min-width:34px;}");
        files->setText(uiText("文件"));
        files->setToolButtonStyle(Qt::ToolButtonTextOnly);
        files->setPopupMode(QToolButton::InstantPopup);
        auto menu = new QMenu(files);
        menu->setObjectName("filesMenu");
        files->setMenu(menu);
        top->addWidget(files);
        title->setTextFormat(Qt::PlainText);
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        top->addWidget(title, 1);
        auto prefsButton = button(top, uiText("设置"), [this] { preferences(); });
        prefsButton->setObjectName("settings");
        prefsButton->setFocusPolicy(Qt::NoFocus);
        new QShortcut(QKeySequence("Ctrl+,"), editorPage, [this] { preferences(); });
        button(top, uiText("保存"), [this] { save(path); });
        mode->setObjectName("mode");
        top->addWidget(mode);
        connect(mode, &QPushButton::clicked, this, [this] {
            QGuiApplication::inputMethod()->commit();
            const bool showSource = reading || !edit->sourceMode();
            reading = false;
            edit->setSourceMode(showSource);
            display();
            edit->ensureCursorVisible();
        });
        populateFileMenu(menu);
    }

    void populateFileMenu(QMenu *menu) {
        menu->addAction(uiText("新建"), QKeySequence::New, this, [this] {
            if (confirm()) replace({}, {});
        });
        menu->addAction(uiText("打开"), QKeySequence::Open, this, [this] { openSystem(); });
        menu->addAction(uiText("应用内文档"), this, [this] { openLocal(); });
        menu->addAction(uiText("保存到应用"), this, [this] { saveLocal(); });
        menu->addAction(uiText("另存为"), QKeySequence::SaveAs, this, [this] { save(); });
        menu->addAction(uiText("历史记录"), this, [this] { recent(); });
        menu->addAction(uiText("导出"), this, [this] { exportFile(); });
        addEncodingMenu(menu);
        new QShortcut(QKeySequence::Save, editorPage, [this] { save(path); });
        auto raw = menu->addAction(uiText("阅读模式"));
        raw->setObjectName("readingMode");
        connect(menu, &QMenu::aboutToShow, this, [this, raw] {
            raw->setText(uiText(reading ? "退出阅读" : "阅读模式"));
        });
        connect(raw, &QAction::triggered, this, [this] {
            showingOutline = false;
            reading = !reading;
            if (reading) {
                QGuiApplication::inputMethod()->commit();
                edit->clearFocus();
                QGuiApplication::inputMethod()->hide();
            }
            display();
        });
        menu->addAction(uiText("大纲"), this, [this] { outline(); });
        menu->addAction(uiText("查找"), QKeySequence::Find, this, [this] {
            auto text = QInputDialog::getText(this, uiText("查找"), uiText("查找"));
            if (text.isEmpty()) return;
            showingOutline = reading = false;
            display();
            if (!edit->find(text)) {
                edit->moveCursor(QTextCursor::Start);
                edit->find(text);
            }
        });
        menu->addAction(uiText("缩放"), this, [this] {
            bool ok = false;
            int zoom = QInputDialog::getInt(this, uiText("缩放"), "%", edit->zoomPercent(), 50, 250, 10, &ok);
            if (ok) edit->setZoom(zoom);
        });
        menu->addAction(uiText("教程"), this, [this] {
            if (confirm()) load(":/prompt/markdown_tutorial.md");
        });
        for (auto action : menu->actions()) {
            if (action->shortcut().isEmpty()) continue;
            new QShortcut(action->shortcut(), editorPage, [action] { action->trigger(); });
            action->setShortcut({});
        }
    }

    void addEncodingMenu(QMenu *menu) {
        auto codecs = menu->addMenu(uiText("字符编码"));
        codecs->setObjectName("encodingMenu");
        for (bool writing : {false, true}) {
            auto choices = codecs->addMenu(uiText(writing ? "另存为编码" : "按编码打开"));
            for (const auto &choice : cam::encodingChoices) {
                const auto codec = choice.codec;
                const auto label = choice.label;
                choices->addAction(label, this, [this, writing, codec] {
                    if (writing) { save({}, codec); return; }
                    auto name = harmony::getOpenFileName(this, uiText("打开"), {}, "Markdown (*.md *.markdown *.txt);;All (*)");
                    if (!name.isEmpty() && confirm()) load(name, codec);
                });
            }
        }
    }

    void setupSidebar() {
        sidebar->setAttribute(Qt::WA_StyledBackground);
        sidebar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        viewTabs->setFocusPolicy(Qt::NoFocus);
        viewTabs->setExpanding(true);
        viewTabs->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        sidebar->findChild<QToolButton *>("newWindow")->hide();
        setupFiles();
        auto close = sidebar->findChild<QToolButton *>("closeView");
        connect(close, &QToolButton::clicked, this, [this] { outline(); });
        auto tree = sidebar->findChild<QTreeWidget *>("headings");
        auto empty = new QLabel(uiText("当前文档暂无标题"), tree->parentWidget());
        empty->setObjectName("emptyOutline");
        empty->setAlignment(Qt::AlignCenter);
        empty->setContentsMargins(0, 20, 0, 0);
        static_cast<QVBoxLayout *>(tree->parentWidget()->layout())->insertWidget(1, empty);
        connect(tree->model(), &QAbstractItemModel::modelReset, empty, [empty] { empty->show(); });
        connect(tree->model(), &QAbstractItemModel::rowsInserted, empty, [empty] { empty->hide(); });
        auto jump = [this] { if (showingOutline) outline(); };
        connect(tree, &QTreeWidget::itemClicked, this, jump);
        connect(sidebar->findChild<QToolButton *>("preface"), &QToolButton::clicked, this, jump);
        QScroller::grabGesture(tree->viewport(), QScroller::TouchGesture);
    }

    void setupPanes(QVBoxLayout *root) {
        auto panes = new QHBoxLayout;
        root->addLayout(panes, 1);
        setupSidebar();
        new harmony::EditorTouch(edit);
        new harmony::EditorTouch(preview);
        panes->addWidget(sidebar);
        panes->addWidget(edit, 1);
        panes->addWidget(preview, 1);
        preview->setReadOnly(true);
        preview->setProperty("readingPane", true);
        preview->setAcceptDrops(false);
        preview->setUndoRedoEnabled(false);
        preview->openMarkdown = edit->openMarkdown;
        preview->setFocusPolicy(Qt::NoFocus);
        for (auto doc : {edit->document(), preview->document()}) doc->setDocumentMargin(14);
        edit->zoomChanged = [this](int value) {
            preview->setZoom(value);
            prepareDocumentFonts(value);
            QSettings(ini, QSettings::IniFormat).setValue("view/zoom", value);
        };
    }

    void setupFormatBar(QHBoxLayout *bar) {
        button(bar, "↶", [this] { edit->undo(); })->setAccessibleName(uiText("撤销  Ctrl+Z"));
        button(bar, "↷", [this] { edit->redo(); })->setAccessibleName(uiText("重做  Ctrl+Y"));
        button(bar, "H", [this] {
            auto cursor = edit->textCursor();
            cursor.movePosition(QTextCursor::StartOfBlock);
            auto match = QRegularExpression("^#{1,6} ").match(cursor.block().text());
            int level = match.hasMatch() ? match.capturedLength() - 1 : 0;
            if (level) cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, level + 1);
            cursor.insertText(level == 6 ? QString() : QString(level + 1, '#') + " ");
            edit->setTextCursor(cursor);
        })->setAccessibleName(uiText("设置标题级别"));
        button(bar, "B", [this] { wrap("**"); })->setAccessibleName(uiText("加粗"));
        button(bar, "I", [this] { wrap("*"); })->setAccessibleName(uiText("斜体"));
        inlineCode = button(bar, "</>", [this] { wrap("`"); });
        inlineCode->setAccessibleName(uiText("行内代码"));
        addInsertMenu(bar);
        button(bar, "☰", [this] { outline(); })->setAccessibleName(uiText("大纲"));
        tools = bar;
        for (int i = 0; i < bar->count(); ++i)
            bar->itemAt(i)->widget()->setFocusPolicy(Qt::NoFocus);
        // Restrict formatting shortcuts to the editable pane.
        new QShortcut(QKeySequence::Bold, edit, [this] { wrap("**"); }, Qt::WidgetShortcut);
        new QShortcut(QKeySequence::Italic, edit, [this] { wrap("*"); }, Qt::WidgetShortcut);
        new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Backslash), editorPage, [this] { outline(); });
    }

    void addInsertMenu(QHBoxLayout *bar) {
        auto insert = new QToolButton;
        insert->setText("+");
        insert->setAccessibleName(uiText("插入"));
        insert->setPopupMode(QToolButton::InstantPopup);
        auto actions = new QMenu(insert);
        insert->setMenu(actions);
        bar->addWidget(insert);
        actions->addAction(uiText("行内代码"), this, [this] { wrap("`"); });
        actions->addAction(uiText("公式"), edit, &Editor::insertFormula);
        new QShortcut(QKeySequence(Qt::ALT | Qt::Key_Equal), edit, [this] { edit->insertFormula(); });
        actions->addAction(uiText("转换公式"), edit, &Editor::convertFormulaMarks);
        auto block = [this, actions](const QString &label, const QString &text, int offset) {
            actions->addAction(label, this, [this, text, offset] {
                auto c = edit->textCursor();
                c.clearSelection();
                c.movePosition(QTextCursor::EndOfBlock);
                auto lead = c.block().text().isEmpty() ? QString() : QString("\n\n");
                int start = c.position() + lead.size();
                c.insertText(lead + text + "\n\n");
                c.setPosition(start + offset);
                edit->setTextCursor(c);
                edit->setFocus();
            });
        };
        block("Mermaid", "~~~mermaid\nflowchart LR\n    A --> B\n~~~", 28);
        block(uiText("表格"), "| A | B |\n| --- | --- |\n|   |   |", 2);
        block(uiText("任务列表"), "- [ ] ", 6);
        actions->addAction(uiText("插入图片"), this, [this] {
            auto file = harmony::getOpenFileName(this, uiText("插入图片"), {}, "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.svg)");
            if (file.isEmpty()) return;
            QMimeData data;
            data.setUrls({QUrl::fromLocalFile(file)});
            edit->insertFromMimeData(&data);
        });
    }

    void bindEditorEvents() {
        auto input = QGuiApplication::inputMethod();
        settleBackdrop.setSingleShot(true);
        settleBackdrop.setInterval(400);
        connect(&settleBackdrop, &QTimer::timeout, this, [this, input] {
            // A persistent resize without an IME (e.g. split screen) needs a new crop.
            if (input->isVisible() || input->isAnimating() || backdrop.canvasSize == size()) return;
            backdrop.canvasSize = size();
            update();
        });
        connect(input, &QInputMethod::keyboardRectangleChanged, this, &Mobile::adjustKeyboard);
        connect(input, &QInputMethod::visibleChanged, this, &Mobile::adjustKeyboard);
        connect(input, &QInputMethod::animatingChanged, this, &Mobile::adjustKeyboard);
        checkpoint.setSingleShot(true);
        checkpoint.setInterval(750);
        refresh.setSingleShot(true);
        refresh.setInterval(150);
        connect(&checkpoint, &QTimer::timeout, this, [this] { backup(); });
        connect(&refresh, &QTimer::timeout, this, [this] { render(); });
        connect(edit, &QPlainTextEdit::textChanged, this, [this] {
            checkpoint.start();
            if (preview->isVisible()) refresh.start();
        });
        connect(edit, &QPlainTextEdit::modificationChanged, this, [this] { updateTitle(); });
        connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive) { remember(); backup(); }
        });
    }

    void restoreDraft() {
        QFile recovery(draft);
        if (recovery.open(QIODevice::ReadOnly)) {
            auto bytes = recovery.readAll();
            if (recovery.error() == QFile::NoError && bytes.isValidUtf8() && !bytes.contains(char(0)))
                replace({}, bytes, true);
        }
    }

public:
    void prepareDocumentFonts(int zoom) {
        if (!harmony::phone() || !nativeHan) return;
        const auto styles = edit->componentStyles();
        for (int role = appearance::Body; role < appearance::Count; ++role) {
            // Inline emphasis inherits the surrounding heading or table cell size.
            auto font = edit->document()->defaultFont();
            font.setPointSizeF(appearance::pointSize(styles, role) * zoom / 100.);
            for (bool bold : {false, true}) for (bool italic : {false, true}) {
                font.setBold(bold);
                font.setItalic(italic);
                prepareHanFont(font);
            }
        }
    }
    bool nativeHan = false;
    void refreshTheme() {
        if (!refreshHanFont()) return;
        nativeHan = true;
        prepareDocumentFonts(edit->zoomPercent());
        for (auto pane : {edit, preview}) pane->setProperty("appearanceReady", false);
        applySettings();
    }
    ~Mobile() override {
#ifdef CAM_OHOS
        if (screens && screens->currentWidget() != editorPage) setSettingsBackHandler(nullptr, nullptr);
#endif
    }
    explicit Mobile(const QString &dir, bool themeReady = false) : nativeHan(themeReady) {
        setObjectName("mobileRoot");
        draft = dir + "/recovery.md";
        QDir().mkpath(dir);
        resize(390, 740);
        ini = dir + "/camelliaMd.ini";
        history.load(ini + ".history.json");
        history.entries.remove(Reading::key(draft));
        connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this] { applySettings(); });
        edit->ensureSaved = [this] { return !path.isEmpty() || save(); };
        edit->openMarkdown = [this](QString file) { if (confirm()) load(file); };
        screens = new QStackedLayout(this);
        screens->setContentsMargins(0, 0, 0, 0);
        editorPage = new QWidget;
        screens->addWidget(editorPage);
        auto root = new QVBoxLayout(editorPage);
        root->setContentsMargins(8, 8, 8, 8);
        setupHeader(addRow(root));
        setupPanes(root);
        setupFormatBar(addRow(root));
        bindEditorEvents();
        applySettings();
        restoreDraft();
        display();
        updateTitle();
    }
#ifdef CAM_MOBILE_TEST
    bool test(const QString &folder);
private:
    bool testSettings();
    bool testRecovery(const QString &folder);
    bool testDocument(const QString &folder);
    bool testTouch();
#endif
};
}

#ifdef CAM_MOBILE_TEST
#include "../tests/harmony.inc"
#endif

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("camelliaMd");
    app.setApplicationVersion(CAM_VERSION);
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#ifdef CAM_MOBILE_TEST
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    dir = temp.path();
    const bool desktop = app.arguments().contains("--desktop");
    app.setProperty("camPhone", !desktop && !app.arguments().contains("--tablet"));
#else
    const auto type = QByteArray(OH_GetDeviceType()).toLower();
    const bool desktop = type == "2in1" || type == "pc";
    app.setProperty("camPhone", !desktop && type != "tablet");
#endif
    QDir().mkpath(dir);
    app.setProperty("texCache", dir);
    const auto ini = dir + "/camelliaMd.ini";
    auto language = QSettings(ini, QSettings::IniFormat).value("view/language").toString();
#ifdef CAM_MOBILE_TEST
    if (app.arguments().contains("--test-theme")) language = "zh_CN";
#endif
    locale_ui::initialize(locale_ui::choose(language));
    app.setApplicationDisplayName(harmony::chineseUI() ? QStringLiteral("山茶花MD") : app.applicationName());
    if (!desktop) app.setStyle(new harmony::TouchStyle);
    if (!harmony::phone()) app.setFont(ui::font());
    app.setWindowIcon(QIcon(":/resource/camellia.png"));
    app.setProperty("markdownIcon", app.windowIcon());
    QTranslator qt;
    if (qt.load(":/translations/qtbase_" + locale_ui::language() + ".qm"))
        app.installTranslator(&qt);
    app.setProperty("camDesktop", desktop);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [] { QThreadPool::globalInstance()->waitForDone(); });
    if (desktop) {
        Window window(ini);
#ifdef CAM_MOBILE_TEST
        if (app.arguments().contains("--test")) return testDesktop(app, window, dir, ini);
#endif
        window.showMaximized();
        return app.exec();
    }
#ifdef CAM_MOBILE_TEST
    if (app.arguments().contains("--test-theme")) return testFonts(app, dir);
    if (app.arguments().contains("--test")) {
        Mobile window(dir);
        window.show();
        app.processEvents();
        return window.test(dir) ? 0 : 1;
    }
#endif
    const bool ready = harmony::phone() && refreshHanFont();
    Mobile window(dir, ready);
#ifdef CAM_OHOS
    if (harmony::phone()) {
        auto updateTheme = [&window] {
            // ArkUI registers the global theme after the first foreground notification.
            for (int delay : {0, 350, 1500})
                QTimer::singleShot(delay, &window, &Mobile::refreshTheme);
        };
        QObject::connect(&app, &QGuiApplication::applicationStateChanged, &window, [updateTheme](auto state) {
            if (state == Qt::ApplicationActive) updateTheme();
        });
        updateTheme();
    }
#endif
    window.showMaximized();
    return app.exec();
}
