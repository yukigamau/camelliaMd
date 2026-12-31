module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>

module cam.ui;

using toolbar::Symbol;

void Window::setupFileActions()
{
	auto bar = commands.bar;
	auto settings = commands.settings;
	auto add = [&](Symbol symbol, QString label, const QKeySequence &key, auto callback)
	{
		auto action = bar->addAction(toolbar::icon(symbol), label, this, callback);
		commands.symbols.insert(action, symbol);
		action->setShortcut(key);
		action->setToolTip(label + "  " + key.toString());
		return action;
	};
	commands.blank = add(Symbol::New, uiText("新建"), QKeySequence::New,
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
		commands.symbols.insert(action, symbol);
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
	auto saveAs = commands.saveAs = new QAction(uiText("另存为"), this);
	connect(saveAs, &QAction::triggered, this,
			[this]
			{
				save({});
			});
	saveAs->setShortcut(QKeySequence::SaveAs);
	addAction(saveAs);
	auto sample = commands.sample = new QAction(uiText("打开教程"), this);
	connect(sample, &QAction::triggered, this,
			[this]
			{
				auto target = hasDocument() ? newWindow() : this;
#ifdef CAM_HARMONY_UI
				if (target->load({}))
				{
					QFile tutorial(":/prompt/markdown_tutorial.md");
					if (tutorial.open(QIODevice::ReadOnly))
						target->edit->setPlainText(QString::fromUtf8(tutorial.readAll()));
					target->edit->project();
				}
#else
				if (target->load(qApp->applicationDirPath() + "/examples/tutorial.md"))
				{
					target->path.clear();
					target->edit->setBase({});
					target->updateAccess();
					target->status();
				}
#endif
			});
}

void Window::setupEditingActions(const QSettings &config)
{
	auto bar = commands.bar;
	auto outline = commands.outline;
	const auto ini = settingsPath;
	auto tool = [&](Symbol symbol, QString label, auto callback)
	{
		auto a = bar->addAction(toolbar::icon(symbol), label, this, callback);
		commands.symbols.insert(a, symbol);
		auto b = qobject_cast<QToolButton *>(bar->widgetForAction(a));
		b->setToolButtonStyle(Qt::ToolButtonIconOnly);
		b->setFocusPolicy(Qt::NoFocus);
		return a;
	};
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
				QMessageBox::question(this, uiText("转换公式"),
									  uiText("将全文中成对的 AI 式公式标记转换为美元符号标记？")) == QMessageBox::Yes)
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
	auto marks = commands.marks =
		tool(Symbol::Marks, uiText("显示换行标记"),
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
	marks->setChecked(config.value("view/showBreaks", true).toBool());
	edit->setShowBreaks(marks->isChecked());
}

void Window::setupThemeActions(const QSettings &config)
{
	auto outline = commands.outline;
	const auto ini = settingsPath;
	auto themes = new QActionGroup(this);
	auto dark = commands.dark = new QAction(uiText("深色"), this);
	auto light = commands.light = new QAction(uiText("浅色"), this);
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
	const bool initial = theme::lightMode(config);
	connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this,
			[=, this]
			{
				if (regions[0] || !theme::followsSystem(QSettings(ini, QSettings::IniFormat)))
					return;
				(theme::systemLight() ? light : dark)->setChecked(true);
				applyTheme(theme::systemLight());
			});
	(initial ? light : dark)->setChecked(true);
	applyTheme(initial);
	edit->setZoom(config.value("window/zoom", 100).toInt());
	connect(themes, &QActionGroup::triggered, this,
			[this, ini, light](QAction *action)
			{
				applyTheme(action == light);
				QSettings prefs(ini, QSettings::IniFormat);
				prefs.setValue("view/followSystem", false);
				prefs.setValue("view/light", action == light);
				prefs.setValue("view/manualLight", action == light);
				prefs.sync();
				if (prefs.status() != QSettings::NoError)
					statusBar()->showMessage(uiText("主题已切换，但无法保存设置，请检查程序目录的写入权限。"), 5000);
			});
	connect(commands.settings, &QAction::triggered, this,
			[this]
			{
				showPreferences(0);
			});
	connect(customize, &QAction::triggered, this,
			[this]
			{
				showPreferences(3);
			});
}
