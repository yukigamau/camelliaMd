module;
#include "locale_ui.h"
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include <md4c.h>

module cam.ui;
import cam.document;
import cam.markdown;

QTextTable *richTable(QTextDocument *doc)
{
	if (doc)
		for (auto frame : doc->rootFrame()->childFrames())
			if (auto t = qobject_cast<QTextTable *>(frame))
				return t;
	return nullptr;
}
QRectF cellRect(QTextTable *t, int row, int col)
{
	auto layout = t->document()->documentLayout();
	auto rect = [&](int r, int c)
	{
		return layout->blockBoundingRect(t->cellAt(r, c).firstCursorPosition().block());
	};
	auto r = rect(row, col);
	auto whole = layout->frameBoundingRect(t);
	r.setRight(col + 1 < t->columns() ? rect(row, col + 1).left() - 12 : whole.right() - 8);
	r.setBottom(row + 1 < t->rows() ? rect(row + 1, col).top() - 12 : whole.bottom() - 8);
	return r.adjusted(-5, -5, 5, 5);
}
namespace
{
	struct Range
	{
		int start, end;
	};
	QList<Range> fields(QString s)
	{
		QList<Range> result;
		int start = 0;
		auto push = [&](int i)
		{
			int a = start, b = i;
			while (a < b && s[a].isSpace())
				++a;
			while (b > a && s[b - 1].isSpace())
				--b;
			if (a == b && a > start)
				a = b = start + 1;
			result.append({a, b});
		};
		for (int i = 0; i < s.size(); ++i)
		{
			if (s[i] == '\\')
			{
				++i;
				continue;
			}
			if (s[i] != '|')
				continue;
			if (start || !s.left(i).trimmed().isEmpty())
				push(i);
			start = i + 1;
		}
		if (!s.mid(start).trimmed().isEmpty())
			push(s.size());
		return result;
	}
} // namespace
void Editor::closeCell()
{
	gridStart = -1;
	if (cell)
	{
		if (cell->hasFocus())
			setFocus();
		cell->hide();
		insertRow->hide();
		insertColumn->hide();
		deleteRow->hide();
		deleteColumn->hide();
	}
}
void Editor::positionCell()
{
	if (gridStart < 0)
		return;
	auto t = richTable(previews.value(gridStart).rich.get());
	if (!t || gridRow >= t->rows() || gridColumn >= t->columns() || isReadOnly())
	{
		closeCell();
		return;
	}
	auto top = blockBoundingGeometry(document()->findBlockByNumber(gridStart)).translated(contentOffset()).top();
	auto r = cellRect(t, gridRow, gridColumn).translated(document()->documentMargin(), top).toAlignedRect();
	r.setWidth(qMax(44, r.width()));
	r.setRight(qMin(r.right(), viewport()->width() - int(document()->documentMargin()) - 5));
	cell->setGeometry(r);
	int y = qRound(top + t->document()->size().height() + 4);
	if (y + 30 > viewport()->height())
		y = qMax(0, qRound(top) - 31);
	int x = qBound(0, r.left(), qMax(0, viewport()->width() - 246));
	insertRow->setGeometry(x, y, 60, 30);
	insertColumn->setGeometry(x + 61, y, 60, 30);
	deleteRow->setGeometry(x + 122, y, 60, 30);
	deleteColumn->setGeometry(x + 183, y, 60, 30);
	deleteRow->setEnabled(gridRow > 0);
	deleteColumn->setEnabled(t->columns() > 1);
}
void Editor::openCell(int first, int row, int column)
{
	if (isReadOnly())
		return;
	if (!cell)
	{
		cell = new QLineEdit(viewport());
		cell->setObjectName("tableCell");
		cell->installEventFilter(this);
		auto button = [this](QString label, bool col, bool remove = false)
		{
			auto b = new QToolButton(viewport());
			b->setText(label);
			b->setFocusPolicy(Qt::NoFocus);
			b->setObjectName(col ? "addColumn" : "addRow");
			b->setToolTip(col ? uiText("在右侧插入列  Ctrl+Shift+→") : uiText("在下方插入行  Enter"));
			if (remove)
			{
				b->setObjectName(col ? "deleteColumn" : "deleteRow");
				b->setToolTip(col ? uiText("删除当前列") : uiText("删除当前数据行"));
				connect(b, &QToolButton::clicked, this,
						[this, col]
						{
							removeCell(col);
						});
				return b;
			}
			connect(b, &QToolButton::clicked, this,
					[this, col]
					{
						addCell(col);
					});
			return b;
		};
		insertRow = button(uiText("＋ 行"), false);
		insertColumn = button(uiText("＋ 列"), true);
		deleteRow = button(uiText("− 行"), false, true);
		deleteColumn = button(uiText("− 列"), true, true);
		connect(cell, &QLineEdit::textEdited, this,
				[this](QString value)
				{
					if (gridStart < 0 || isReadOnly())
						return;
					auto block = document()->findBlockByNumber(gridStart + gridRow + (gridRow > 0));
					// Keep the original padding outside the replacement range even
					// while the user is typing spaces or an escaped pipe.
					int start = cell->property("start").toInt();
					int end = start + cell->property("length").toInt();
					if (!block.isValid() || end > block.text().size())
						return;
					QScopedValueRollback guard(editingCell, true);
					QTextCursor c(block);
					c.setPosition(block.position() + start);
					c.setPosition(block.position() + end, QTextCursor::KeepAnchor);
					value.replace('\n', ' ').replace('\r', ' ');
					value.replace('|', "\\|");
					cell->setProperty("length", int(value.size()));
					c.insertText(value);
					project();
				});
	}
	auto b = document()->findBlockByNumber(first + row + (row > 0));
	auto parts = fields(b.text());
	if (column < 0 || column >= parts.size())
		return;
	auto range = parts[column];
	QTextCursor c(b);
	c.setPosition(b.position() + range.start);
	setTextCursor(c);
	gridStart = first;
	gridRow = row;
	gridColumn = column;
	cell->setProperty("start", range.start);
	cell->setProperty("length", range.end - range.start);
	cell->setText(b.text().mid(range.start, range.end - range.start).replace("\\|", "|"));
	cell->setFont(font());
	auto style =
		QString("background:%1;color:%2;border:1px solid %3;border-radius:3px;padding:1px;")
			.arg(light ? "#fbfbfc" : "#252528", light ? "#151515" : "#fafafa", window()->property("accent").toString());
	for (QWidget *w : QList<QWidget *>{cell, insertRow, insertColumn, deleteRow, deleteColumn})
	{
		w->setStyleSheet(style);
		w->show();
		w->raise();
	}
	project();
	if (gridStart >= 0)
	{
		cell->setFocus();
		cell->selectAll();
	}
}
void Editor::removeCell(bool column)
{
	auto p = previews.value(gridStart);
	auto t = richTable(p.rich.get());
	if (!t || isReadOnly() || (column ? t->columns() < 2 : gridRow == 0))
		return;
	int first = gridStart, row = gridRow, col = gridColumn;
	closeCell();
	QTextCursor c(document());
	c.beginEditBlock();
	if (column)
	{
		for (int n = p.last; n >= first; --n)
		{
			auto b = document()->findBlockByNumber(n);
			auto s = b.text();
			auto parts = fields(s);
			if (col >= parts.size())
				continue;
			QStringList cells;
			for (int i = 0; i < parts.size(); ++i)
				if (i != col)
					cells << s.mid(parts[i].start, parts[i].end - parts[i].start);
			c.setPosition(b.position());
			c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
			c.insertText("| " + cells.join(" | ") + " |");
		}
	}
	else
	{
		auto b = document()->findBlockByNumber(first + row + 1);
		c.setPosition(b.position() - 1);
		c.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
		c.removeSelectedText();
	}
	c.endEditBlock();
	schedule();
}
void Editor::addCell(bool col)
{
	auto p = previews.value(gridStart);
	auto table = richTable(p.rich.get());
	if (!table || isReadOnly())
		return;
	int first = gridStart, row = gridRow, column = gridColumn;
	if (col && table->columns() >= 128)
		return;
	QScopedValueRollback guard(editingCell, true);
	QTextCursor c(document());
	c.beginEditBlock();
	if (col)
	{
		for (int n = p.last; n >= first; --n)
		{
			auto b = document()->findBlockByNumber(n);
			auto parts = fields(b.text());
			if (parts.isEmpty())
				continue;
			int idx = qMin(column, int(parts.size() - 1));
			c.setPosition(b.position() + parts[idx].end);
			c.insertText(n == first + 1 ? " | ---" : " |  ");
		}
		++column;
	}
	else
	{
		auto b = document()->findBlockByNumber(first + row + 1);
		c.setPosition(b.position() + b.text().size());
		c.insertText("\n|" + QString("  |").repeated(table->columns()));
		++row;
	}
	c.endEditBlock();
	openCell(first, row, column);
}
bool Editor::eventFilter(QObject *obj, QEvent *event)
{
	if (obj == viewport() && event->type() == QEvent::ToolTip)
	{
		auto help = static_cast<QHelpEvent *>(event);
		auto p = previews.value(cursorForPosition(help->pos()).blockNumber());
		if (p.rich)
		{
			auto top = blockBoundingGeometry(document()->findBlockByNumber(p.first)).translated(contentOffset()).top();
			if (firstVisibleBlock().blockNumber() >= p.first && firstVisibleBlock().blockNumber() <= p.last)
				top -= scrollInset;
			int at = p.rich->documentLayout()->hitTest(
				QPointF(help->pos()) - QPointF(document()->documentMargin(), top), Qt::ExactHit);
			if (at >= 0 && at < p.rich->characterCount() - 1)
			{
				QTextCursor c(p.rich.get());
				c.setPosition(at);
				c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
				auto title = c.charFormat().toolTip();
				if (!title.isEmpty())
				{
					QToolTip::showText(help->globalPos(), Qt::convertFromPlainText(title), viewport());
					return true;
				}
			}
		}
	}
	if (obj == cell && gridStart >= 0 && event->type() == QEvent::KeyPress)
	{
		auto e = static_cast<QKeyEvent *>(event);
		int key = e->key();
		auto p = previews.value(gridStart);
		auto t = richTable(p.rich.get());
		if (!t)
			return false;
		bool enter = key == Qt::Key_Return || key == Qt::Key_Enter;
		if (e->matches(QKeySequence::Undo) || e->matches(QKeySequence::Redo))
		{
			closeCell();
			if (e->matches(QKeySequence::Undo))
				undo();
			else
				redo();
			project();
			return true;
		}
		if (key == Qt::Key_Escape || (enter && e->modifiers() & Qt::ControlModifier))
		{
			closeCell();
			setFocus();
			auto b = document()->findBlockByNumber(p.last);
			QTextCursor c(b);
			if (b.next().isValid())
				c = QTextCursor(b.next());
			else
			{
				c.movePosition(QTextCursor::EndOfBlock);
				c.insertBlock();
			}
			setTextCursor(c);
			return true;
		}
		if (enter)
		{
			addCell(false);
			return true;
		}
		if (e->keyCombination() == (Qt::CTRL | Qt::SHIFT | Qt::Key_Right))
		{
			addCell(true);
			return true;
		}
		if (e->modifiers() == Qt::NoModifier && !cell->hasSelectedText())
		{
			if (key == Qt::Key_Left && cell->cursorPosition() == 0 && gridColumn > 0)
			{
				openCell(gridStart, gridRow, gridColumn - 1);
				cell->end(false);
				return true;
			}
			if (key == Qt::Key_Right && cell->cursorPosition() == cell->text().size() && gridColumn + 1 < t->columns())
			{
				openCell(gridStart, gridRow, gridColumn + 1);
				cell->home(false);
				return true;
			}
		}
		if (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Up || key == Qt::Key_Down)
		{
			int columns = t->columns();
			int i = gridRow * columns + gridColumn +
					(key == Qt::Key_Backtab ? -1
					 : key == Qt::Key_Up	? -columns
					 : key == Qt::Key_Down	? columns
											: 1);
			if (i >= columns * t->rows())
			{
				addCell(false);
				if (key == Qt::Key_Tab && gridStart >= 0)
					openCell(gridStart, gridRow, 0);
			}
			else if (i >= 0)
				openCell(gridStart, i / columns, i % columns);
			return true;
		}
	}
	return QPlainTextEdit::eventFilter(obj, event);
}
