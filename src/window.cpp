module;
#include "locale_ui.h"
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include <md4c.h>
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
} // namespace
Window::Window(QString ini) : profileOverride(ini)
{
	session->views.append(this);
	loadProfile(ini);
	QSettings config(settingsPath, QSettings::IniFormat);
	setupFrame(config);
	setupAutosave(config);
	setupWorkspace(config);
	setupStatus();
	setupFileActions();
	setupEditingActions(config);
	setupThemeActions(config);
	setupSearch();
	connect(edit, &Editor::cursorPositionChanged, this, &Window::status);
	connect(edit->document(), &QTextDocument::modificationChanged, this, &Window::status);
	load({});
	edit->setLineSpacing(config.value("view/lineSpacing", 1.0).toDouble());
}

void Window::loadProfile(QString ini)
{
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
	QSettings profile(ini, QSettings::IniFormat);
	autoResume = profile.value("view/resume", false).toBool();
	const auto uiFamily = profile.value("view/font").toString();
	ui::applyFont(this, uiFamily);
}

void Window::setupFrame(const QSettings &config)
{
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
	auto bar = commands.bar = addToolBar(uiText("常用"));
	bar->setIconSize({21, 21});
	bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	bar->setMovable(false);
	bar->setContextMenuPolicy(Qt::PreventContextMenu);
	caption = new Caption(this);
	setMenuWidget(caption);
	name = caption->name;
	countMarkup = config.value("view/countMarkup", false).toBool();
	if (config.value("window/maximized", false).toBool())
		setWindowState(Qt::WindowMaximized);
	if (config.value("window/fullscreen", false).toBool())
		setWindowState(Qt::WindowFullScreen);
	auto settings = commands.settings = bar->addAction(uiText("设置"));
	settings->setObjectName("settings");
	settings->setShortcut(QKeySequence("Ctrl+,"));
	bar->addSeparator();
}

void Window::setupAutosave(const QSettings &config)
{
	autosave.setParent(this);
	autosave.setObjectName("saveTimer");
	autosave.setTimerType(Qt::PreciseTimer);
	autosave.setInterval(qBound(1, config.value("save/minutes", 10).toInt(), 1440) * 60000);
	connect(&autosave, &QTimer::timeout, this, &Window::saveAutomatically);
	caption->automatic->setChecked(config.value("save/enabled", true).toBool());
	if (caption->automatic->isChecked())
		autosave.start();
	connect(caption->automatic, &QCheckBox::toggled, this,
			[this](bool on)
			{
				QSettings(settingsPath, QSettings::IniFormat).setValue("save/enabled", on);
				if (on)
					autosave.start();
				else
					autosave.stop();
			});
}

void Window::setupWorkspace(const QSettings &config)
{
	auto body = new QWidget;
	auto layout = new QHBoxLayout(body);
	body->setObjectName("workspace");
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(0);
	edit = new Editor;
	setAcceptDrops(true);
	installEventFilter(this);
	// QPlainTextEdit accepts URL drops itself. Intercept document drops before
	// its MIME insertion path, while leaving images and ordinary text alone.
	edit->viewport()->installEventFilter(this);
	auto outline = commands.outline = new Outline(edit);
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
	regions[1] = commands.bar;
	regions[2] = outline;
	regions[3] = edit;
	edit->backdrop = &background;
	outline->setAttribute(Qt::WA_StyledBackground);
	auto paper = new QVBoxLayout;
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
	edit->openMarkdown = [this](const QString &fileName) { openLinkedDocument(fileName); };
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
}

void Window::openLinkedDocument(const QString &fileName)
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
		const bool reusable = path.isEmpty() && edit->document()->isEmpty() &&
							  !edit->document()->isModified() && !edit->document()->isUndoAvailable() &&
							  !edit->document()->isRedoAvailable() && session->views.size() == 1;
		target = reusable ? this : newWindow();
		if (!target->load(fileName))
		{
			if (target != this)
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
}

void Window::setupStatus()
{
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
}

void Window::setupSearch()
{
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
	setWindowTitle((dirty ? "* " : "") + title + " — " + QGuiApplication::applicationDisplayName());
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
		using E = cam::Encoding;
		const QList<E> fallback{E::GB18030, E::GBK, E::Big5, E::LE, E::BE, E::Western};
		QStringList options;
		for (auto entry : fallback)
			options.append(QString::fromLatin1(cam::encodingLabel(entry)));
		auto choice =
			QInputDialog::getItem(this, uiText("选择文件编码"), uiText("无法按 UTF-8 读取，请指定编码"), options, 0, false, &ok);
		return ok && load(target, fallback.at(options.indexOf(choice)));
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
	if ((event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove || event->type() == QEvent::Drop) &&
		(watched == this || watched == edit->viewport()))
	{
		auto drop = static_cast<QDropEvent *>(event);
		if (drop->mimeData()->hasUrls() && drop->possibleActions().testFlag(Qt::CopyAction))
		{
			QStringList documents;
			for (const auto &url : drop->mimeData()->urls())
			{
				if (!url.isLocalFile())
					continue;
				const auto file = url.toLocalFile();
				if (!isMarkdownFile(file))
				{
					const auto mime = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension);
					if (mime.name().startsWith("image/") || !mime.inherits("text/plain"))
						continue;
				}
				if (event->type() != QEvent::DragMove && !QFileInfo(file).isFile())
					continue;
				if (!documents.contains(file))
					documents.append(file);
			}
			if (!documents.isEmpty())
			{
				drop->setDropAction(Qt::CopyAction);
				drop->accept();
				if (event->type() == QEvent::Drop)
				{
					if (regions[0])
					{
						static_cast<appearance::Preferences *>(regions[0])->back->click();
						if (regions[0])
						{
							drop->ignore();
							return true;
						}
					}
					for (const auto &document : documents)
						edit->openMarkdown(document);
				}
				return true;
			}
		}
	}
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
