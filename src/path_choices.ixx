module;
#include <QtWidgets/QtWidgets>

export module cam.ui:path_choices;
export import :scrollbar;
export import :backdrop;
export import :tex_choices;
export import :theme;

export {
	class PathChoices final : public QListWidget
	{
		QPlainTextEdit *editor;
		int start = 0, finish = 0;
		bool latex = false, preparing = false;
		QPixmap surface;
		void paintEvent(QPaintEvent *event) override
		{
			if (!surface.isNull())
			{
				QPainter p(viewport());
				p.drawPixmap(-viewport()->mapTo(this, QPoint()), surface);
			}
			QListWidget::paintEvent(event);
		}
		void acceptItem()
		{
			auto item = currentItem();
			auto c = editor->textCursor();
			hide();
			if (!item || c.position() != finish || c.hasSelection())
				return;
			auto name = item->text();
			if (latex)
			{
				c.beginEditBlock();
				c.setPosition(start, QTextCursor::KeepAnchor);
				c.insertText(name);
				c.endEditBlock();
				editor->setTextCursor(c);
				hide();
				return;
			}
			bool folder = name.endsWith('/');
			c.beginEditBlock();
			c.setPosition(start, QTextCursor::KeepAnchor);
			QString encoded = name;
			encoded.replace("%", "%25").replace(" ", "%20").replace("#", "%23").replace("(", "%28").replace(")", "%29");
			if (!folder && editor->document()->characterAt(finish) != ')')
				encoded += ')';
			c.insertText(encoded);
			c.endEditBlock();
			editor->setTextCursor(c);
		}

	  public:
		explicit PathChoices(QPlainTextEdit *owner) : QListWidget(owner->viewport()), editor(owner)
		{
			setObjectName("pathChoices");
			setFocusPolicy(Qt::NoFocus);
			setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			setVerticalScrollBar(new EditorScrollBar(this));
			setTextElideMode(Qt::ElideMiddle);
			setMouseTracking(true);
			viewport()->setAutoFillBackground(false);
			connect(this, &QListWidget::itemClicked, this,
					[this]
					{
						acceptItem();
					});
			connect(owner->verticalScrollBar(), &QScrollBar::valueChanged, this, &QWidget::hide);
			hide();
		}
		bool handle(QKeyEvent *e)
		{
			if (!isVisible())
				return false;
			switch (e->key())
			{
			case Qt::Key_Escape:
				hide();
				return true;
			case Qt::Key_Up:
			case Qt::Key_Down:
				setCurrentRow(qBound(0, currentRow() + (e->key() == Qt::Key_Up ? -1 : 1), count() - 1));
				return true;
			case Qt::Key_Tab:
				acceptItem();
				return true;
			default:
				return false;
			}
		}
		void suggest(const QString &base, bool light)
		{
			if (preparing)
				return;
			QScopedValueRollback<bool> guard(preparing, true);
			hide();
			auto c = editor->textCursor();
			if (!editor->hasFocus() || c.hasSelection() || c.block().previous().userState() > 0 ||
				!c.block().layout()->preeditAreaText().isEmpty())
				return;
			auto before = c.block().text().left(c.positionInBlock());
			static const QRegularExpression command(R"(\\[A-Za-z]*$)");
			auto match = command.match(before);
			latex = match.hasMatch();
			static const QRegularExpression fence(R"(^\s*(?:>\s*)*(?:\x60{3,}|~{3,})\s*([a-zA-Z0-9+#-]*)$)");
			auto language = fence.match(before);
			if (language.hasMatch() && c.atBlockEnd())
			{
				latex = true;
				clear();
				auto prefix = language.captured(1);
				for (auto name :
					 QStringList{"bash",	   "batch",	 "c",	 "c#",		   "csharp",	 "cmd",		 "cpp",
								 "css",		   "html",	 "java", "javascript", "json",		 "markdown", "mermaid",
								 "powershell", "python", "rust", "sql",		   "typescript", "xml",		 "yaml"})
					if (name.startsWith(prefix, Qt::CaseInsensitive) && name != prefix)
						addItem(name);
				if (!count())
					return;
				finish = c.position();
				start = finish - prefix.size();
			}
			else if (latex)
			{
				int from = match.capturedStart();
				int n = from;
				while (n > 0 && before[n - 1] == '\\')
					--n;
				if ((from - n) % 2 || !texmarks::inFormula(c, from))
					return;
				auto prefix = match.captured().mid(1);
				clear();
				for (const auto &name : texmarks::commands)
					if (name.startsWith(prefix) && name != prefix)
						addItem("\\" + name);
				if (!count())
					return;
				finish = c.position();
				start = c.block().position() + from;
			}
			else
			{
				static const QRegularExpression link(R"(\[[^\]\n]*\]\(((?:\.\.?/|[A-Za-z]:/)[^()\\\n?#]*)$)");
				auto m = link.match(before);
				if (!m.hasMatch() || before.left(m.capturedStart()).count('\x60') % 2)
					return;
				auto path = m.captured(1);
				int slash = path.lastIndexOf('/');
				auto prefix = QUrl::fromPercentEncoding(path.mid(slash + 1).toUtf8());
				auto dirName = QUrl::fromPercentEncoding(path.left(slash + 1).toUtf8());
				if (!QDir::isAbsolutePath(dirName) && base.isEmpty())
					return;
				QDir dir(QDir::isAbsolutePath(dirName) ? dirName : QDir(base).absoluteFilePath(dirName));
				auto entries = dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden,
												 QDir::Name | QDir::IgnoreCase);
				clear();
				for (auto &entry : entries)
				{
					if (!entry.fileName().startsWith(prefix, Qt::CaseInsensitive))
						continue;
					addItem(entry.fileName() + (entry.isDir() ? "/" : ""));
				}
				if (!count())
					return;
				finish = c.position();
				start = finish - (path.size() - slash - 1);
			}
			setFont(editor->window()->font());
			auto accent = QColor(editor->window()->property("accent").toString());
			if (!accent.isValid())
				accent = theme::rose;
			setStyleSheet(
				QString("QListWidget{background:transparent;color:%1;border:1px solid #888;outline:0;}"
						"QListWidget QWidget{background:transparent;} "
						"QListWidget::item{padding:5px;background:transparent;} "
						"QListWidget::item:selected{background:%2;color:%3;}")
					.arg(light ? "#243342" : "white", accent.name(), accent.lightness() > 140 ? "#171717" : "white"));
			setCurrentRow(0);
			auto rect = editor->cursorRect();
			auto viewport = editor->viewport();
			int width = qMin(340, viewport->width());
			int height = qMin(count(), 8) * sizeHintForRow(0) + 4;
			int below = viewport->height() - rect.bottom() - 3;
			int above = rect.top() - 3;
			int h = qMin(height, qMax(above, below));
			if (h <= 0)
				return;
			setGeometry(qBound(0, rect.left(), viewport->width() - width), below >= h ? rect.bottom() + 3 : above - h,
						width, h);
			Backdrop glass;
			glass.light = light;
			glass.image = viewport->grab(geometry()).toImage();
			surface = QPixmap(size());
			surface.fill(light ? Qt::white : Qt::black);
			QPainter p(&surface);
			// The surface uses popup-local coordinates.
			glass.prepare(size(), 0);
			p.drawImage(QPoint(), glass.frost);
			p.end();
			setProperty("glassImage", surface);
			show();
			raise();
		}
	};
}
