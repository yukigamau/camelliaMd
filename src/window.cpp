module;
#include "locale_ui.h"
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include <md4c.h>
#include "hash_equal.h"
#ifdef _WIN32
#include <qt_windows.h>
#endif

module cam.ui;
import cam.document;
import cam.markdown;

namespace
{
	class WelcomeButton final : public QPushButton
	{
	  public:
		using QPushButton::QPushButton;
		void paintEvent(QPaintEvent *) override
		{
			QPainter p(this);
			auto ink = palette().buttonText().color();
			auto accent = QColor(window()->property("accent").toString());
			if (!accent.isValid())
				accent = ink.lightness() > 128 ? QColor("#91b9eb") : QColor("#185792");
			auto box = rect().adjusted(1, 1, -8, -1);
			p.setPen(underMouse() ? accent : ink);
			p.setBrush(QBrush(property("glassImage").value<QPixmap>()));
			int x = box.right(), y = box.center().y();
			p.drawPolygon(
				QPolygon{{1, 1}, {x, 1}, {x, y - 7}, {x + 7, y}, {x, y + 7}, {x, box.bottom()}, {1, box.bottom()}});
			p.setPen(accent);
			auto title = font();
			title.setBold(true);
			title.setPointSizeF(title.pointSizeF() + 1);
			p.setFont(title);
			p.drawText(box.adjusted(12, 10, -8, 0), Qt::AlignLeft | Qt::AlignTop, uiText("欢迎回来！"));
			p.setFont(font());
			p.setPen(ink);
			p.drawText(box.adjusted(12, fontMetrics().height() + 16, -8, -5), Qt::AlignLeft | Qt::AlignTop,
					   text().section('\n', 1).replace("&&", "&"));
		}
	};
} // namespace
Window::Window(QString ini) : profileOverride(ini)
{
	session->views.append(this);
	if (ini.isEmpty())
	{
		QDir root(QCoreApplication::applicationDirPath());
		if (root.exists("installed.ini"))
			root = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
		root.mkpath("data/settings");
		root.mkpath("data/histroy");
		ini = root.filePath("data/settings/camelliaMd.ini");
		historyFile = root.filePath("data/histroy/history.json");
		// Copy legacy portable data once. Never overwrite a newer profile.
		auto old = root.filePath("camelliaMd.ini");
		auto migrate = [this](const QString &from, const QString &to)
		{
			if (QFileInfo::exists(from) && !QFileInfo::exists(to) && !QFile::copy(from, to))
				QMessageBox::warning(this, uiText("迁移失败"), uiText("无法复制旧配置，原件已保留。请检查目录权限。\n") + from);
		};
		migrate(old, ini);
		migrate(old + ".history.json", historyFile);
	}
	else
		historyFile = ini + ".history.json";
	settingsPath = ini;
	history.load(historyFile);
	autoResume = QSettings(ini, QSettings::IniFormat).value("view/resume", false).toBool();
	const auto uiFamily = QSettings(ini, QSettings::IniFormat).value("view/font", ui::defaultFamily()).toString();
	ui::applyFont(this, uiFamily);
#ifdef _WIN32
	setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowSystemMenuHint | Qt::WindowMinMaxButtonsHint |
				   Qt::WindowCloseButtonHint);
	auto hwnd = reinterpret_cast<HWND>(winId());
	SetWindowLongPtrW(hwnd, GWL_STYLE,
					  (GetWindowLongPtrW(hwnd, GWL_STYLE) & ~WS_POPUP) | WS_CAPTION | WS_THICKFRAME | WS_SYSMENU |
						  WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
	SetWindowLongPtrW(hwnd, GWL_EXSTYLE, (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & ~WS_EX_TOOLWINDOW) | WS_EX_APPWINDOW);
	SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#endif
	resize(1160, 720);
	if (auto screen = QGuiApplication::primaryScreen())
		move(screen->availableGeometry().center() - rect().center());
	setMinimumSize(540, 300);
	setWindowIcon(qApp->windowIcon());
	new PopupGlass(this);
	using toolbar::Symbol;
	auto bar = addToolBar(uiText("常用"));
	bar->setIconSize({21, 21});
	bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	bar->setMovable(false);
	bar->setContextMenuPolicy(Qt::PreventContextMenu);
	caption = new Caption(this);
	setMenuWidget(caption);
	name = caption->name;
	QSettings config(ini, QSettings::IniFormat);
	countMarkup = config.value("view/countMarkup", false).toBool();
	if (config.value("window/maximized", false).toBool())
		setWindowState(Qt::WindowMaximized);
	if (config.value("window/fullscreen", false).toBool())
		setWindowState(Qt::WindowFullScreen);

	autosave.setParent(this);
	autosave.setObjectName("saveTimer");
	autosave.setTimerType(Qt::PreciseTimer);
	autosave.setInterval(qBound(1, config.value("save/minutes", 10).toInt(), 1440) * 60000);
	connect(&autosave, &QTimer::timeout, this, &Window::saveAutomatically);
	caption->automatic->setChecked(config.value("save/enabled", true).toBool());
	if (caption->automatic->isChecked())
		autosave.start();
	connect(caption->automatic, &QCheckBox::toggled, this,
			[this, ini](bool on)
			{
				QSettings(ini, QSettings::IniFormat).setValue("save/enabled", on);
				if (on)
					autosave.start();
				else
					autosave.stop();
			});
	auto settings = bar->addAction(uiText("设置"));
	settings->setObjectName("settings");
	settings->setShortcut(QKeySequence("Ctrl+,"));
	bar->addSeparator();
	auto body = new QWidget;
	auto layout = new QHBoxLayout(body);
	body->setObjectName("workspace");
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	edit = new Editor;
	auto outline = new Outline(edit);
	outline->newWindow = [this]
	{
		newWindow(true);
	};
	edit->ensureSaved = [this]
	{
		return !path.isEmpty() || save({});
	};
	edit->literalTab = config.value("view/literalTab", true).toBool();
	edit->imageInSameFolder = config.value("view/imageInSameFolder", false).toBool();
	edit->imageFolder = config.value("view/imageFolder", ".images").toString();
	edit->firstIndent = config.value("view/firstIndent", false).toBool();
	outline->files->open = [this](QString file)
	{
		if (confirm())
			load(file);
	};
	outline->hide();
	layout->addWidget(outline);
	regions[1] = bar;
	regions[2] = outline;
	regions[3] = edit;
	edit->backdrop = &background;
	outline->setAttribute(Qt::WA_StyledBackground);
	auto paper = new QVBoxLayout;
	class LineGutter final : public QWidget
	{
		Editor *editor;

	  public:
		explicit LineGutter(Editor *e) : editor(e)
		{
			setFixedWidth(16);
			setCursor(Qt::PointingHandCursor);
		}
		void mousePressEvent(QMouseEvent *event) override
		{
			if (event->button() == Qt::LeftButton)
				editor->selectVisualLine(editor->viewport()->mapFromGlobal(event->globalPosition().toPoint()).y());
		}
	};
	layout->addWidget(new LineGutter(edit));
	paper->setContentsMargins(0, 0, 16, 0);
	paper->addWidget(edit);
	layout->addLayout(paper, 1);
	auto edge = new EditorScrollBar(edit);
	edge->setObjectName("edgeScroll");
	layout->addWidget(edge);
	edge->hide();
	auto inner = edit->verticalScrollBar();
	edit->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	edit->bindEdge(edge);
	edit->openMarkdown = [this](QString fileName)
	{
		Window *target = nullptr;
		for (auto w : QApplication::topLevelWidgets())
		{
			auto other = dynamic_cast<Window *>(w);
			if (other && Reading::key(other->path) == Reading::key(fileName))
			{
				target = other;
				break;
			}
		}
		if (!target)
		{
			target = newWindow();
			if (!target->load(fileName))
			{
				target->close();
				return;
			}
		}
		if (target->isMinimized())
			target->showNormal();
		target->raise();
		target->activateWindow();
#ifdef _WIN32
		SetForegroundWindow(reinterpret_cast<HWND>(target->winId()));
#endif
	};
	connect(inner, &QScrollBar::valueChanged, edge,
			[=, this](int value)
			{
				// Keep the viewport geometry fixed while scrolling.
				if (!background.image.isNull())
					edit->viewport()->update();
				if (value && welcome)
					welcome->hide();
			});
	welcome = new WelcomeButton(body);
	welcome->setObjectName("welcome");
	welcome->setCursor(Qt::PointingHandCursor);
	welcome->hide();
	connect(welcome, &QPushButton::clicked, this, &Window::resumeReading);
	auto stack = new QStackedWidget;
	stack->addWidget(body);
	setCentralWidget(stack);
	setFocusProxy(edit);
	position = new QLabel;
	statusBar()->addWidget(position);
	words = new QToolButton;
	words->setObjectName("wordCount");
	words->setToolTip(uiText("点击切换是否统计 Markdown 标注"));
	words->setCursor(Qt::PointingHandCursor);
	statusBar()->addWidget(words);
	statusBar()->addWidget(new QWidget, 1);
	connect(words, &QToolButton::clicked, this,
			[this]
			{
				countMarkup = !countMarkup;
				QSettings(settingsPath, QSettings::IniFormat).setValue("view/countMarkup", countMarkup);
				updateWordCount();
			});
	countTimer.setSingleShot(true);
	connect(&countTimer, &QTimer::timeout, this, &Window::updateWordCount);
	connect(edit->document(), &QTextDocument::contentsChange, this,
			[this](int pos, int removed, int added)
			{
				if (removed || added)
				{
					countTimer.start(75);
					broadcastChange(pos, removed, added);
				}
			});
	buildStatusBar();
	statusBar()->setSizeGripEnabled(false);
	QHash<QAction *, Symbol> symbols;
	auto add = [&](Symbol symbol, QString label, const QKeySequence &key, auto callback)
	{
		auto action = bar->addAction(toolbar::icon(symbol), label, this, callback);
		symbols.insert(action, symbol);
		action->setShortcut(key);
		action->setToolTip(label + "  " + key.toString());
		return action;
	};
	auto blank = add(Symbol::New, uiText("新建"), QKeySequence::New,
					 [this]
					 {
						 if (hasDocument())
							 newWindow();
						 else
							 load({});
					 });
	auto open = add(Symbol::Open, uiText("打开"), QKeySequence::Open,
					[settings]
					{
						settings->trigger();
					});
	open->setObjectName("openDocument");
	auto quick = [&](Symbol symbol, QString text, auto fn)
	{
		auto action = new QAction(toolbar::icon(symbol), text, this);
		symbols.insert(action, symbol);
		connect(action, &QAction::triggered, this, fn);
		caption->attach(action);
		return action;
	};
	quick(Symbol::Save, uiText("保存  Ctrl+S"),
		  [this]
		  {
			  save(path);
		  })
		->setShortcut(QKeySequence::Save);
	auto tool = [&](Symbol symbol, QString label, auto callback)
	{
		auto a = bar->addAction(toolbar::icon(symbol), label, this, callback);
		symbols.insert(a, symbol);
		auto b = qobject_cast<QToolButton *>(bar->widgetForAction(a));
		b->setToolButtonStyle(Qt::ToolButtonIconOnly);
		b->setFocusPolicy(Qt::NoFocus);
		return a;
	};
	auto undo = quick(Symbol::Undo, uiText("撤销  Ctrl+Z"),
					  [this]
					  {
						  if (!edit->isReadOnly())
							  edit->undo();
					  });
	auto redo = quick(Symbol::Redo, uiText("重做  Ctrl+Y"),
					  [this]
					  {
						  if (!edit->isReadOnly())
							  edit->redo();
					  });
	undo->setEnabled(false);
	redo->setEnabled(false);
	connect(edit, &Editor::undoAvailable, undo, &QAction::setEnabled);
	connect(edit, &Editor::redoAvailable, redo, &QAction::setEnabled);
	bar->addSeparator();
	auto style = [&](Symbol symbol, QString label, QString tag, QKeySequence key = {})
	{
		auto a = tool(symbol, label,
					  [this, tag]
					  {
						  toggleStyle(tag);
					  });
		if (!key.isEmpty())
		{
			a->setShortcut(key);
			a->setToolTip(label + "  " + key.toString());
		}
	};
	style(Symbol::Bold, uiText("加粗"), "**", QKeySequence::Bold);
	style(Symbol::Italic, uiText("斜体"), "*", QKeySequence::Italic);
	style(Symbol::Strike, uiText("删除线"), "~~");
	style(Symbol::Code, uiText("行内代码"), "`");
	bar->addSeparator();
	auto view = [&](QString label, QString id, QKeySequence shortcut, auto callback)
	{
		auto a = bar->addAction(label, this, callback);
		a->setObjectName(id);
		a->setCheckable(true);
		a->setShortcut(shortcut);
		a->setToolTip(label + "   " + shortcut.toString());
		return a;
	};
	auto formula = bar->addAction(uiText("公式"), this,
								  [this]
								  {
									  edit->insertFormula();
								  });
	formula->setObjectName("insertFormula");
	formula->setShortcut(QKeySequence("Alt+="));
	formula->setToolTip(uiText("插入公式  Alt+="));
	auto convertMath = bar->addAction(
		uiText("转换公式"), this,
		[this]
		{
			if (!edit->isReadOnly() &&
				QMessageBox::question(this, uiText("转换公式"), uiText("将全文中成对的 AI 式公式标记转换为美元符号标记？")) ==
					QMessageBox::Yes)
				edit->convertFormulaMarks();
		});
	convertMath->setObjectName("convertFormula");
	bar->addSeparator();
	auto tabs = view("Tab", "literalTab", QKeySequence(),
					 [this, ini](bool on)
					 {
						 edit->literalTab = on;
						 QSettings(ini, QSettings::IniFormat).setValue("view/literalTab", on);
					 });
	tabs->setChecked(edit->literalTab);
	tabs->setToolTip(uiText("启用时输入 Tab，关闭时输入四个空格"));
	auto convertTab = bar->addAction(uiText("转换 Tab"), this,
									 [this]
									 {
										 if (!edit->isReadOnly())
											 pickEncoding(3);
									 });
	convertTab->setObjectName("convertTabs");
	bar->addSeparator();
	view(uiText("源码"), "sourceMode", QKeySequence(Qt::CTRL | Qt::Key_Slash),
		 [this](bool on)
		 {
			 edit->setSourceMode(on);
		 });
	auto viewAction = view(uiText("视图"), "outlineMode", QKeySequence(Qt::CTRL | Qt::Key_Backslash),
						   [this, outline, ini](bool on)
						   {
							   QSettings(ini, QSettings::IniFormat).setValue("view/outline", on);
							   outline->setVisible(on);
							   if (on)
								   outline->rebuild();
						   });
	viewAction->setChecked(config.value("view/outline", true).toBool());
	outline->setVisible(viewAction->isChecked());
	edit->doubleBreak = config.value("view/doubleBreak", true).toBool();
	auto marks = tool(Symbol::Marks, uiText("显示换行标记"),
					  [this, ini](bool checked)
					  {
						  edit->setShowBreaks(checked);
						  QSettings prefs(ini, QSettings::IniFormat);
						  prefs.setValue("view/showBreaks", checked);
						  prefs.sync();
						  if (prefs.status() != QSettings::NoError)
							  statusBar()->showMessage(uiText("无法保存换行标记设置，请检查程序目录的写入权限。"), 5000);
					  });
	marks->setObjectName("showBreaks");
	auto markButton = static_cast<QToolButton *>(bar->widgetForAction(marks));
	markButton->setObjectName("marksButton");
	markButton->installEventFilter(this);
	marks->setCheckable(true);
	marks->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_8));
	marks->setToolTip(uiText("显示或隐藏换行标记  Ctrl+Shift+8"));
	marks->setChecked(QSettings(ini, QSettings::IniFormat).value("view/showBreaks", true).toBool());
	edit->setShowBreaks(marks->isChecked());
	auto themes = new QActionGroup(this);
	auto dark = new QAction(uiText("深色"), this);
	auto light = new QAction(uiText("浅色"), this);
	for (auto item : {dark, light})
	{
		item->setCheckable(true);
		themes->addAction(item);
	}
	light->setObjectName("lightTheme");
	dark->setObjectName("darkTheme");
	auto customize = new QAction(uiText("组件样式"), this);
	customize->setObjectName("customize");
	auto reset = new QAction(uiText("恢复 100% 缩放"), this);
	connect(reset, &QAction::triggered, this,
			[this]
			{
				edit->setZoom(100);
			});
	reset->setShortcut(QKeySequence("Ctrl+0"));
	addAction(reset);
	auto notifyZoom = edit->zoomChanged;
	edit->zoomChanged = [notifyZoom, outline](int percent)
	{
		outline->rebuild();
		notifyZoom(percent);
	};
	auto saveAs = new QAction(uiText("另存为"), this);
	connect(saveAs, &QAction::triggered, this,
			[this]
			{
				save({});
			});
	saveAs->setShortcut(QKeySequence::SaveAs);
	addAction(saveAs);
	auto sample = new QAction(uiText("打开教程"), this);
	connect(sample, &QAction::triggered, this,
			[this]
			{
				auto target = hasDocument() ? newWindow() : this;
				if (target->load(qApp->applicationDirPath() + "/examples/tutorial.md"))
				{
					target->path.clear();
					target->edit->setBase({});
					target->updateAccess();
					target->status();
				}
			});
	auto apply = [this, symbols, outline, ini](bool isLight, bool reload = true)
	{
		QSettings config(ini, QSettings::IniFormat);
		if (reload)
		{
			bool flip = !background.file.isEmpty() && isLight != background.light;
			background.load(config, isLight);
			if (flip && config.value("view/light", !isLight).toBool() != isLight)
			{
				background.brightness = isLight ? 50 : -50;
				config.setValue("view/brightness", background.brightness);
			}
		}
		else
			background.light = isLight;
		auto accent = QColor(background.accent);
		if (!accent.isValid())
			accent = theme::rose;
		setProperty("accent", accent.name());
		setProperty("lightUI", isLight);
		if (regions[0])
			static_cast<appearance::Preferences *>(regions[0])->browse->setIcon(toolbar::icon(Symbol::Open, isLight));
		for (auto i = symbols.cbegin(); i != symbols.cend(); ++i)
			i.key()->setIcon(toolbar::icon(i.value(), isLight, accent));

		auto sheet =
			theme::style(R"(
        QWidget#caption {background:#141414;}
        QWidget#caption QLabel,QWidget#caption QCheckBox,QWidget#caption QToolButton {color:#ffffff;background:transparent;}
        QWidget#caption QToolButton:hover,QWidget#caption QToolButton#maximize[snapHover="true"] {background:#383838;}
        QWidget#caption QToolButton#minimize,QWidget#caption QToolButton#maximize,QWidget#caption QToolButton#closeWindow {
            font-family:"Segoe MDL2 Assets";font-size:11px;border-radius:0;padding:0;}
        QWidget#caption QToolButton#closeWindow:hover {background:#c42b1c;color:white;}
        QLineEdit#search {border:1px solid #383838;border-radius:5px;color:#ffffff;background:#303030;padding:1px 5px;}
        QWidget#outline {background:#141414;border:1px solid #383838;}
        QPushButton#welcome {background:transparent;color:#ffffff;border:1px solid #9a9a9a;text-align:left;padding:12px;}
        QWidget#preferences QTreeWidget#recentFiles {border:none;outline:none;}
        QWidget#preferences QHeaderView,QWidget#preferences QHeaderView QWidget {background:transparent;}
        QWidget#preferences QHeaderView::section {background:transparent;color:#9a9a9a;padding:8px;border:none;border-bottom:1px solid #383838;}
        QTabBar::tab {padding:8px 14px;background:transparent;color:#ffffff;border-bottom:3px solid transparent;}
        QTabBar::tab:hover:!selected {border-bottom-color:#9a9a9a;}
        QWidget#outline QLabel,QWidget#outline QListWidget,QToolButton#newWindow {color:#ffffff;}
        QTreeWidget#headings {background:#141414;color:#ffffff;border:none;outline:none;}
        QToolButton#preface {background:#303030;color:#88abda;padding:2px;font-size:16px;}
        QWidget#preferences, QWidget#preferences QWidget {background:#141414;color:#ffffff;}
        QWidget#preferences {border-top:1px solid #383838;}
        QWidget#preferences QWidget#side, QWidget#preferences QListWidget {background:#141414;border:none;outline:none;}
        QWidget#preferences QWidget#side QPushButton {background:transparent;border:none;padding:0;}
        QWidget#preferences QFrame#settingsRule {background:#9a9a9a;border:none;}
        QWidget#preferences QPushButton, QWidget#preferences QComboBox, QWidget#preferences QLineEdit {
            color:#ffffff;background:#303030;padding:6px;border:1px solid #383838;border-radius:4px;}
        QWidget#preferences QPushButton:hover {background:#344d68;}
        QWidget#preferences QCheckBox {spacing:8px;}
        QMainWindow, QWidget#workspace {background:#141414;color:#ffffff;}
        QToolBar {background:#141414;border:none;border-bottom:1px solid #383838;padding:7px 12px;spacing:2px;}
        QToolBar::separator {width:1px;background:#383838;margin:5px 7px;}
        QToolBar QToolButton {color:#ffffff;min-height:22px;border-radius:0;border-bottom:3px solid transparent;background:transparent;}
        QToolBar QToolButton:hover:!checked {border-bottom-color:#9a9a9a;background:transparent;}
        QToolBar QToolButton:pressed {background:#303030;}
        QToolBar QToolButton:disabled {color:#9a9a9a;}
        QToolBar QLabel,QToolButton,QStatusBar QLabel {background:transparent;}
        QToolButton {padding:5px 6px;border:0;border-radius:5px;}
        QToolButton:hover,QMenu::item:selected {background:#303030;color:#66ccff;}
        QToolButton::menu-indicator {image:none;}
        QMenu {color:#ffffff;background:#000000;border:1px solid #383838;padding:5px;}
        QMenu::item {padding:7px 28px;}
        QMenu::item:disabled {color:#9a9a9a;}
        QMenu::separator {height:1px;background:#383838;margin:4px 6px;}
        QStatusBar {background:#141414;color:#88abda;border-top:1px solid #383838;padding:3px 14px;}
        QStatusBar::item {border:none;}
        QStatusBar QToolButton {color:#ffffff;padding:2px 6px;}
        QStatusBar QLabel {color:#9a9a9a;font-size:12px;}
        QPlainTextEdit {background:#000000;color:#ffffff;border:1px solid #383838;border-top:0;border-bottom:0;
            selection-background-color:#344d68;selection-color:#ffffff;}
        QMenu::indicator:checked {background:#88abda;border-radius:4px;width:8px;height:8px;}
    )",
						 isLight) +
			QString("QWidget#preferences QWidget#side, QWidget#preferences QListWidget#sections, QWidget#preferences "
					"QListWidget#sections QWidget {background:%1;}")
				.arg(isLight ? "#e7ecf3" : "#212624") +
			QString("QPushButton#welcome:hover {color:%1;} QLineEdit#search:focus {border-color:%1;}"
					"QToolBar QToolButton:checked,QTabBar::tab:selected {border-bottom:3px solid "
					"%1;color:%1;font-weight:bold;}"
					"QWidget#outline QListWidget {background:transparent;border:none;outline:none;}"
					"QWidget#preferences QPushButton:hover {border-color:%1;}"
					"QWidget#preferences QLineEdit:focus,QWidget#preferences QComboBox:focus,"
					"QWidget#preferences QComboBox:editable:focus {border:1px solid %1;border-bottom:2px solid %1;}"
					"QWidget#preferences QToolButton:hover {background:rgba(128,128,128,42);color:%1;} "
					"QToolButton:hover,QMenu::item:selected {color:%1;}")
				.arg(accent.name()) +
			(background.image.isNull() ? QString() : QString(R"(
        QWidget#caption,QStatusBar,QWidget#workspace,QWidget#outline,QTreeWidget#headings,QPlainTextEdit,QToolBar,
        QWidget#preferences,QWidget#preferences QWidget,QWidget#preferences QWidget#side,
        QWidget#preferences QListWidget,QWidget#preferences QListWidget#sections,
        QWidget#preferences QListWidget#sections QWidget {background:transparent;}
        )"));
		if (styleSheet() != sheet)
		{
			setStyleSheet(sheet);
			ui::refresh(this, font());
		}
		update();
		if (!regions[0])
		{
			auto resolved = appearance::resolve(appearance::load(ini, isLight), font().family());
			bool changed = edit->isLight() != isLight || !cam::equalEntries(edit->componentStyles(), resolved);
			edit->setAppearance(isLight, resolved);
			if (changed)
				outline->rebuild();
		}
	};
	auto systemLight = []
	{
		auto scheme = qApp->styleHints()->colorScheme();
		return scheme == Qt::ColorScheme::Light ||
			   (scheme == Qt::ColorScheme::Unknown && qApp->palette().window().color().lightness() > 128);
	};
	auto follows = [ini]
	{
		QSettings settings(ini, QSettings::IniFormat);
		return settings.value("view/followSystem", !settings.contains("view/light")).toBool();
	};
	const bool initial = follows() ? systemLight() : config.value("view/light").toBool();
	connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this,
			[=, this]
			{
				if (regions[0] || !follows())
					return;
				(systemLight() ? light : dark)->setChecked(true);
				apply(systemLight());
			});
	(initial ? light : dark)->setChecked(true);
	apply(initial);
	edit->setZoom(config.value("window/zoom", 100).toInt());
	connect(themes, &QActionGroup::triggered, this,
			[this, apply, ini, light](QAction *action)
			{
				apply(action == light);
				QSettings prefs(ini, QSettings::IniFormat);
				prefs.setValue("view/followSystem", false);
				prefs.setValue("view/light", action == light);
				prefs.setValue("view/manualLight", action == light);
				prefs.sync();
				if (prefs.status() != QSettings::NoError)
					statusBar()->showMessage(uiText("主题已切换，但无法保存设置，请检查程序目录的写入权限。"), 5000);
			});
	auto showPrefs = [=, this](int section)
	{
		if (stack->currentWidget() != body)
			return;
		if (QFileInfo::exists(historyFile))
			history.load(historyFile);
		endPicker();
		welcome->hide();
		int savedY = edit->pixelPosition();
		auto savedPath = path;
		auto original = light->isChecked();
		auto page =
			new appearance::Preferences(appearance::load(ini, original), original, font(), marks->isChecked(), saveAs,
										background, history, autoResume, edit->lineSpacing, edit->firstIndent,
										path.isEmpty() ? QString() : QFileInfo(path).absolutePath());
		regions[0] = page;
		for (auto btn : page->findChildren<QPushButton *>())
		{
			if (!btn->property("exportMode").isValid())
				continue;
			connect(
				btn, &QPushButton::clicked, page,
				[this, btn]
				{
					int mode = btn->property("exportMode").toInt();
					QString ext = mode < 4 ? "html" : mode < 6 ? "pdf" : "docx";
					QString stem = path.isEmpty()
									   ? uiText("未命名")
									   : QFileInfo(path).absolutePath() + "/" + QFileInfo(path).completeBaseName();
					auto dest =
						mode == 3
							? QFileDialog::getExistingDirectory(this, uiText("选择打包位置"), QFileInfo(stem).absolutePath())
							: QFileDialog::getSaveFileName(this, uiText("导出 ") + ext.toUpper(), stem + "." + ext,
														   ext.toUpper() + " (*." + ext + ")");
					if (dest.isEmpty())
						return;
					if (mode == 3)
						dest += "/" + QFileInfo(stem).fileName() + "-export";
					if (mode == 2)
					{
						auto css = QFileInfo(dest).dir().filePath(QFileInfo(dest).completeBaseName() + ".css");
						if (QFileInfo::exists(css) &&
							QMessageBox::question(this, uiText("导出"), uiText("覆盖已有样式表？\n") + css) != QMessageBox::Yes)
							return;
					}
					if (!exportDocument(dest, mode))
						QMessageBox::warning(this, uiText("导出失败"),
											 uiText("请检查文件路径、引用的资源和写入权限。打包时请确保目标子目录不存在。"));
					else
						QMessageBox::information(this, uiText("导出完成"), QDir::toNativeSeparators(dest));
				});
		}
		connect(page->nav, &QListWidget::currentRowChanged, page,
				[this, page](int index)
				{
					if (index == 4)
						populateInformation(page->information);
				});
		page->alternate = appearance::load(ini, !original);
		page->follow->setChecked(follows());
		page->mode->setEnabled(!page->follow->isChecked());
		page->setProperty("manualDark",
						  !QSettings(ini, QSettings::IniFormat).value("view/manualLight", original).toBool());
		auto syncTheme = [page, systemLight]
		{
			bool follow = page->follow->isChecked();
			page->mode->setEnabled(!follow);
			if (follow)
			{
				page->mode->setChecked(!systemLight());
			}
			else
				page->mode->setChecked(page->property("manualDark").toBool());
		};
		connect(page->follow, &QCheckBox::toggled, page,
				[page, syncTheme](bool follow)
				{
					if (follow)
						page->setProperty("manualDark", page->mode->isChecked());
					syncTheme();
				});
		connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, page, syncTheme);
		const auto oldFamily = font().family();
		connect(page->uiFont, &QFontComboBox::currentFontChanged, page,
				[this, page](const QFont &selected)
				{
					if (regions[0] == page && QFontDatabase::hasFamily(selected.family()))
						ui::applyFont(this, selected.family());
				});
		caption->preferences(true);
		page->doubleBreak->setChecked(edit->doubleBreak);
		page->sameImageFolder->setChecked(edit->imageInSameFolder);
		page->imageFolder->setText(edit->imageFolder);
		page->imageFolder->setEnabled(!edit->imageInSameFolder);
		page->language->setCurrentIndex(page->language->findData(locale_ui::choose(QSettings(settingsPath,QSettings::IniFormat).value("view/language").toString())));
        page->automatic->setChecked(caption->automatic->isChecked());
		page->minutes->setValue(autosave.interval() / 60000);
		page->minutes->setEnabled(page->automatic->isChecked());
		auto preview = [this, page, apply]
		{
			bool original = !page->mode->isChecked();
			bool wasEmpty = background.image.isNull();
			if (regions[0] != page)
				return;
			if (background.file != page->imagePath->text() || background.enabled != page->imageEnabled->isChecked())
			{
				background.enabled = page->imageEnabled->isChecked();
				background.file = page->imagePath->text();
				background.readImage();
				if (background.enabled && !background.file.isEmpty() && background.image.isNull())
				{
					QMessageBox::warning(page, uiText("背景图片"), uiText("图片解码失败，请重新选择。"));
					page->imagePath->clear();
					return;
				}
			}
			if (background.crop!=page->crop){
                background.crop=page->crop;
                background.plain={};
                background.frost={};
            }
            if (background.brightness != page->brightness->value())
			{
				background.brightness = page->brightness->value();
				background.plain = {};
				background.frost = {};
			}
			for (int i = 0; i < 4; ++i)
				background.glass[i] = page->blur[i]->isChecked();
			QColor accent(page->accent->text());
			if (!accent.isValid())
				accent = theme::rose;
			if (original != background.light || wasEmpty != background.image.isNull() ||
				property("accent").toString() != accent.name())
			{
				background.accent = page->accent->text();
				background.frost = {};
				background.plain = {};
				apply(original, false);
			}
			update();
			page->update();
		};
		page->cropChanged=preview;
        connect(page->mode, &QCheckBox::toggled, page,
				[page, preview]
				{
					page->setProperty("changedTheme", true);
					if (!page->imagePath->text().isEmpty())
						page->brightness->setValue(page->mode->isChecked() ? -50 : 50);
					preview();
				});
		connect(page->accent, &QLineEdit::textChanged, page, preview);
		preview();
		connect(page->imageEnabled, &QCheckBox::toggled, page, preview);
		connect(page->imagePath, &QLineEdit::textChanged, page,
				[page, preview](const QString &value)
				{
					if (!value.isEmpty() && qAbs(page->brightness->value()) == 50)
						page->brightness->setValue(page->mode->isChecked() ? -50 : 50);
					preview();
				});
		connect(page->brightness, &QSlider::valueChanged, page, preview);
		for (auto box : page->blur)
			connect(box, &QCheckBox::toggled, page, preview);
		stack->addWidget(page);
		page->nav->setCurrentRow(section);
		stack->setCurrentWidget(page);
		bar->hide();
		statusBar()->hide();
		ui::refresh(page, font());
		page->nav->setFocus();
		auto closePage = [=, this]
		{
			regions[0] = nullptr;
			caption->setStyleSheet({});
			caption->preferences(false);
			update();
			stack->setCurrentWidget(body);
			stack->removeWidget(page);
			page->setParent(nullptr);
			page->deleteLater();
			bar->show();
			statusBar()->show();
			edit->setFocus();
			QTimer::singleShot(0, edit,
							   [this, savedY, savedPath]
							   {
								   if (path == savedPath)
									   edit->restorePosition(savedY);
							   });
		};
		page->openRecent = [=, this](QString file, bool readOnly)
		{
			page->back->click();
			if (stack->currentWidget() == body)
			{
				auto target = hasDocument() ? newWindow() : this;
				if (target->load(file))
				{
					target->readOnlyView = readOnly;
					target->updateAccess();
					target->status();
				}
				else if (target != this)
					target->close();
			}
		};
		auto launch = [=](QAction *action)
		{
			page->back->click();
			if (stack->currentWidget() == body)
				action->trigger();
		};
		connect(page->blank, &QToolButton::clicked, page,
				[=]
				{
					launch(blank);
				});
		connect(page->sample, &QToolButton::clicked, page,
				[=]
				{
					launch(sample);
				});
		connect(page->browse, &QToolButton::clicked, page,
				[this, page]
				{
					auto file = QFileDialog::getOpenFileName(
						this, uiText("打开 Markdown"), path, uiText("Markdown (*.md *.markdown *.mdown *.mkd *.txt);;所有文件 (*)"));
					if (!file.isEmpty())
						page->openRecent(file, false);
				});
		page->discard = [=, this]
		{
			ui::applyFont(this, oldFamily);
			bool restore = follows() ? systemLight() : original;
			(restore ? light : dark)->setChecked(true);
			closePage();
			apply(restore);
		};
		connect(
			page->back, &QPushButton::clicked, page,
			[=, this]
			{
				bool next = !page->mode->isChecked();
				auto face = ui::font(page->uiFont->currentFont().family()).family();
				QSettings prefs(ini, QSettings::IniFormat);
				auto folder = page->imageFolder->text().trimmed();
				if (!page->sameImageFolder->isChecked() && (!page->imageFolder->hasAcceptableInput() || folder == "." ||
															folder == ".." || folder.endsWith('.')))
				{
					QMessageBox::warning(page, uiText("图片文件夹"), uiText("请输入有效的子文件夹名称。"));
					return;
				}
				if (!page->accent->hasAcceptableInput())
				{
					QMessageBox::warning(page, uiText("强调色"), uiText("请输入 #RRGGBB 格式的颜色，或留空。"));
					return;
				}
				autosave.setInterval(page->minutes->value() * 60000);
				caption->automatic->setChecked(page->automatic->isChecked());
				prefs.setValue("save/minutes", page->minutes->value());
				prefs.setValue("view/language",page->language->currentData());
                prefs.setValue("view/crop",page->crop);
                prefs.setValue("view/font", face);
				prefs.setValue("view/followSystem", page->follow->isChecked());
				prefs.setValue("view/light", next);
				prefs.setValue("view/manualLight",
							   page->follow->isChecked() ? !page->property("manualDark").toBool() : next);
				prefs.setValue("view/accent", page->accent->text());
				edit->doubleBreak = page->doubleBreak->isChecked();
				prefs.setValue("view/doubleBreak", edit->doubleBreak);
				edit->setLineSpacing(page->lineSpacing->value());
				prefs.setValue("view/lineSpacing", edit->lineSpacing);
				edit->firstIndent = page->firstIndent->isChecked();
				prefs.setValue("view/firstIndent", edit->firstIndent);
				edit->project();
				edit->imageInSameFolder = page->sameImageFolder->isChecked();
				edit->imageFolder = folder;
				prefs.setValue("view/imageInSameFolder", edit->imageInSameFolder);
				prefs.setValue("view/imageFolder", edit->imageFolder);
				prefs.setValue("view/imageEnabled", page->imageEnabled->isChecked());
				prefs.setValue("view/image", page->imagePath->text());
				prefs.setValue("view/brightness", page->brightness->value());
				for (int i = 0; i < 4; ++i)
					prefs.setValue("view/blur" + QString::number(i), page->blur[i]->isChecked());
				autoResume = page->resume->isChecked();
				prefs.setValue("view/resume", autoResume);
				Reading latest;
				if (latest.load(historyFile))
				{
					for (auto it = latest.entries.cbegin(); it != latest.entries.cend(); ++it)
					{
						auto key = it.key();
						if (!history.entries.contains(key))
							page->history.entries.insert(key, it.value());
						else if (page->history.entries.contains(key) && it->closed > page->history.entries[key].closed)
						{
							auto &row = page->history.entries[key];
							bool star = row.starred;
							row = it.value();
							row.starred = star;
						}
					}
				}
				history = page->history;
				bool wroteHistory = history.save(historyFile);
				prefs.sync();
				ui::applyFont(this, face);
				auto saved = appearance::save(ini, next, page->styles);
				if (page->property("changedTheme").toBool())
					saved = appearance::save(ini, !next, page->alternate) && saved;
				if (marks->isChecked() != page->breaks->isChecked())
					marks->trigger();
				(next ? light : dark)->setChecked(true);
				closePage();
				apply(next);
				if (!wroteHistory || !saved || prefs.status() != QSettings::NoError)
					statusBar()->showMessage(uiText("无法保存设置，请检查程序目录写入权限。"), 5000);
			});
	};
	connect(settings, &QAction::triggered, this,
			[showPrefs]
			{
				showPrefs(0);
			});
	connect(customize, &QAction::triggered, this,
			[showPrefs]
			{
				showPrefs(3);
			});
	caption->search->installEventFilter(this);
	new QShortcut(QKeySequence::Find, this,
				  [this]
				  {
					  if (regions[0])
						  return;
					  endPicker();
					  caption->search->setFocus();
					  caption->search->selectAll();
				  });
	new QShortcut(QKeySequence(Qt::Key_F3), this,
				  [this]
				  {
					  if (!regions[0])
						  findText(1);
				  });
	new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3), this,
				  [this]
				  {
					  if (!regions[0])
						  findText(-1);
				  });
	searchDelay.setSingleShot(true);
	connect(&searchDelay, &QTimer::timeout, this,
			[this]
			{
				if (!encodingList && caption->search->hasFocus())
					findText(0);
			});
	connect(caption->search, &QLineEdit::textChanged, this,
			[this]
			{
				if (encodingList)
					filterEncoding();
				else
					searchDelay.start(140);
			});
	connect(caption->skip, &QAction::toggled, this,
			[this]
			{
				findText(0);
			});
	connect(edit, &Editor::cursorPositionChanged, this, &Window::status);
	connect(edit->document(), &QTextDocument::modificationChanged, this, &Window::status);
	load({});
	edit->setLineSpacing(config.value("view/lineSpacing", 1.0).toDouble());
}
Window::~Window()
{
	session->views.removeAll(this);
}
bool Window::hasDocument() const
{
	return !source().isEmpty();
}
void Window::detachSession()
{
	if (session->views.size() < 2)
		return;
	session->views.removeAll(this);
	session = std::make_shared<Shared>();
	session->views.append(this);
}
Window *Window::newWindow(bool same)
{
	auto other = new Window(profileOverride);
	other->setAttribute(Qt::WA_DeleteOnClose);
	if (same)
	{
		other->file = file;
		other->path = path;
		other->history = history;
		other->readOnlyView = readOnlyView;
		other->edit->setPlainText(source());
		other->edit->document()->setModified(edit->document()->isModified());
		other->edit->setBase(edit->basePath());
		other->updateAccess();
		static_cast<Outline *>(other->regions[2])->files->setDocument(path);
		auto c = other->edit->textCursor();
		c.setPosition(edit->textCursor().anchor());
		c.setPosition(edit->textCursor().position(), QTextCursor::KeepAnchor);
		other->edit->setTextCursor(c);
		other->session->views.removeAll(other);
		other->session = session;
		session->views.append(other);
		other->status();
		other->updateWordCount();
		other->edit->project();
	}
	other->show();
	other->raise();
	other->activateWindow();
	return other;
}
void Window::broadcastChange(int pos, int removed, int added)
{
	if (session->syncing || session->views.size() < 2)
		return;
	QScopedValueRollback<bool> guard(session->syncing, true);
	auto raw = source();
	QString insert = raw.mid(pos, added);
	for (auto other : session->views)
	{
		if (other == this)
			continue;
		auto doc = other->edit->document();
		// The two views have distinct layout and caret state; mirror only source edits.
		QTextCursor change(doc);
		int end = doc->characterCount() - 1;
		change.setPosition(qBound(0, pos, end));
		change.setPosition(qBound(0, pos + removed, end), QTextCursor::KeepAnchor);
		change.beginEditBlock();
		change.insertText(insert);
		change.endEditBlock();
		doc->setModified(true);
		other->status();
		other->edit->viewport()->update();
		if (other->source() != raw)
		{
			other->edit->setPlainText(raw);
			doc->setModified(true);
		}
	}
}
void Window::broadcastSaved()
{
	for (auto other : session->views)
	{
		if (other == this)
			continue;
		other->file = file;
		other->path = path;
		other->edit->setBase(edit->basePath());
		other->updateAccess();
		static_cast<Outline *>(other->regions[2])->files->setDocument(path);
		other->edit->document()->setModified(false);
		other->status();
	}
}
void Window::keyPressEvent(QKeyEvent *event)
{
	if (event->key() == Qt::Key_Escape)
	{
		if (auto page = findChild<QWidget *>("preferences"); page && page->isVisible())
		{
			static_cast<appearance::Preferences *>(page)->discard();
			event->accept();
			return;
		}
	}
	QMainWindow::keyPressEvent(event);
}
void Window::toggleStyle(const QString &tag)
{
	if (edit->isReadOnly())
		return;
	auto c = edit->textCursor();
	const int first = c.selectionStart(), last = c.selectionEnd(), n = tag.size();
	auto doc = edit->document();
	if (doc->findBlock(first) != doc->findBlock(last))
	{
		statusBar()->showMessage(uiText("请在同一行内选择要设置格式的文字"), 2000);
		return;
	}
	QString line = c.block().text();
	int a = first - c.block().position(), b = last - c.block().position();
	bool remove = a >= n && line.mid(a - n, n) == tag && line.mid(b, n) == tag;
	if (tag == "*" && remove && line.mid(qMax(0, a - 2), 2) == "**" && line.mid(b, 2) == "**")
		remove = line.mid(qMax(0, a - 3), 3) == "***" && line.mid(b, 3) == "***";
	c.beginEditBlock();
	c.setPosition(last);
	if (remove)
		c.setPosition(last + n, QTextCursor::KeepAnchor);
	if (remove)
		c.removeSelectedText();
	else
		c.insertText(tag);
	c.setPosition(first);
	if (remove)
		c.setPosition(first - n, QTextCursor::KeepAnchor);
	if (remove)
		c.removeSelectedText();
	else
		c.insertText(tag);
	c.endEditBlock();
	int offset = remove ? -n : n;
	c.setPosition(first + offset);
	c.setPosition(last + offset, QTextCursor::KeepAnchor);
	edit->setTextCursor(c);
	edit->setFocus();
}
QString Window::source() const
{
	// Preserve non-breaking spaces (toPlainText would replace them).
	auto s = edit->document()->toRawText();
	return s.replace(QChar::ParagraphSeparator, '\n');
}
void Window::status()
{
	auto c = edit->textCursor();
	auto title = path.isEmpty() ? QString(uiText("未命名.md")) : QFileInfo(path).fileName();
	if (edit->isReadOnly())
		title += uiText(" · 只读");
	bool dirty = edit->document()->isModified();
	caption->title(title + (dirty ? uiText(" · 未保存") : path.isEmpty() ? "" : uiText(" · 已保存到这台电脑")));
	setWindowTitle((dirty ? "* " : "") + title + " — camelliaMd");
	position->setText(QString(uiText("第 %1 行   第 %2 列")).arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1));
}
bool Window::load(const QString &target, cam::Encoding codec)
try
{
	auto incoming = target.isEmpty() ? cam::Document{} : cam::Document::open(QFileInfo(target).filesystemFilePath(), codec);
	detachSession();
	endPicker();
	remember();
	if (path.isEmpty() || target != path)
		caption->search->clear();
	if (autosave.isActive())
		autosave.start();
	welcome->hide();
	readOnlyView = false;
	file = std::move(incoming);
	path = target.isEmpty() ? QString() : QFileInfo(target).absoluteFilePath();
	static_cast<Outline *>(regions[2])->files->setDocument(path);
	edit->setBase(path.isEmpty() ? QString{} : QFileInfo(path).absolutePath());
	updateAccess();
	edit->setPlainText(QString::fromStdWString(file.text));
	edit->document()->setModified(false);
	edit->setFocus();
	edit->project();
	edit->verticalScrollBar()->setValue(0);
	if (!path.isEmpty() && QFileInfo::exists(historyFile))
		history.load(historyFile);
	if (!path.isEmpty() && history.entries.contains(Reading::key(path)))
	{
		auto v = history.entries.value(Reading::key(path));
		if (autoResume)
		{
			QTimer::singleShot(0, this,
							   [this, filePath = path]
							   {
								   if (path == filePath)
									   resumeReading();
							   });
		}
		else
		{
			auto preview = edit->document()->findBlockByNumber(v.block).text().trimmed();
			if (preview.isEmpty())
				preview = QFileInfo(path).fileName();
			welcome->setText(uiText("欢迎回来！\n从离开的位置继续  ›\n\n") +
							 fontMetrics().elidedText(preview, Qt::ElideRight, 175).replace("&", "&&") + "\n" +
							 v.when());
			welcome->setFixedSize(qMax(216, fontMetrics().horizontalAdvance(uiText("从离开的位置继续  ›")) + 34),
								  fontMetrics().height() * 5 + 36);
			welcome->move(welcome->parentWidget()->width() - welcome->width() - 20, 8);
			welcome->setProperty("glassImage", PopupGlass::capture(this, welcome));
			welcome->show();
			welcome->raise();
			QTimer::singleShot(12000, welcome,
							   [this, filePath = path]
							   {
								   if (path == filePath)
									   welcome->hide();
							   });
		}
	}
	if (!path.isEmpty())
	{
		auto &opened = history.entries[Reading::key(path)];
		opened.path = path;
		opened.closed = QDateTime::currentDateTimeUtc();
		if (!history.save(historyFile))
			statusBar()->showMessage(uiText("无法保存访问记录"), 5000);
	}
	status();
	updateWordCount();
	return true;
}
catch (const std::exception &ex)
{
	if (codec == cam::Encoding::Auto && QFileInfo(target).isReadable())
	{
		bool ok = false;
		QStringList options{"GB18030", "GBK", "Big5", "UTF-16 LE", "UTF-16 BE", "Windows-1252"};
		auto choice =
			QInputDialog::getItem(this, uiText("选择文件编码"), uiText("无法按 UTF-8 读取，请指定编码"), options, 0, false, &ok);
		using E = cam::Encoding;
		return ok && load(target,
						  QList<E>{E::GB18030, E::GBK, E::Big5, E::LE, E::BE, E::Western}.at(options.indexOf(choice)));
	}
	QMessageBox::warning(this, uiText("打开失败"),
						 QString(uiText("无法按选定编码读取文件。\n%1")).arg(QString::fromLocal8Bit(ex.what())));
	return false;
}
bool Window::save(QString target)
try
{
	if (edit->isReadOnly() && !path.isEmpty() && target == path)
		return false;
	if (target.isEmpty())
		target = QFileDialog::getSaveFileName(this, uiText("保存 Markdown"), path.isEmpty() ? uiText("未命名.md") : path,
											  uiText("Markdown (*.md);;所有文件 (*)"));
	if (target.isEmpty())
		return false;
	if (edit->isReadOnly() && Reading::key(target) == Reading::key(path))
		return false;
	auto raw = source();
	if (raw.endsWith("\n\n\n") && !edit->isReadOnly())
	{
		int at = raw.size();
		while (at && raw[at - 1] == '\n')
			--at;
		QTextCursor trim(edit->document());
		trim.setPosition(at + 2);
		trim.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
		trim.removeSelectedText();
	}
	bool changed = edit->document()->isModified();
	if (changed || target != path || !QFileInfo::exists(target))
	{
		auto text = changed ? source().toStdWString() : file.text;
		file.save(QFileInfo(target).filesystemFilePath(), text);
	}
	if (Reading::key(path) != Reading::key(target))
	{
		remember();
		welcome->hide();
	}
	path = QFileInfo(target).absoluteFilePath();
	readOnlyView = false;
	updateAccess();
	static_cast<Outline *>(regions[2])->files->setDocument(path);
	edit->setBase(QFileInfo(path).absolutePath());
	edit->project();
	edit->document()->setModified(false);
	broadcastSaved();
	status();
	return true;
}
catch (const std::exception &ex)
{
	QMessageBox::warning(this, uiText("保存失败"), QString::fromLocal8Bit(ex.what()));
	return false;
}
bool Window::confirm()
{
	if (!edit->document()->isModified())
		return true;
	QMessageBox prompt(QMessageBox::Question, uiText("尚未保存"), uiText("要保存当前文档的修改吗？"),
					   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
	prompt.button(QMessageBox::Save)->setText(uiText("保存"));
	prompt.button(QMessageBox::Discard)->setText(uiText("不保存"));
	prompt.button(QMessageBox::Cancel)->setText(uiText("取消"));
	prompt.setDefaultButton(QMessageBox::Save);
	int choice = prompt.exec();
	return choice == QMessageBox::Discard || (choice == QMessageBox::Save && save(path));
}
void Window::closeEvent(QCloseEvent *event)
{
	if (regions[0])
	{
		static_cast<appearance::Preferences *>(regions[0])->back->click();
		if (regions[0])
		{
			event->ignore();
			return;
		}
	}
	bool another = false;
	for (auto other : session->views)
		if (other != this && other->isVisible())
			another = true;
	if (another || confirm())
	{
		remember();
		QSettings settings(settingsPath, QSettings::IniFormat);
		settings.setValue("window/maximized", isMaximized());
		settings.setValue("window/fullscreen", isFullScreen());
		settings.setValue("window/zoom", edit->zoomPercent());
		settings.sync();
		detachSession();
		event->accept();
	}
	else
		event->ignore();
}

void Window::remember()
{
	if (path.isEmpty())
		return;
	if (QFileInfo::exists(historyFile))
		history.load(historyFile);
	auto &visit = history.entries[Reading::key(path)];
	auto block = edit->topBlock();
	visit.path = path;
	visit.closed = QDateTime::currentDateTimeUtc();
	visit.cursor = edit->textCursor().position();
	visit.pixel = edit->pixelPosition();
	visit.block = qMax(0, block.blockNumber());
	visit.line = qMax(0, edit->verticalScrollBar()->value() - block.firstLineNumber());
	if (!history.save(historyFile))
		statusBar()->showMessage(uiText("无法保存阅读记录"), 5000);
}
void Window::resumeReading()
{
	welcome->hide();
	auto v = history.entries.value(Reading::key(path));
	auto block = edit->document()->findBlockByNumber(qMin(v.block, edit->blockCount() - 1));
	QTextCursor cursor(block);
	if (v.cursor >= 0)
		cursor.setPosition(qMin(v.cursor, edit->document()->characterCount() - 1));
	edit->setTextCursor(cursor);
	edit->project();
	if (v.pixel >= 0)
		edit->restorePosition(v.pixel);
	else
		edit->verticalScrollBar()->setValue(block.firstLineNumber() + qMin(v.line, qMax(0, block.lineCount() - 1)));
	edit->setFocus();
}
void Window::resizeEvent(QResizeEvent *e)
{
	QMainWindow::resizeEvent(e);
	endPicker();
	if (welcome)
		welcome->move(welcome->parentWidget()->width() - welcome->width() - 20, 8);
	if (!background.image.isNull())
		update();
}
void Window::paintEvent(QPaintEvent *event)
{
	QMainWindow::paintEvent(event);
	if (background.image.isNull())
		return;
	QPainter painter(this);
	background.paint(painter, this, regions[0] ? 0 : 3);
	if (regions[0])
		return;
	painter.setClipRect(statusBar()->geometry());
	background.paint(painter, this, 1);
	painter.setClipRect(caption->geometry());
	background.paint(painter, this, 1);
	for (int i = 1; i < 3; ++i)
	{
		auto region = regions[i];
		if (!region || !region->isVisible())
			continue;
		painter.setClipRect(QRect(region->mapTo(this, QPoint()), region->size()));
		background.paint(painter, this, i);
	}
}

bool Window::eventFilter(QObject *watched, QEvent *event)
{
	if (encodingList && watched == caption->search && event->type() == QEvent::FocusOut)
		endPicker();
	if (event->type() == QEvent::KeyPress && caption && watched == caption->search)
	{
		auto key = static_cast<QKeyEvent *>(event);
		if (encodingList)
		{
			if (key->key() == Qt::Key_Escape)
			{
				endPicker();
				edit->setFocus();
				return true;
			}
			if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
			{
				acceptEncoding();
				return true;
			}
			if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down)
			{
				int d = key->key() == Qt::Key_Down ? 1 : -1;
				for (int i = encodingList->currentRow() + d; i >= 0 && i < encodingList->count(); i += d)
					if (!encodingList->item(i)->isHidden())
					{
						encodingList->setCurrentRow(i);
						break;
					}
				return true;
			}
		}
		if (key->key() == Qt::Key_Escape)
		{
			edit->setFocus();
			return true;
		}
		if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
		{
			searchDelay.stop();
			findText(key->modifiers() & Qt::ShiftModifier ? -1 : 1);
			return true;
		}
	}
	if ((event->type() == QEvent::Enter || event->type() == QEvent::Leave) && watched->objectName() == "marksButton")
	{
		auto button = static_cast<QToolButton *>(watched);
		auto icon = button->defaultAction()->icon();
		if (event->type() == QEvent::Enter)
		{
			auto color = QColor(background.accent);
			if (!color.isValid())
				color = theme::rose;
			auto active = toolbar::icon(toolbar::Symbol::Marks, background.light, color);
			button->setIcon(QIcon(active.pixmap(72, 72, QIcon::Active)));
		}
		else
			button->setIcon(icon);
	}
	return QMainWindow::eventFilter(watched, event);
}

void Window::saveAutomatically()
{
	if (edit->isReadOnly() || path.isEmpty() || !edit->document()->isModified() || QApplication::activeModalWidget() ||
		!autosave.isActive())
		return;
	try
	{
		if (!file.matchesDisk(QFileInfo(path).filesystemFilePath()))
		{
			statusBar()->showMessage(uiText("文件已被其他程序修改，已跳过自动保存。请核对后另存为。"));
			return;
		}
		file.save(QFileInfo(path).filesystemFilePath(), source().toStdWString());
		edit->document()->setModified(false);
		broadcastSaved();
		status();
		statusBar()->showMessage(uiText("已自动保存"), 2200);
	}
	catch (const std::exception &)
	{
		statusBar()->showMessage(uiText("自动保存失败，原文仍在编辑器中。请检查文件或另存为。"));
	}
}

void Window::findText(int direction)
{
	auto query = caption->search->text();
	if (query.isEmpty())
	{
		statusBar()->clearMessage();
		return;
	}
	searchDelay.stop();
	auto raw = source();
	auto index = caption->skip->isChecked() ? SearchText::visible(raw) : SearchText{raw, {}};
	auto cursor = edit->textCursor();
	int start = direction > 0 ? cursor.selectionEnd() : cursor.selectionStart();
	int first = -1, last = -1, chosen = -1, count = 0, ordinal = 0;
	auto offset = [&](int i)
	{
		return index.offsets.isEmpty() ? i : index.offsets[i];
	};
	for (int pos = 0; (pos = index.text.indexOf(query, pos, Qt::CaseInsensitive)) >= 0; pos += query.size())
	{
		if (first < 0)
			first = pos;
		last = pos;
		++count;
		if (direction < 0 ? offset(pos) < start : (chosen < 0 && offset(pos) >= start))
		{
			chosen = pos;
			ordinal = count;
		}
	}
	if (!count)
	{
		statusBar()->showMessage(uiText("未找到匹配文本"), 3500);
		return;
	}
	if (chosen < 0)
	{
		chosen = direction < 0 ? last : first;
		ordinal = direction < 0 ? count : 1;
	}
	cursor.setPosition(offset(chosen));
	cursor.setPosition(offset(chosen + query.size() - 1) + 1, QTextCursor::KeepAnchor);
	edit->setTextCursor(cursor);
	edit->ensureCursorVisible();
	statusBar()->showMessage(QString(uiText("搜索结果   %1 / %2")).arg(ordinal).arg(count), 4000);
}

bool Window::nativeEvent(const QByteArray &kind, void *message, qintptr *result)
{
#ifdef _WIN32
	auto msg = static_cast<MSG *>(message);
	if (msg->message == WM_NCCALCSIZE && msg->wParam)
	{
		if (IsZoomed(msg->hwnd))
		{
			MONITORINFO mi{sizeof(mi)};
			if (GetMonitorInfoW(MonitorFromWindow(msg->hwnd, MONITOR_DEFAULTTONEAREST), &mi))
				reinterpret_cast<NCCALCSIZE_PARAMS *>(msg->lParam)->rgrc[0] = mi.rcWork;
		}
		*result = 0;
		return true;
	}
	if (msg->message == WM_NCHITTEST && !isFullScreen())
	{
		POINT pos{short(LOWORD(msg->lParam)), short(HIWORD(msg->lParam))};
		ScreenToClient(msg->hwnd, &pos);
		if (auto button = findChild<QToolButton *>("maximize");
			button && button->isVisible() &&
			button->rect().contains(
				button->mapFrom(this, QPointF(pos.x / devicePixelRatioF(), pos.y / devicePixelRatioF()).toPoint())))
		{
			*result = HTMAXBUTTON;
			return true;
		}
	}
	if (msg->message == WM_NCMOUSEMOVE || msg->message == WM_NCMOUSELEAVE || msg->message == WM_MOUSEMOVE)
	{
		bool hover = msg->message == WM_NCMOUSEMOVE && msg->wParam == HTMAXBUTTON;
		if (auto button = findChild<QToolButton *>("maximize");
			button && button->property("snapHover").toBool() != hover)
		{
			button->setProperty("snapHover", hover);
			button->style()->unpolish(button);
			button->style()->polish(button);
			button->update();
			if (hover)
			{
				TRACKMOUSEEVENT track{sizeof(track), TME_NONCLIENT | TME_LEAVE, msg->hwnd, 0};
				TrackMouseEvent(&track);
			}
		}
	}
	if (msg->message == WM_NCLBUTTONDOWN && msg->wParam == HTMAXBUTTON)
	{
		if (auto button = findChild<QToolButton *>("maximize"))
		{
			button->setProperty("snapPressed", true);
			button->setDown(true);
			SetCapture(msg->hwnd);
			*result = 0;
			return true;
		}
	}
	if (msg->message == WM_LBUTTONUP || msg->message == WM_CAPTURECHANGED || msg->message == WM_CANCELMODE)
	{
		auto button = findChild<QToolButton *>("maximize");
		if (button && button->property("snapPressed").toBool())
		{
			button->setProperty("snapPressed", false);
			button->setDown(false);
			if (msg->message == WM_LBUTTONUP)
			{
				if (GetCapture() == msg->hwnd)
					ReleaseCapture();
				if (button->rect().contains(button->mapFromGlobal(QCursor::pos())))
					button->click();
				*result = 0;
				return true;
			}
		}
	}
	if (msg->message == WM_NCHITTEST && !isMaximized() && !isFullScreen())
	{
		RECT r{};
		GetWindowRect(msg->hwnd, &r);
		int x = short(LOWORD(msg->lParam)), y = short(HIWORD(msg->lParam));
		int edge = qRound(5 * devicePixelRatioF());
		bool l = x < r.left + edge, h = x >= r.right - edge, t = y < r.top + edge, b = y >= r.bottom - edge;
		if (y < r.top + 44 * devicePixelRatioF() && x >= r.right - 138 * devicePixelRatioF())
		{
			*result = HTCLIENT;
			return true;
		}
		if (l || h || t || b)
		{
			*result = l	  ? (t	 ? HTTOPLEFT
							 : b ? HTBOTTOMLEFT
								 : HTLEFT)
					  : h ? (t	 ? HTTOPRIGHT
							 : b ? HTBOTTOMRIGHT
								 : HTRIGHT)
					  : t ? HTTOP
						  : HTBOTTOM;
			return true;
		}
	}
#endif
	return QMainWindow::nativeEvent(kind, message, result);
}
