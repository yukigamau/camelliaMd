module;
#include <QtWidgets/QtWidgets>
module cam.ui;

QTextTable *richTable(QTextDocument *);

void Editor::keyPressEvent(QKeyEvent *event)
{
	const bool headingDigit = event->key() >= Qt::Key_1 && event->key() <= Qt::Key_6;
	if (headingDigit && event->modifiers() == (Qt::ControlModifier | Qt::KeypadModifier))
	{
		event->ignore();
		return;
	}
	if (!isReadOnly() && headingDigit && event->modifiers() == Qt::ControlModifier)
	{
		setHeadingLevel(event->key() - Qt::Key_0);
		return;
	}
	if (event->key() == Qt::Key_F12)
	{
		jumpTo(referenceAt(textCursor()));
		return;
	}
	if (event->matches(QKeySequence::SelectAll))
	{
		selectCodeOrDocument();
		return;
	}
	if (boxMode && boxKey(event))
	{
		event->accept();
		return;
	}
	if (!isReadOnly() && textCursor().hasSelection() && selectionKey(event))
		return;
	if (!isReadOnly() && choices->handle(event))
		return;
	if (!highlight->sourceMode && !(event->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier)) &&
		(event->key() == Qt::Key_Up || event->key() == Qt::Key_Down))
	{
		moveVertical(event);
		return;
	}
	if (handlePreviewKey(event))
		return;
	if (!isReadOnly() && event->key() == Qt::Key_Tab && !(event->modifiers() & ~Qt::KeypadModifier))
	{
		insertTab();
		return;
	}
	if (!isReadOnly() && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
		!(event->modifiers() & ~Qt::KeypadModifier) && continueMarkup())
		return;
	if (!highlight->sourceMode && !(event->modifiers() & ~Qt::ShiftModifier) &&
		(event->key() == Qt::Key_Left || event->key() == Qt::Key_Right))
	{
		moveHorizontal(event);
		return;
	}
	const bool paragraph = doubleBreak && !highlight->sourceMode && !(event->modifiers() & ~Qt::KeypadModifier);
	if (isReadOnly() || (event->key() != Qt::Key_Return && event->key() != Qt::Key_Enter) ||
		(!paragraph && (event->modifiers() & ~Qt::KeypadModifier) != Qt::ShiftModifier))
	{
		handleTextKey(event);
		return;
	}
	insertLineBreak(paragraph);
	event->accept();
}

void Editor::setHeadingLevel(int level)
{
	auto c = textCursor();
	auto first = document()->findBlock(c.selectionStart());
	auto last = document()->findBlock(qMax(c.selectionStart(), c.selectionEnd() - 1));
	QString prefix = QString(level, '#') + " ";
	static const QRegularExpression heading(R"(^ {0,3}#{1,6}(?:[ \t]+|$))");
	c.beginEditBlock();
	for (auto b = last; b.isValid() && b.blockNumber() >= first.blockNumber(); b = b.previous())
	{
		if (b.userState() > 0 || b.previous().userState() > 0 || (first != last && b.text().trimmed().isEmpty()))
			continue;
		auto old = heading.match(b.text());
		QTextCursor line(b);
		if (old.hasMatch())
			line.setPosition(b.position() + old.capturedLength(), QTextCursor::KeepAnchor);
		if (line.selectedText() != prefix)
			line.insertText(prefix);
	}
	c.endEditBlock();
	setTextCursor(c);
	schedule();
}

void Editor::selectCodeOrDocument()
{
	auto c = textCursor();
	auto b = c.block();
	if (b.userState() > 0 || b.previous().userState() > 0)
	{
		auto start = b;
		while (start.previous().isValid() && start.previous().userState() > 0)
			start = start.previous();
		auto end = start;
		while (end.userState() > 0 && end.next().isValid())
			end = end.next();
		if (start.next().isValid())
		{
			c.setPosition(start.next().position());
			c.setPosition(
				qMax(c.position(), end.userState() > 0 ? end.position() + end.length() - 1 : end.position() - 1),
				QTextCursor::KeepAnchor);
			setTextCursor(c);
		}
		return;
	}
	static const QRegularExpression spans(R"((?<![\\\x60])(\x60+)(?!\x60)(.+?)(?<!\x60)\1(?!\x60))");
	auto matches = spans.globalMatch(b.text());
	while (matches.hasNext())
	{
		auto m = matches.next();
		if (c.positionInBlock() < m.capturedStart() || c.positionInBlock() >= m.capturedEnd())
			continue;
		c.setPosition(b.position() + m.capturedStart(2));
		c.setPosition(b.position() + m.capturedEnd(2), QTextCursor::KeepAnchor);
		setTextCursor(c);
		return;
	}
	selectAll();
}

void Editor::moveVertical(QKeyEvent *event)
{
	auto c = textCursor();
	if (verticalX < 0)
		verticalX = cursorRect(c).x() - qRound(contentOffset().x());
	bool down = event->key() == Qt::Key_Down;
	auto mode = event->modifiers().testFlag(Qt::ShiftModifier) ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
	do
	{
		c.setVerticalMovementX(verticalX);
		if (!c.movePosition(down ? QTextCursor::Down : QTextCursor::Up, mode))
			return;
	} while (foldedBlocks.contains(c.blockNumber()) ||
			 (c.block().text().isEmpty() && c.block().next().isValid() && c.block().previous().isValid() &&
			  !c.block().previous().text().trimmed().isEmpty() && c.block().userState() <= 0 &&
			  c.block().previous().userState() <= 0));
	QScopedValueRollback guard(movingVertically, true);
	setTextCursor(c);
	ensureCursorVisible();
	schedule();
}

void Editor::moveHorizontal(QKeyEvent *event)
{
	auto old = textCursor();
	QPlainTextEdit::keyPressEvent(event);
	bool forward = event->key() == Qt::Key_Right;
	auto c = textCursor();
	auto b = c.block();
	if (b != old.block() && b.text().isEmpty() && b.userState() <= 0 && b.previous().isValid() &&
		!b.previous().text().trimmed().isEmpty() && b.next().isValid())
	{
		auto mode = event->modifiers() & Qt::ShiftModifier ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
		auto target = b;
		if (target.isValid() && target.text().isEmpty() && target.userState() <= 0)
			target = forward ? target.next() : target.previous();
		if (!target.isValid() && forward)
			target = document()->lastBlock();
		if (target.isValid())
		{
			c.setPosition(target.position() + (forward ? 0 : target.length() - 1), mode);
			setTextCursor(c);
		}
	}
}

bool Editor::handlePreviewKey(QKeyEvent *event)
{
	if (doubleBreak && !highlight->sourceMode && !isReadOnly() && event->key() == Qt::Key_Backspace &&
		!(event->modifiers() & ~Qt::KeypadModifier))
	{
		auto c = textCursor();
		auto prev = c.block().previous();
		if (!c.hasSelection() && !c.positionInBlock() && prev.isValid() && prev.text().isEmpty() &&
			prev.previous().isValid() && !prev.previous().text().trimmed().isEmpty() && prev.userState() <= 0 &&
			prev.previous().userState() <= 0 && !foldedBlocks.contains(prev.blockNumber()))
		{
			c.setPosition(prev.position() - 1, QTextCursor::KeepAnchor);
			c.removeSelectedText();
			setTextCursor(c);
			return true;
		}
	}
	if (!isReadOnly() && !highlight->sourceMode && !textCursor().hasSelection())
	{
		auto current = textCursor();
		auto p = previews.value(current.blockNumber());
		auto table = richTable(p.rich.get());
		if (table && p.first < p.last && document()->findBlockByNumber(p.first).text().contains('|') &&
			!(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier)) &&
			(!event->text().isEmpty() || event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace))
		{
			int row = qBound(0, current.blockNumber() - p.first - 1, table->rows() - 1);
			int column = qBound(0, int(current.block().text().left(current.positionInBlock()).count('|')) - 1,
								table->columns() - 1);
			openCell(p.first, row, column);
			if (gridStart >= 0 && event->key() != Qt::Key_Return && event->key() != Qt::Key_Enter)
				QApplication::sendEvent(cell, event);
			return true;
		}
	}
	return false;
}

void Editor::insertTab()
{
	auto c = textCursor();
	c.beginEditBlock();
	auto line = c.block().text();
	auto pad = literalTab ? QString("\t") : QString("    ");
	auto q = appearance::quotePrefix.match(line);
	auto num = editing::ordered.match(line);
	auto ring = editing::circled.match(line);
	auto bullet = editing::bullet.match(line);
	auto atMarker = [&](const QRegularExpressionMatch &m)
	{
		return c.block().userState() <= 0 && m.hasMatch() && c.positionInBlock() == m.capturedEnd();
	};
	if (atMarker(q))
		c.insertText("> ");
	else if (atMarker(num) || atMarker(ring) || atMarker(bullet))
	{
		QTextCursor head(c.block());
		auto m = num.hasMatch() ? num : ring;
		if (m.hasMatch())
		{
			head.setPosition(c.block().position() + m.capturedStart(2));
			head.setPosition(c.block().position() + m.capturedEnd(2), QTextCursor::KeepAnchor);
			head.insertText(num.hasMatch() ? "1" : "①");
		}
		head.movePosition(QTextCursor::StartOfBlock);
		head.insertText(pad);
	}
	else
		c.insertText(pad);
	normalizeLists(c);
	c.endEditBlock();
	setTextCursor(c);
}

void Editor::handleTextKey(QKeyEvent *event)
{
	const auto key = event->key();
	const bool printable = !event->text().isEmpty() && event->text().at(0).isPrint() &&
						   !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
	const bool adjust =
		!isReadOnly() && (key == Qt::Key_Backspace || key == Qt::Key_Delete || event->matches(QKeySequence::Cut) ||
						  (printable && (textCursor().hasSelection() ||
										 (event->text().size() == 1 &&
										  (event->text()[0].isSpace() || event->text()[0] == '.' ||
										   event->text()[0] == ')' || editing::circleNumber(event->text()[0]))))));
	if (adjust)
	{
		auto c = textCursor();
		int rev = document()->revision();
		c.beginEditBlock();
		QPlainTextEdit::keyPressEvent(event);
		if (document()->revision() != rev)
		{
			auto current = textCursor();
			c.setPosition(current.anchor());
			c.setPosition(current.position(), QTextCursor::KeepAnchor);
			normalizeLists(c);
			setTextCursor(c);
		}
		c.endEditBlock();
	}
	else
		QPlainTextEdit::keyPressEvent(event);
}

namespace
{
	bool isLiteralBlock(const QTextBlock &block)
	{
		// The highlighter carries fence state across code and Mermaid source lines.
		bool literal = block.previous().userState() > 0 || block.userState() > 0;
		if (!literal)
		{
			for (auto b = block; b.isValid(); b = b.previous())
			{
				if (b.userState() > 0 || b.previous().userState() > 0)
					continue;
				auto line = b.text().trimmed();
				if (line == "$$")
					literal = !literal;
				if (line.startsWith("\\["))
				{
					auto end = texmarks::display(b);
					if (end.isValid() && end.blockNumber() >= block.blockNumber())
					{
						literal = true;
						break;
					}
					if (!end.isValid() && texmarks::closing(line, ']') < 0)
					{
						literal = true;
						break;
					}
				}
				if (line.endsWith("\\]") && !literal)
					break;
			}
		}
		return literal;
	}
} // namespace

void Editor::insertLineBreak(bool paragraph)
{
	auto cursor = textCursor();
	cursor.beginEditBlock();
	cursor.removeSelectedText();
	auto block = cursor.block();
	const auto prefix = block.text().left(cursor.positionInBlock());
	const bool literal = isLiteralBlock(block);
	QString keep;
	if (!literal && editing::indent(prefix) >= 4)
		keep = editing::prefix(prefix);
	if (literal && block.userState() > 0)
	{
		auto start = block;
		while (start.previous().isValid() && start.previous().userState() > 0)
			start = start.previous();
		auto marker = editing::fence.match(start.text());
		if (marker.hasMatch())
			keep = start.text().left(marker.capturedStart(1));
	}
	if (paragraph && !literal)
		cursor.insertBlock();
	if (!paragraph && !literal)
		keep = editing::prefix(prefix) + "    ";
	cursor.insertBlock();
	if (!keep.isEmpty())
		cursor.insertText(keep);
	normalizeLists(cursor);
	cursor.endEditBlock();
	setTextCursor(cursor);
}
