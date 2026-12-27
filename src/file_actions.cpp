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
	using E = cam::Encoding;
	const QStringList encodings{"",	   "UTF-8", "UTF-8 BOM", "UTF-16 LE",	"UTF-16 BE",
								"GB18030", "GBK",	"Big5",		 "Windows-1252"};
	QString encodingName(E encoding)
	{
		return encoding == E::Auto ? QString(uiText("自动")) : encodings[int(encoding)];
	}
	class CodecList final : public QListWidget
	{
	  public:
		using QListWidget::QListWidget;
		void paintEvent(QPaintEvent *e) override
		{
			{
				QPainter p(viewport());
				p.drawPixmap(0, 0, property("glassImage").value<QPixmap>());
			}
			QListWidget::paintEvent(e);
		}
	};
} // namespace
void Window::buildStatusBar()
{
	statusBar()->addPermanentWidget(new QLabel("Markdown"));
	auto button = [this](QString label, QString id)
	{
		auto b = new QToolButton;
		b->setObjectName(id);
		b->setText(label);
		b->setCursor(Qt::PointingHandCursor);
		statusBar()->addPermanentWidget(b);
		return b;
	};
	encodingButton = button("UTF-8", "encoding");
	connect(encodingButton, &QToolButton::clicked, this,
			[this]
			{
				pickEncoding();
			});
	auto less = button("−", "zoomOut");
	auto slider = new appearance::BrightnessSlider;
	slider->setObjectName("zoomSlider");
	slider->setMinimumHeight(0);
	slider->setFixedSize(122, 20);
	slider->setRange(50, 250);
	slider->setValue(100);
	statusBar()->addPermanentWidget(slider);
	auto more = button("＋", "zoomIn");
	auto percent = button("100%", "zoomPercent");
	percent->setMinimumWidth(60);
	percent->setToolTip(uiText("输入缩放比例或恢复 100%   Ctrl+0"));
	connect(less, &QToolButton::clicked, this,
			[this]
			{
				edit->setZoom(edit->zoomPercent() - 10);
			});
	connect(more, &QToolButton::clicked, this,
			[this]
			{
				edit->setZoom(edit->zoomPercent() + 10);
			});
	connect(slider, &QSlider::valueChanged, edit, &Editor::setZoom);
	edit->zoomChanged = [slider, percent](int n)
	{
		slider->setValue(n);
		percent->setText(QString::number(n) + "%");
	};
	connect(percent, &QToolButton::clicked, this,
			[this, percent]
			{
				QMenu pop(this);
				auto field = new QSpinBox;
				field->setObjectName("customZoom");
				field->setRange(50, 250);
				field->setSuffix("%");
				field->setValue(edit->zoomPercent());
				field->setKeyboardTracking(false);
				field->setStyleSheet("QSpinBox{background:transparent;border:1px solid " +
									 property("accent").toString() + ";padding:6px;}");
				auto item = new QWidgetAction(&pop);
				item->setDefaultWidget(field);
				pop.addAction(item);
				pop.addAction(uiText("恢复 100%"), this,
							  [this]
							  {
								  edit->setZoom(100);
							  });
				connect(field, &QSpinBox::valueChanged, edit, &Editor::setZoom);
				connect(field, &QSpinBox::editingFinished, &pop, &QMenu::close);
				QTimer::singleShot(0, field,
								   [field]
								   {
									   field->setFocus();
									   field->selectAll();
								   });
				pop.exec(
					percent->mapToGlobal(QPoint(percent->width() - pop.sizeHint().width(), -pop.sizeHint().height())));
			});
}
void Window::updateAccess()
{
#ifdef _WIN32
	auto attrs = GetFileAttributesW(path.toStdWString().c_str());
	edit->setReadOnly(readOnlyView ||
					  (!path.isEmpty() && attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)));
#else
	edit->setReadOnly(readOnlyView || (QFileInfo::exists(path) && !QFileInfo(path).isWritable()));
#endif
	encodingButton->setText(encodingName(file.encoding));
}
void Window::endPicker()
{
	if (!encodingList)
		return;
	encodingList->hide();
	encodingList->deleteLater();
	encodingList = nullptr;
	QSignalBlocker block(caption->search);
	caption->search->setText(savedSearch);
	caption->search->setPlaceholderText(savedHint);
	caption->skip->setVisible(true);
}
void Window::filterEncoding()
{
	int first = -1;
	for (int i = 0; i < encodingList->count(); ++i)
	{
		auto item = encodingList->item(i);
		item->setHidden(!item->text().contains(caption->search->text(), Qt::CaseInsensitive));
		if (!item->isHidden() && first < 0)
			first = i;
	}
	encodingList->setCurrentRow(first);
}
void Window::pickEncoding(int mode)
{
	endPicker();
	auto input = caption->search;
	savedSearch = input->text();
	savedHint = input->placeholderText();
	searchDelay.stop();
	auto list = encodingList = new CodecList(this);
	list->setObjectName("encodingOptions");
	list->setProperty("mode", mode);
	list->setFocusPolicy(Qt::NoFocus);
	list->setVerticalScrollBar(new EditorScrollBar(list));
	caption->skip->setVisible(false);
	input->clear();
	input->setPlaceholderText(mode == 3	  ? uiText("选择 Tab 转换方式")
							  : mode == 0 ? uiText("选择操作")
							  : mode == 1 ? uiText("选择重新打开的编码")
										  : uiText("选择保存编码"));
	if (!mode)
	{
		list->addItems({tr(uiText("通过编码重新打开")), tr(uiText("通过编码保存"))});
		if (path.isEmpty())
			list->item(0)->setFlags(Qt::NoItemFlags);
	}
	else if (mode == 3)
		list->addItems({uiText("正文开头 Tab → 四个空格"), uiText("正文开头四个空格 → Tab"), uiText("正文中间和末尾 Tab → &#9;"),
						uiText("代码块开头 Tab → 四个空格"), uiText("代码块开头四个空格 → Tab")});
	else
		list->addItems(encodings.mid(1));
	QColor accent(property("accent").toString());
	list->setStyleSheet(
		QString("QListWidget{background:transparent;color:%1;border:1px solid %2;outline:0;}"
				"QListWidget::item{padding:8px;} QListWidget::item:selected{background:%2;color:%3;}"
				"QListWidget::item:disabled{color:#888;}")
			.arg(background.light ? "#222" : "#eee", accent.name(), accent.lightness() > 140 ? "#151515" : "white"));
	int width = qMax(input->width(), 220);
	auto origin = input->mapTo(this, QPoint(0, input->height() + 3));
	if (!input->isVisible())
	{
		input->setGeometry((this->width() - width) / 2, 5, width, 30);
		input->show();
		input->raise();
		origin = input->mapTo(this, QPoint(0, 33));
	}
	list->ensurePolished();
	int required = list->count() * (list->sizeHintForRow(0) + 1) + 6;
	list->setGeometry(origin.x(), origin.y(), width, qMin(height() - origin.y() - 12, required));
	if (required <= height() - origin.y() - 12)
		list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	list->setProperty("glassImage", PopupGlass::capture(this, list));
	list->setCurrentRow(!mode && path.isEmpty() ? 1 : 0);
	connect(list, &QListWidget::itemClicked, this,
			[this]
			{
				acceptEncoding();
			});
	list->show();
	list->raise();
	input->setFocus();
}
void Window::acceptEncoding()
{
	if (!encodingList || !encodingList->currentItem() || !(encodingList->currentItem()->flags() & Qt::ItemIsEnabled))
		return;
	int action = encodingList->currentRow() + 1, mode = encodingList->property("mode").toInt();
	endPicker();
	if (!mode)
	{
		pickEncoding(action);
		return;
	}
	edit->setFocus();
	if (mode == 3)
	{
		edit->convertTabs(action);
		return;
	}
	changeEncoding(E(action), mode == 1);
}
void Window::changeEncoding(E codec, bool reopen)
try
{
	if (reopen)
	{
		if (!path.isEmpty() && confirm())
			load(path, codec);
		return;
	}
	QString target = path;
	if (target.isEmpty() || edit->isReadOnly())
	{
		target = QFileDialog::getSaveFileName(this, uiText("另存为"), path.isEmpty() ? uiText("未命名.md") : path,
											  uiText("Markdown (*.md);;所有文件 (*)"));
		if (target.isEmpty())
			return;
	}
	if (target == path && !file.matchesDisk(QFileInfo(path).filesystemFilePath()))
	{
		QMessageBox::warning(this, uiText("编码转换"), uiText("原文件已在外部修改，请先核对内容。"));
		return;
	}
	file.convert(QFileInfo(target).filesystemFilePath(), source().toStdWString(), codec);
	path = QFileInfo(target).absoluteFilePath();
	edit->setBase(QFileInfo(path).absolutePath());
	static_cast<Outline *>(regions[2])->files->setDocument(path);
	edit->document()->setModified(false);
	updateAccess();
	broadcastSaved();
	status();
}
catch (...)
{
	QMessageBox::warning(this, uiText("转换失败"), uiText("目标编码无法保留全部字符，或文件无法写入。原文件未修改。"));
}

namespace
{
	QString countCharacters(QString s)
	{
		s.remove(QRegularExpression("\\s+"));
		return QLocale().toString(s.toUcs4().size());
	}
	QString plainContent(const QString &text)
	{
		QString out;
		for (auto &e : cam::parse(text.toStdString(), true))
		{
			if (e.kind != cam::Event::content)
				continue;
			auto value = QString::fromStdString(e.value);
			if (e.type == MD_TEXT_HTML || e.type == MD_TEXT_ENTITY)
			{
				value.remove(QRegularExpression("<[^>]*>"));
				value = QTextDocumentFragment::fromHtml(mdhtml::text(value)).toPlainText();
			}
			out += value;
		}
		return out;
	}
	QIcon systemGlyph(int code, bool light)
	{
		QPixmap pix(96, 96);
		pix.fill(Qt::transparent);
		QPainter p(&pix);
		QFont f("Segoe MDL2 Assets");
		f.setPixelSize(74);
		p.setFont(f);
		p.setPen(light ? QColor("#222222") : QColor("#eeeeee"));
		p.drawText(pix.rect(), Qt::AlignCenter, QString(QChar(code)));
		return QIcon(pix);
	}
} // namespace
void Window::updateWordCount()
{
	if (!words)
		return;
	auto text = source();
	words->setText(uiText("字数 ") + countCharacters(countMarkup ? text : plainContent(text)) +
				   (countMarkup ? uiText("（含标注）") : uiText("（不含标注）")));
}
void Window::populateInformation(QWidget *host)
{
	if (host->layout())
	{
		auto old = host->layout()->takeAt(0);
		old->widget()->hide();
		old->widget()->deleteLater();
		delete old;
	}
	else
	{
		auto outer = new QVBoxLayout(host);
		outer->setContentsMargins(0, 0, 0, 0);
	}
	auto content = new QWidget;
	host->layout()->addWidget(content);
	auto layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(13);
	auto grid = new QGridLayout;
	grid->setHorizontalSpacing(28);
	grid->setVerticalSpacing(8);
	layout->addLayout(grid);
	auto pair = [&](int row, QString title, QString label, QString value)
	{
		if (!title.isEmpty())
			grid->addWidget(new QLabel(title), row, 0, Qt::AlignTop);
		auto key = new QLabel(label);
		key->setStyleSheet("font-weight:600;");
		grid->addWidget(key, row, 1);
		auto v = new QLabel(value);
		v->setTextInteractionFlags(Qt::TextSelectableByMouse);
		grid->addWidget(v, row, 2);
		if (row != 8)
		{
			auto line = new QFrame;
			line->setFixedHeight(1);
			line->setStyleSheet("background:rgba(130,130,130,72);");
			grid->addWidget(line, row + 1, title.isEmpty() ? 0 : 1, 1, title.isEmpty() ? 3 : 2);
		}
	};
	auto raw = source();
	QFileInfo disk(path);
	bool local = !path.isEmpty() && disk.isFile();
	auto date = [](QDateTime time)
	{
		return time.isValid() ? time.toLocalTime().toString("yyyy-MM-dd HH:mm:ss") : QString("—");
	};
	pair(0, uiText("大小"), local ? uiText("磁盘文件") : uiText("未保存"),
		 QLocale().toString(local ? disk.size() : qint64(raw.toUtf8().size())) + uiText(" 字节"));
	pair(2, uiText("字数"), uiText("包含标注"), countCharacters(raw));
	pair(4, "", uiText("不包含标注"), countCharacters(plainContent(raw)));
	pair(6, uiText("相关日期"), uiText("上次修改时间"), date(disk.lastModified()));
	pair(8, "", uiText("创建时间"), date(disk.birthTime()));
	grid->setColumnStretch(2, 1);
	auto buttons = new QHBoxLayout;
	auto locate = new QPushButton(toolbar::icon(toolbar::Symbol::Open, background.light), uiText("打开文件位置"));
	auto copyPath = new QPushButton(systemGlyph(0xe71b, background.light), uiText("复制本地路径"));
	copyPath->setObjectName("copyPath");
	buttons->addWidget(locate);
	buttons->addWidget(copyPath);
	buttons->addStretch();
	locate->setEnabled(local);
	copyPath->setEnabled(local);
	connect(locate, &QPushButton::clicked, content,
			[this]
			{
				QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
			});
	connect(copyPath, &QPushButton::clicked, content,
			[this, copyPath]
			{
				qApp->clipboard()->setText(QDir::toNativeSeparators(path));
				copyPath->setText(uiText("已复制路径"));
			});
	layout->addLayout(buttons);
	auto action = [&](QString id, int code, QString label, QLayout *detail)
	{
		auto row = new QHBoxLayout;
		row->setSpacing(20);
		auto tile = new QToolButton;
		tile->setObjectName(id);
		tile->setText(label);
		tile->setIcon(systemGlyph(code, background.light));
		tile->setIconSize({34, 34});
		tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
		tile->setFixedSize(118, 82);
		tile->setCursor(Qt::PointingHandCursor);
		if ((id == "protect" && !local) || (id == "moveDocument" && (!local || edit->isReadOnly())))
		{
			auto opacity = new QGraphicsOpacityEffect(tile);
			opacity->setOpacity(0.36);
			tile->setGraphicsEffect(opacity);
		}
		tile->setStyleSheet(
			"QToolButton{border:1px solid rgba(143,143,143,155);border-radius:5px;} QToolButton:hover{border-color:" +
			property("accent").toString() + ";}");
		row->addWidget(tile);
		row->addLayout(detail);
		row->addStretch();
		layout->addLayout(row);
		return tile;
	};
	auto details = [](QString text)
	{
		auto box = new QVBoxLayout;
		box->addWidget(new QLabel(text));
		return box;
	};
	updateAccess();
	auto protect = action("protect", 0xe72e, uiText("保护文档"),
						  details(!local			   ? uiText("保存到本地后可设置只读")
								  : readOnlyView	   ? uiText("本窗口以只读方式打开")
								  : edit->isReadOnly() ? uiText("当前文档为只读，点击解除保护")
													   : uiText("当前文档可编辑，点击设为只读")));
	protect->setEnabled(local && !readOnlyView);
	connect(protect, &QToolButton::clicked, content,
			[this, host]
			{
				if (edit->document()->isModified())
				{
					if (QMessageBox::question(this, uiText("保护文档"), uiText("先保存当前修改，再设为只读？")) != QMessageBox::Yes ||
						!save(path))
						return;
				}
#ifdef _WIN32
				auto name = QFileInfo(path).filesystemFilePath();
				auto attrs = GetFileAttributesW(name.c_str());
				if (attrs == INVALID_FILE_ATTRIBUTES ||
					!SetFileAttributesW(name.c_str(), attrs ^ FILE_ATTRIBUTE_READONLY))
#else
                auto mode = QFile::permissions(path);
                if (!QFile::setPermissions(path, mode.testFlag(QFile::WriteOwner)
                    ? mode & ~(QFile::WriteOwner|QFile::WriteUser|QFile::WriteGroup|QFile::WriteOther)
                    : mode | QFile::WriteOwner))
#endif
				{
					QMessageBox::warning(this, uiText("保护文档"), uiText("无法修改文件的只读属性。"));
					return;
				}
				populateInformation(host);
				status();
			});
	auto carry = new Switch(uiText("移动时带上文本内链接或引用的本地资源"));
	auto copy = new Switch(uiText("携带资源时使用复制而非剪切"));
	carry->setObjectName("carry");
	copy->setObjectName("copyResources");
	copy->setChecked(true);
	copy->setEnabled(false);
	carry->setEnabled(local && !edit->isReadOnly());
	connect(carry, &QCheckBox::toggled, copy, &QCheckBox::setEnabled);
	auto options = new QVBoxLayout;
	options->addWidget(carry);
	options->addWidget(copy);
	auto move = action("moveDocument", 0xe8de, uiText("移动文档"), options);
	move->setEnabled(carry->isEnabled());
	connect(move, &QToolButton::clicked, content,
			[this, carry, copy, host]
			{
				moveDocument(carry->isChecked(), copy->isChecked());
				if (regions[0])
					populateInformation(host);
			});
	auto encoding =
		action("convertEncoding", 0xe8d2, uiText("字符编码"), details(uiText("当前编码    ") + encodingName(file.encoding)));
	connect(encoding, &QToolButton::clicked, content,
			[this]
			{
				static_cast<appearance::Preferences *>(regions[0])->back->click();
				if (!regions[0])
					pickEncoding(2);
			});
}
namespace
{
	// Only transfer regular files with relative paths inside the document tree.
	// A document must not be able to silently move unrelated local files.
	QStringList resources(QString text, const QString &origin, const QString &rootName)
	{
		QStringList paths;
		QSet<QString> seen{rootName.toCaseFolded()};
		QQueue<QString> pending;
		auto scan = [&](const QString &body, const QString &folder)
		{
			auto collect = [&](const QString &href)
			{
				QString raw = QDir::fromNativeSeparators(
					QUrl::fromPercentEncoding(href.section('#', 0, 0).section('?', 0, 0).toUtf8()));
				if (raw.isEmpty() || raw.contains(':') || QDir::isAbsolutePath(raw) || raw.startsWith('/'))
					return;
				auto name = QDir(origin).relativeFilePath(QDir::cleanPath(QDir(folder).absoluteFilePath(raw)));
				if (name == ".." || name.startsWith("../") || QDir::isAbsolutePath(name) ||
					seen.contains(name.toCaseFolded()))
					return;
				QFileInfo info(QDir(origin), name);
				if (!info.isFile() || info.isSymLink() ||
					info.canonicalFilePath().compare(info.absoluteFilePath(), Qt::CaseInsensitive))
					return;
				seen.insert(name.toCaseFolded());
				paths << name;
				if (isMarkdownFile(name))
					pending.enqueue(info.absoluteFilePath());
			};
			static const QRegularExpression html(
				R"re(<(?:img|a|audio|source|video)\b[^>]*?\s(?:href|src)\s*=\s*["']([^"']+)["'])re",
				QRegularExpression::CaseInsensitiveOption);
			for (auto &e : cam::parse(body.toStdString(), true))
			{
				if (e.kind == cam::Event::spanStart && (e.type == MD_SPAN_IMG || e.type == MD_SPAN_A))
					collect(QString::fromStdString(e.value));
				if (e.kind == cam::Event::content && e.type == MD_TEXT_HTML)
				{
					auto it = html.globalMatch(QString::fromStdString(e.value));
					while (it.hasNext())
						collect(it.next().captured(1));
				}
			}
		};
		scan(text, origin);
		while (!pending.isEmpty())
		{
			auto name = pending.dequeue();
			scan(QString::fromStdWString(cam::Document::open(QFileInfo(name).filesystemFilePath()).text),
				 QFileInfo(name).absolutePath());
		}
		return paths;
	}
} // namespace
void Window::moveDocument(bool carry, bool copy)
{
	auto destination = QFileDialog::getExistingDirectory(this, uiText("移动文档到"), QFileInfo(path).absolutePath());
	if (destination.isEmpty())
		return;
	relocate(destination, carry, copy);
}
bool Window::relocate(QString destination, bool carry, bool copy)
try
{
	if (path.isEmpty() || edit->isReadOnly())
		return false;
	QFileInfo doc(path);
	auto origin = doc.canonicalPath();
	destination = QDir(destination).canonicalPath();
	if (destination.isEmpty() || origin.isEmpty() || doc.isSymLink() ||
		!origin.compare(destination, Qt::CaseInsensitive))
		return false;
	if (!file.matchesDisk(QFileInfo(path).filesystemFilePath()))
	{
		QMessageBox::warning(this, uiText("移动文档"), uiText("原文件已在外部修改，请先核对内容。"));
		return false;
	}
	auto names = carry ? resources(source(), origin, doc.fileName()) : QStringList{};
	names.removeIf(
		[&](const QString &name)
		{
			return !name.compare(doc.fileName(), Qt::CaseInsensitive);
		});
	auto target = destination + "/" + doc.fileName();
	auto warn = [&](QString error)
	{
		QMessageBox::warning(this, uiText("移动文档"), error);
		return false;
	};
	QStringList conflicts;
	auto check = [&](QString name)
	{
		auto parts = name.split('/');
		QDir dir(destination);
		for (int i = 0; i < parts.size(); ++i)
		{
			QFileInfo entry(dir, parts[i]);
			if (entry.isSymLink() || entry.isJunction() ||
				(entry.exists() && (i + 1 == parts.size() || !entry.isDir())))
			{
				conflicts << ("./" + name);
				return;
			}
			if (!entry.exists())
				break;
			dir = QDir(entry.absoluteFilePath());
		}
	};
	check(doc.fileName());
	for (const auto &name : names)
		check(name);
	if (!conflicts.isEmpty())
		return warn(uiText("移动失败，以下内容重名：\n") + conflicts.join("\n"));
	for (auto name : names)
	{
		auto dest = destination + "/" + name;
		if (QFileInfo::exists(dest))
			return warn(uiText("目标已存在，未覆盖：\n") + dest);
		QDir parent = QFileInfo(dest).dir();
		while (!parent.exists())
		{
			const auto up = QFileInfo(parent.absolutePath()).absolutePath();
			if (up == parent.absolutePath())
				return warn(uiText("资源目录不可访问。"));
			parent = QDir(up);
		}
		auto real = parent.canonicalPath() + "/";
		if (!real.startsWith(destination + "/", Qt::CaseInsensitive))
			return warn(uiText("无法确认资源目录：\n") + dest);
	}
	if (!names.isEmpty())
	{
		QMessageBox msg(QMessageBox::Question, uiText("移动文档"),
						QString(uiText("同时%1以下 %2 个资源？%3\n"))
								.arg(copy ? uiText("复制") : uiText("移动"))
								.arg(names.size())
								.arg(copy ? "" : uiText("原位置将不再保留这些文件，其他文档可能受影响。")) +
							names.mid(0, 8).join("\n"),
						QMessageBox::Ok | QMessageBox::Cancel, this);
		msg.setTextFormat(Qt::PlainText);
		msg.setDetailedText(names.join("\n"));
		msg.setDefaultButton(QMessageBox::Cancel);
		if (msg.exec() != QMessageBox::Ok)
			return false;
	}
	if (edit->document()->isModified() && !save(path))
		return false;
	QStringList created;
	auto rollback = [&]
	{
		for (auto name : created)
			QFile::remove(destination + "/" + name);
	};
	for (auto name : names)
	{
		auto dest = destination + "/" + name;
		if (!QDir().mkpath(QFileInfo(dest).absolutePath()) || !QFile::copy(origin + "/" + name, dest))
		{
			rollback();
			return warn(uiText("资源复制失败，原文件已保留：\n") + name);
		}
		created << name;
	}
	if (!QFile::rename(path, target))
	{
		rollback();
		return warn(uiText("文档移动失败，原文件已保留。"));
	}
	QStringList retained;
	if (!copy)
		for (auto name : names)
		{
			QFile src(origin + "/" + name), dst(destination + "/" + name);
			bool same = src.open(QIODevice::ReadOnly) && dst.open(QIODevice::ReadOnly) && src.size() == dst.size();
			while (same && !src.atEnd())
			{
				auto chunk = src.read(65536);
				same = !chunk.isEmpty() && chunk == dst.read(65536);
			}
			src.close();
			dst.close();
			if (!same || !src.remove())
				retained << name;
		}
	auto page = static_cast<appearance::Preferences *>(regions[0]);
	auto &visits = page ? page->history : history;
	auto visit = visits.entries.take(Reading::key(path));
	visit.path = target;
	visit.closed = QDateTime::currentDateTimeUtc();
	visits.entries.insert(Reading::key(target), visit);
	history = visits;
	history.save(historyFile);
	path = target;
	edit->setBase(destination);
	static_cast<Outline *>(regions[2])->files->setDocument(path);
	edit->project();
	broadcastSaved();
	status();
	if (!retained.isEmpty())
		warn(uiText("以下资源仍保留原件：\n") + retained.join("\n"));
	if (page)
		page->back->click();
	return true;
}
catch (...)
{
	QMessageBox::warning(this, uiText("移动文档"), uiText("无法核对原文件，请检查路径和权限。"));
	return false;
}
