module;
#include <QtWidgets/QtWidgets>
module cam.ui;

bool Editor::selectionKey(QKeyEvent *event)
{
	if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
		return false;
	auto c = textCursor();
	int a = c.selectionStart(), z = c.selectionEnd();
	auto first = document()->findBlock(a), last = document()->findBlock(z - 1);
	if (event->key() == Qt::Key_Tab)
	{
		auto pad = literalTab ? QString("\t") : QString("    ");
		QTextCursor start(first), end(last);
		start.setKeepPositionOnInsert(true);
		end.movePosition(QTextCursor::EndOfBlock);
		c.beginEditBlock();
		for (auto row = last; row.isValid(); row = row.previous())
		{
			QTextCursor at(row);
			at.insertText(pad);
			if (row == first)
				break;
		}
		normalizeLists(c);
		c.endEditBlock();
		start.setPosition(end.position(), QTextCursor::KeepAnchor);
		setTextCursor(start);
		return true;
	}
	auto token = event->text();
	if (token.size() != 1)
		return false;
	QString opening = "*$([{'\"", closing = "*$)]}'\"";
	int k = opening.indexOf(token);
	if (k < 0)
		return false;
	if (k >= 2)
	{
		for (auto row = first; row.isValid(); row = row.next())
		{
			if (row.previous().userState() <= 0 || row.userState() <= 0)
				return false;
			if (row == last)
				break;
		}
	}
	QString left = token, right = closing.mid(k, 1);
	if (k == 1 && first != last)
	{
		left = "$$\n";
		right = "\n$$";
	}
	c.beginEditBlock();
	c.setPosition(z);
	c.insertText(right);
	c.setPosition(a);
	c.insertText(left);
	c.endEditBlock();
	c.setPosition(z + left.size(), QTextCursor::KeepAnchor);
	setTextCursor(c);
	return true;
}

void Editor::cancelBox()
{
	if (!boxMode)
		return;
	boxMode = boxDrag = false;
	boxRanges.clear();
	boxBefore.clear();
	setExtraSelections({});
	setCursorWidth(1);
	if (restoreRendered)
	{
		restoreRendered = false;
		auto action = window()->findChild<QAction *>("sourceMode");
		if (action && action->isChecked())
			action->trigger();
		else
			setSourceMode(false);
	}
	viewport()->update();
}

void Editor::startBox(QMouseEvent *e)
{
	auto hit = cursorForPosition(e->pos());
	auto old = textCursor();
	old.clearSelection();

	closeCell();
	if (!sourceMode())
	{
		auto action = window()->findChild<QAction *>("sourceMode");
		if (action)
			action->trigger();
		else
			setSourceMode(true);
		restoreRendered = true;
	}
	setFocus(Qt::MouseFocusReason);
	boxBefore = boxMode ? boxRanges : QList<BoxRange>{{old, 0}};
	boxAnchor = e->pos();
	boxRow = hit.blockNumber();

	boxDrag = boxMode = true;
	setCursorWidth(0);
	setTextCursor(hit);
	boxTo(boxAnchor);
	e->accept();
}

void Editor::boxTo(QPoint pos)
{
	if (pos.y() < 0 || pos.y() > viewport()->height())
		verticalScrollBar()->setValue(verticalScrollBar()->value() + (pos.y() < 0 ? -1 : 1));
	auto hit = cursorForPosition(pos);
	int end = hit.blockNumber();
	if (end == boxRow && qAbs(pos.x() - boxAnchor.x()) < 3)
	{
		boxRanges = boxBefore;
		auto found = std::find_if(boxRanges.begin(), boxRanges.end(),
								  [&](const BoxRange &r)
								  {
									  return r.cursor.position() == hit.position();
								  });
		if (found == boxRanges.end())
			boxRanges.append({hit, 0});
		else if (boxRanges.size() > 1)
			boxRanges.erase(found);
	}
	else
	{
		boxRanges.clear();
		// QTextLine maps device-independent pixels to grapheme boundaries,
		// including shaped CJK, proportional fonts, tabs and wrapped lines.
		const int left = qMin(boxAnchor.x(), pos.x()), right = qMax(boxAnchor.x(), pos.x());
		auto start = document()->findBlockByNumber(boxRow);
		auto anchor = cursorForPosition(boxAnchor);
		for (int n = qMin(boxRow, end); n <= qMax(boxRow, end); ++n)
		{
			auto b = document()->findBlockByNumber(n);
			auto origin = blockBoundingGeometry(b).translated(contentOffset()).left();
			auto layout = b.layout();
			for (int i = 0; i < layout->lineCount(); ++i)
			{
				auto line = layout->lineAt(i);
				if (n == boxRow && anchor.block() == start)
				{
					int first = layout->lineForTextPosition(anchor.positionInBlock()).lineNumber();
					if (pos.y() >= boxAnchor.y() ? i < first : i > first)
						continue;
				}
				if (n == end)
				{
					int last = layout->lineForTextPosition(hit.positionInBlock()).lineNumber();
					if (pos.y() >= boxAnchor.y() ? i > last : i < last)
						continue;
				}
				QTextCursor c(b);
				c.setPosition(b.position() + line.xToCursor(left - origin));
				c.setPosition(b.position() + line.xToCursor(right - origin), QTextCursor::KeepAnchor);
				int gap = 0;
				if (c.atBlockEnd() && !c.hasSelection())
					gap = qMax(0, qRound((left - origin - line.cursorToX(c.positionInBlock())) /
										 qMax(1., QFontMetricsF(font()).horizontalAdvance(' '))));
				boxRanges.append({c, gap});
			}
		}
	}
	std::sort(boxRanges.begin(), boxRanges.end(),
			  [](const BoxRange &a, const BoxRange &b)
			  {
				  return a.cursor.selectionStart() < b.cursor.selectionStart();
			  });
	showBox();
}
void Editor::mouseMoveEvent(QMouseEvent *e)
{
	if (boxDrag)
	{
		boxTo(e->pos());
		e->accept();
		return;
	}
	if (e->position().x() < document()->documentMargin() - 6)
	{
		static const QCursor arrow = []
		{
			QPixmap pix(24, 24);
			pix.fill(Qt::transparent);
			QPainter p(&pix);
			p.setRenderHint(QPainter::Antialiasing);
			p.setPen(QPen(Qt::black, 1.4));
			p.setBrush(Qt::white);
			p.drawPolygon(QPolygon{{21, 1}, {21, 18}, {16, 14}, {12, 22}, {8, 20}, {12, 12}, {5, 12}});
			p.end();
			return QCursor(pix, 21, 1);
		}();
		viewport()->setCursor(arrow);
	}
	else
		viewport()->setCursor(Qt::IBeamCursor);
	QPlainTextEdit::mouseMoveEvent(e);
}
void Editor::mouseReleaseEvent(QMouseEvent *e)
{
	if (boxDrag)
	{
		boxTo(e->pos());
		boxDrag = false;
		boxBefore.clear();
		if (boxRanges.isEmpty())
			cancelBox();
		e->accept();
		return;
	}
	QPlainTextEdit::mouseReleaseEvent(e);
}
void Editor::showBox()
{
	QList<QTextEdit::ExtraSelection> ranges;
	for (const auto &r : boxRanges)
	{
		if (!r.cursor.hasSelection())
			continue;
		QTextEdit::ExtraSelection sel;
		sel.cursor = r.cursor;
		sel.format.setBackground(palette().highlight());
		sel.format.setForeground(palette().highlightedText());
		ranges << sel;
	}
	setExtraSelections(ranges);
	viewport()->update();
}
void Editor::paintBox(QPainter &g)
{
	const auto space = QFontMetricsF(font()).horizontalAdvance(' ');
	for (const auto &r : boxRanges)
	{
		auto rect = cursorRect(r.cursor);
		rect.translate(qRound(space * r.padding), 0);
		rect.setWidth(2);
		g.fillRect(rect, palette().text());
	}
}
void Editor::replaceBox(QString text, int remove)
{
	auto lines = text.replace("\r\n", "\n").split('\n');
	if (text == "\n")
		lines.clear();
	auto edit = textCursor();
	edit.beginEditBlock();
	// Stored cursors track earlier insertions. Work backwards so multiline
	// replacements cannot invalidate subsequent locations.
	for (int i = boxRanges.size() - 1; i >= 0; --i)
	{
		auto &r = boxRanges[i];
		auto &c = r.cursor;
		auto part = lines.size() == boxRanges.size() ? lines[i] : text;
		if (!part.isEmpty())
		{
			c.insertText(QString(r.padding, ' ') + part);
			r.padding = 0;
		}
		else if (c.hasSelection())
			c.removeSelectedText();
		else if (remove < 0 && r.padding)
			--r.padding;
		else if (remove < 0 && !c.atBlockStart())
			c.deletePreviousChar();
		else if (remove > 0 && !r.padding && !c.atBlockEnd())
			c.deleteChar();
	}
	edit.endEditBlock();
	if (!boxRanges.isEmpty())
		setTextCursor(boxRanges.last().cursor);
	showBox();
}
bool Editor::boxKey(QKeyEvent *e)
{
	if (e->key() == Qt::Key_Escape)
	{
		cancelBox();
		return true;
	}
	if (e->key() == Qt::Key_Control || e->key() == Qt::Key_Shift || e->key() == Qt::Key_Alt)
		return true;
	if (e->matches(QKeySequence::Copy) || e->matches(QKeySequence::Cut))
	{
		QStringList list;
		for (const auto &r : boxRanges)
			list << r.cursor.selectedText();
		QApplication::clipboard()->setText(list.join('\n'));
		if (e->matches(QKeySequence::Cut) && !isReadOnly())
			replaceBox({});
		return true;
	}
	if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right || e->key() == Qt::Key_Home || e->key() == Qt::Key_End)
	{
		auto op = e->key() == Qt::Key_Left	  ? QTextCursor::PreviousCharacter
				  : e->key() == Qt::Key_Right ? QTextCursor::NextCharacter
				  : e->key() == Qt::Key_Home  ? QTextCursor::StartOfBlock
											  : QTextCursor::EndOfBlock;
		for (auto &r : boxRanges)
		{
			auto &c = r.cursor;
			if ((op == QTextCursor::PreviousCharacter && c.atBlockStart()) ||
				(op == QTextCursor::NextCharacter && c.atBlockEnd()))
				continue;
			c.movePosition(op, e->modifiers() & Qt::ShiftModifier ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
			r.padding = 0;
		}
		showBox();
		return true;
	}
	if (!isReadOnly())
	{
		if (e->matches(QKeySequence::Paste))
		{
			replaceBox(QApplication::clipboard()->text());
			return true;
		}
		if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace)
		{
			replaceBox({}, e->key() == Qt::Key_Backspace ? -1 : 1);
			return true;
		}
		if (e->key() == Qt::Key_Tab)
		{
			replaceBox(literalTab ? "\t" : "    ");
			return true;
		}
		if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)
		{
			replaceBox("\n");
			return true;
		}
		if (!e->text().isEmpty() && e->text().front().isPrint() &&
			!(e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)))
		{
			replaceBox(e->text());
			return true;
		}
	}
	cancelBox();
	return false;
}
