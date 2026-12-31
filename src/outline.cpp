module;
#include "locale_ui.h"
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include "draw_points.h"
#include <md4c.h>

module cam.ui;
import cam.document;
import cam.markdown;

namespace
{
	class Tree : public QTreeWidget
	{
	  public:
		using QTreeWidget::QTreeWidget;
		void drawBranches(QPainter *p, const QRect &r, const QModelIndex &idx) const override
		{
			p->save();
			int step = indentation();
			p->setPen(QColor("#70829a"));
			for (int x = r.right() - step - step / 2; x >= r.left(); x -= step)
				p->drawLine(x, r.top(), x, r.bottom());
			if (model()->hasChildren(idx))
			{
				p->setRenderHint(QPainter::Antialiasing);
				p->translate(r.right() - step / 2, r.center().y());
				if (isExpanded(idx))
					p->rotate(90);
				p->setBrush(QColor("#93a5bb"));
				drawing::polygon(*p, {{-2, -4}, {2, 0}, {-2, 4}});
			}
			p->restore();
		}
	};
	class TitleDelegate final : public QStyledItemDelegate
	{
		Editor *edit;

	  public:
		TitleDelegate(Editor *e, QObject *owner) : QStyledItemDelegate(owner), edit(e)
		{
		}
		QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override
		{
			return {edit->fontMetrics().horizontalAdvance(index.data().toString()) + 40,
					edit->fontMetrics().height() + 12};
		}
		void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &idx) const override
		{
			p->save();
			p->setClipRect(o.rect);
			if (o.state & QStyle::State_Selected)
				p->fillRect(o.rect, edit->isLight() ? QColor("#d7e6fa") : QColor("#273a53"));
			else if (o.state & QStyle::State_MouseOver)
				p->fillRect(o.rect, QColor(120, 148, 186, 36));
			auto title =
				appearance::styledLine(idx.data().toString(), appearance::H1 + idx.data(Qt::UserRole + 1).toInt() - 1,
									   edit->componentStyles(), edit->font(), edit->isLight(), false);
			if (title.text.isEmpty())
				title.text = uiText("未命名标题");
			QTextLayout layout(title.text, edit->font());
			layout.setFormats(title.runs);
			layout.beginLayout();
			auto line = layout.createLine();
			if (line.isValid())
				line.setLineWidth(100000);
			layout.endLayout();
			p->setPen(edit->palette().text().color());
			layout.draw(p, {qreal(o.rect.left() + 3), o.rect.center().y() - layout.boundingRect().height() / 2.});
			p->restore();
		}
	};
} // namespace
Outline::Outline(Editor *e) : edit(e)
{
	setObjectName("outline");
	setFixedWidth(260);
	auto panel = new QVBoxLayout(this);
	panel->setContentsMargins(0, 0, 4, 0);
	panel->setSpacing(3);
	auto tabs = new QTabBar;
	tabs->setObjectName("viewTabs");
	tabs->addTab(uiText("大纲"));
	tabs->addTab(uiText("文件"));
	tabs->setDrawBase(false);
	tabs->setExpanding(false);
	auto tabRow = new QHBoxLayout;
	tabRow->setContentsMargins(0, 0, 0, 0);
	tabRow->setSpacing(3);
	tabRow->addWidget(tabs);
	auto hideView = new QToolButton;
	hideView->setText("×");
	hideView->setToolTip(uiText("关闭视图"));
	hideView->setObjectName("closeView");
	connect(hideView, &QToolButton::clicked, this,
			[this]
			{
				if (auto a = window()->findChild<QAction *>("outlineMode"))
					a->trigger();
			});
	auto duplicate = new QToolButton;
	duplicate->setObjectName("newWindow");
	duplicate->setText(uiText("新建窗口"));
	duplicate->setToolTip(uiText("在新窗口中编辑同一份文档"));
	tabRow->addWidget(duplicate);
	tabRow->addStretch();
	tabRow->addWidget(hideView);
	panel->addLayout(tabRow);
	connect(duplicate, &QToolButton::clicked, this,
			[this]
			{
				if (newWindow)
					newWindow();
			});
	auto stack = new QStackedWidget;
	panel->addWidget(stack);
	auto headings = new QWidget;
	stack->addWidget(headings);
	files = new FilesView;
	files->setDocument({});
	stack->addWidget(files);
	connect(tabs, &QTabBar::currentChanged, stack, &QStackedWidget::setCurrentIndex);
	panel = new QVBoxLayout(headings);
	panel->setContentsMargins(0, 0, 0, 0);
	top = new QToolButton;
	top->setObjectName("preface");
	top->setText("↑");
	top->setAccessibleName(uiText("返回文档开头"));
	top->setToolTip(uiText("跳到标题前的正文"));
	top->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	panel->addWidget(top);
	connect(top, &QToolButton::clicked, this,
			[this]
			{
				go(0);
			});
	tree = new Tree;
	tree->setObjectName("headings");
	tree->setVerticalScrollBar(new EditorScrollBar(tree));
	tree->setItemDelegate(new TitleDelegate(edit, tree));
	tree->setHeaderHidden(true);
	tree->setIndentation(17);
	tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	tree->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
	tree->header()->setStretchLastSection(false);
	tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
	tree->header()->setMinimumSectionSize(238);
	tree->setMouseTracking(true);
	tree->setContextMenuPolicy(Qt::CustomContextMenu);
	panel->addWidget(tree);
	refresh.setSingleShot(true);
	connect(&refresh, &QTimer::timeout, this, &Outline::rebuild);
	connect(edit->document(), &QTextDocument::contentsChanged, this,
			[this]
			{
				if (!isHidden())
					refresh.start(85);
			});
	connect(edit, &Editor::cursorPositionChanged, this,
			[this]
			{
				if (!isHidden() && !refresh.isActive())
					selectCurrent();
			});
	connect(tree, &QTreeWidget::itemClicked, this,
			[this](auto item, int)
			{
				go(item->data(0, Qt::UserRole + 2).toInt());
			});
	connect(tree, &QTreeWidget::customContextMenuRequested, this, &Outline::menuAt);
}
void Outline::go(int row)
{
	auto b = edit->document()->findBlockByNumber(row);
	if (!b.isValid())
		return;
	edit->setTextCursor(QTextCursor(b));
	edit->centerCursor();
	edit->setFocus();
}
void Outline::selectCurrent()
{
	int row = edit->textCursor().blockNumber();
	QTreeWidgetItem *current = nullptr;
	for (auto &h : heads)
	{
		if (h.row > row)
			break;
		current = h.item;
	}
	while (current && current->parent() && !current->parent()->isExpanded())
		current = current->parent();
	if (tree->currentItem() != current)
		tree->setCurrentItem(current);
}
void Outline::rebuild()
{
	refresh.stop();
	if (isHidden())
		return;
	QSet<QString> collapsed;
	for (auto &h : heads)
		if (h.item->childCount() && !h.item->isExpanded())
			collapsed.insert(QString::number(h.row) + ":" + h.label);
	int scroll = tree->verticalScrollBar()->value();
	tree->setUpdatesEnabled(false);
	tree->clear();
	heads.clear();
	QList<int> path;
	bool intro = false, math = false;
	static const QRegularExpression closing(R"([ \t]+#+[ \t]*$)");
	static const QRegularExpression setext(R"(^ {0,3}(=+|-+)[ \t]*$)");
	static const QRegularExpression fence(R"(^[ \t]*(?:>[ \t]*)*(\x60{3,}|~{3,}))");
	QString delimiter;
	for (auto b = edit->document()->begin(); b.isValid(); b = b.next())
	{
		auto s = b.text();
		if (!delimiter.isEmpty())
		{
			auto t = editing::unquote(s, editing::depth(s)).trimmed();
			if (t.size() >= delimiter.size() && t == QString(t.size(), delimiter[0]))
				delimiter.clear();
			continue;
		}
		if (s.trimmed() == "$$")
		{
			math = !math;
			intro |= heads.isEmpty();
			continue;
		}
		if (math)
			continue;
		if (s.trimmed().startsWith("\\["))
		{
			auto last = texmarks::display(b);
			if (last.isValid())
			{
				intro |= heads.isEmpty();
				b = last;
				continue;
			}
		}
		auto f = fence.match(s);
		if (f.hasMatch())
		{
			delimiter = f.captured(1);
			intro |= heads.isEmpty();
			continue;
		}
		if (s.trimmed().isEmpty())
			continue;
		const auto m = appearance::atx.match(s);
		int level = 0, lines = 1;
		QString label;
		if (m.hasMatch())
		{
			level = m.capturedLength(1);
			label = s.mid(m.capturedEnd()).remove(closing).trimmed();
		}
		else if (b.next().isValid() && editing::indent(s) < 4 && !s.trimmed().startsWith('>') &&
				 !editing::ordered.match(s).hasMatch() && !editing::bullet.match(s).hasMatch() &&
				 !editing::circled.match(s).hasMatch() && setext.match(b.next().text()).hasMatch())
		{
			level = b.next().text().contains('=') ? 1 : 2;
			label = s.trimmed();
			lines = 2;
		}
		else
		{
			intro |= heads.isEmpty();
			continue;
		}
		int i = heads.size(), row = b.blockNumber();
		while (!path.isEmpty() && heads[path.last()].level >= level)
			heads[path.takeLast()].end = i;
		int parent = path.isEmpty() ? -1 : path.last();
		auto item = parent < 0 ? new QTreeWidgetItem(tree) : new QTreeWidgetItem(heads[parent].item);
		item->setText(0, label);
		item->setToolTip(0, label.toHtmlEscaped());
		item->setData(0, Qt::UserRole, i);
		item->setData(0, Qt::UserRole + 1, level);
		item->setData(0, Qt::UserRole + 2, row);
		heads.append({row, level, lines, parent, 0, label, item});
		path.append(i);
		if (lines == 2)
			b = b.next();
	}
	for (int i : path)
		heads[i].end = heads.size();
	top->setVisible(intro && !heads.isEmpty());
	expandLevels();
	for (auto &h : heads)
		if (collapsed.contains(QString::number(h.row) + ":" + h.label))
			h.item->setExpanded(false);
	selectCurrent();
	tree->verticalScrollBar()->setValue(scroll);
	tree->setUpdatesEnabled(true);
}
void Outline::expandLevels()
{
	for (auto &h : heads)
	{
		h.item->setHidden(h.level > depth);
		h.item->setExpanded(h.level < depth);
	}
}
int Outline::sibling(int i, int delta) const
{
	for (int j = i + delta; j >= 0 && j < heads.size(); j += delta)
	{
		if (heads[j].level < heads[i].level)
			break;
		if (heads[j].level == heads[i].level)
			return j;
	}
	return -1;
}
static QIcon commandIcon(QChar key, bool light)
{
	QPixmap icon(48, 48);
	icon.fill(Qt::transparent);
	QPainter pen(&icon);
	pen.setRenderHint(QPainter::Antialiasing);
	pen.scale(2, 2);
	const auto k = key.unicode();
	auto ink = theme::ink(QColor("#88abda"), light);
	if (k == 'M' || k == 'T')
		ink = light ? QColor("#247346") : QColor("#73cf96");
	if (k == 'D')
		ink = light ? QColor("#b53440") : QColor("#eb7070");
	pen.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	if (k == 'D')
	{
		pen.drawLine(6, 6, 18, 18);
		pen.drawLine(18, 6, 6, 18);
	}
	else if (k == 'S')
	{
		pen.drawRoundedRect(QRectF(4, 3, 14, 18), 2, 2);
		for (int y : {8, 12, 16})
			pen.drawLine(7, y, 14, y);
	}
	else if (k == 'E' || k == 'C')
	{
		for (int i : {-1, 1})
		{
			int y = 12 + i * 6, delta = (k == 'E' ? 1 : -1) * i * 3;
			drawing::polyline(pen, {{7., double(y - delta)}, {12., double(y)}, {17., double(y - delta)}});
		}
	}
	else if (k == 'M' || k == 'T' || k == 'V' || k == 'N')
	{
		pen.translate(12, 12);
		pen.rotate(k == 'M' ? 180 : k == 'T' ? 0 : k == 'V' ? -90 : 90);
		if (k == 'M' || k == 'T')
			pen.drawLine(-9, 0, 8, 0);
		drawing::polyline(pen, {{2, -6}, {8, 0}, {2, 6}});
	}
	else
		return {};
	return QIcon(icon);
}

void Outline::menuAt(QPoint pos)
{
	if (refresh.isActive())
		rebuild();
	auto item = tree->itemAt(pos);
	if (!item)
		return;
	const int i = item->data(0, Qt::UserRole).toInt();
	const auto h = heads[i];
	tree->setCurrentItem(item);
	const int revision = edit->document()->revision();
	QMenu menu(this);
	auto add = [&](QString name, QChar key, bool enabled = true)
	{
		auto action = menu.addAction(commandIcon(key, edit->isLight()), name + "(&" + key + ")");
		action->setData(QString(key));
		action->setEnabled(enabled);
	};
	bool canDemote = true;
	for (int j = i; j < h.end; ++j)
		canDemote &= heads[j].level < 6;
	add(uiText("升级"), 'M', h.level > 1);
	add(uiText("降级"), 'T', canDemote);
	menu.addSeparator();
	add(uiText("上移"), 'V', sibling(i, -1) >= 0);
	add(uiText("下移"), 'N', sibling(i, 1) >= 0);
	menu.addSeparator();
	add(uiText("在前面插入新标题"), 'B');
	add(uiText("在后面插入新标题"), 'A');
	add(uiText("新建副标题"), 'U', h.level < 6);
	add(uiText("删除"), 'D');
	menu.addSeparator();
	add(uiText("选择标题和内容"), 'S');
	menu.addSeparator();
	add(uiText("全部展开"), 'E');
	add(uiText("全部折叠"), 'C');
	auto levels = menu.addMenu(uiText("显示标题级别(&H)"));
	for (int n = 1; n <= 6; n++)
	{
		auto action = levels->addAction(QString(uiText("显示到第 %1 级(&%1)")).arg(n));
		action->setData(QString::number(n));
	}
	auto action = menu.exec(tree->viewport()->mapToGlobal(pos));
	if (!action || edit->document()->revision() != revision)
		return;
	auto key = action->data().toString();
	if (key.isEmpty())
		return;
	if (key == "E" || key == "C" || key[0].isDigit())
	{
		depth = key[0].isDigit() ? key.toInt() : 6;
		expandLevels();
		if (key == "C")
			tree->collapseAll();
	}
	else
		change(i, key[0]);
}

void Outline::change(int i, QChar key)
{
	if (edit->isReadOnly() && key != 'S')
		return;
	const auto h = heads[i];
	auto doc = edit->document();
	auto at = [&](int index)
	{
		return index < heads.size() ? doc->findBlockByNumber(heads[index].row).position() : doc->characterCount() - 1;
	};
	int first = at(i), last = at(h.end), target = first;
	QTextCursor c(doc);
	auto range = [&](int a, int b)
	{
		c.setPosition(a);
		c.setPosition(b, QTextCursor::KeepAnchor);
	};
	auto source = [&](int a, int b)
	{
		range(a, b);
		return c.selectedText().replace(QChar::ParagraphSeparator, '\n');
	};
	if (key == 'S')
	{
		range(first, last);
		edit->setTextCursor(c);
		edit->setFocus();
		return;
	}
	c.beginEditBlock();
	if (key == 'D')
	{
		range(first, last);
		c.removeSelectedText();
	}
	else if (key == 'M' || key == 'T')
	{
		for (int j = h.end - 1; j >= i; --j)
		{
			const auto &part = heads[j];
			auto b = doc->findBlockByNumber(part.row);
			int level = part.level + (key == 'M' ? -1 : 1);
			if (part.lines == 2)
			{
				range(b.position(), b.next().position() + b.next().text().size());
				c.insertText(QString(level, '#') + " " + part.label);
			}
			else
			{
				auto start = b.position() + b.text().indexOf('#');
				range(start, start + part.level);
				c.insertText(QString(level, '#'));
			}
		}
	}
	else if (key == 'V' || key == 'N')
	{
		int left = key == 'V' ? sibling(i, -1) : i;
		int right = heads[left].end;
		int a = at(left), b = at(right), end = at(heads[right].end);
		auto one = source(a, b), two = source(b, end);
		// Preserve paragraph spacing between siblings and the file's final LF.
		const int split = one.lastIndexOf(QRegularExpression("[^\\n]")) + 1;
		const int tail = two.lastIndexOf(QRegularExpression("[^\\n]")) + 1;
		const auto separator = one.mid(split), trailing = two.mid(tail);
		one = one.left(split) + trailing;
		two = two.left(tail) + separator;
		range(a, end);
		c.insertText(two + one);
		target = key == 'V' ? a : a + two.size();
	}
	else
	{
		const bool child = key == 'U';
		// Both a new sibling and a new child follow the complete subtree.
		const int index = key == 'B' ? i : h.end;
		int pos = at(index);
		QString prefix;
		if (index == heads.size() && pos > 0 && doc->characterAt(pos - 1) != QChar::ParagraphSeparator)
			prefix = "\n";
		const QString marker(h.level + int(child), '#');
		c.setPosition(pos);
		c.insertText(prefix + marker + " " + (index < heads.size() ? "\n" : ""));
		target = pos + prefix.size() + marker.size() + 1;
	}
	c.endEditBlock();
	c.setPosition(qMin(target, doc->characterCount() - 1));
	edit->setTextCursor(c);
	edit->setFocus();
	rebuild();
	for (auto item = tree->currentItem(); item; item = item->parent())
		item->setExpanded(true);
}
