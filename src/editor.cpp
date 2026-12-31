module;
#include "locale_ui.h"
#ifdef CAM_HARMONY_UI
#include "desktop.h"
#endif
#include <filesystem>
#include <QtWidgets/QtWidgets>
#include "draw_points.h"
#include <QtNetwork/QtNetwork>
#include <md4c.h>
#include "hash_equal.h"

module cam.ui;
import cam.document;
import cam.markdown;

QTextTable *richTable(QTextDocument *);
QRectF cellRect(QTextTable *, int, int);

Editor::Editor(QWidget *parent) : QPlainTextEdit(parent)
{
	viewport()->installEventFilter(this);
	paper = new PaperLayout(document());
	paper->lineScale = lineSpacing * 1.5;
	document()->setDocumentLayout(paper);
	setFrameShape(QFrame::NoFrame);
	viewport()->setMouseTracking(true);
	highlight = new Highlight(document());
	setFont(QFont(ui::defaultFamily(), 12));
	setVerticalScrollBar(new EditorScrollBar(this));
	choices = new PathChoices(this);
	connect(this, &QPlainTextEdit::cursorPositionChanged, this,
			[this, previous = 0]() mutable
			{
				if (movingVertically)
					return;
				verticalX = -1;
				auto c = textCursor();
				auto b = c.block();
				bool backward = c.position() < previous;
				previous = c.position();
				if (!highlight->sourceMode && !handlingIme && !c.hasSelection() && b.position() > 0 &&
					b.text().trimmed().isEmpty() && b.userState() <= 0 && b.previous().userState() <= 0 &&
					!b.previous().text().trimmed().isEmpty() && b.next().isValid() &&
					paper->extra.value(b.blockNumber()) < 0 && !foldedBlocks.contains(b.blockNumber()))
				{
					c.setPosition(backward ? b.position() - 1 : b.next().position());
					setTextCursor(c);
					return;
				}
				if (!handlingIme && !editingCell)
					choices->suggest(base, light);
			});
	updateTabStops();
	setLineWrapMode(WidgetWidth);
	setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
	document()->setDocumentMargin(24);

	refresh.setSingleShot(true);
	timeout.setSingleShot(true);
	connect(&refresh, &QTimer::timeout, this, &Editor::project);
	connect(this, &QPlainTextEdit::cursorPositionChanged, this,
			[this]
			{
				schedule();
			});
	connect(this, &QPlainTextEdit::selectionChanged, this,
			[this]
			{
				schedule();
			});
	connect(document(), &QTextDocument::contentsChange, this,
			[this](int pos, int removed, int added)
			{
				if (!handlingIme && (removed || added))
				{
					if (!editingCell)
						closeCell();
					scriptResults.clear();
					// Keep geometry above the edit stable when appending at EOF.
					const int row = document()->findBlock(qMin(pos, document()->characterCount() - 1)).blockNumber();
					for (auto it = paper->extra.begin(); it != paper->extra.end();)
					{
						if (it.key() >= row)
							it = paper->extra.erase(it);
						else
							++it;
					}
					schedule();
				}
			});
	connect(verticalScrollBar(), &QScrollBar::valueChanged, this,
			[this]
			{
				schedule();
			});
	connect(&timeout, &QTimer::timeout, this,
			[this]
			{
				worker.kill();
			});
	connect(&worker, &QProcess::finished, this,
			[this](int code, QProcess::ExitStatus status)
			{
				finished(!code && status == QProcess::NormalExit);
			});
	connect(&worker, &QProcess::errorOccurred, this,
			[this](auto err)
			{
				if (err == QProcess::FailedToStart)
					finished(false);
			});
}
Editor::~Editor()
{
	worker.disconnect(this);
	if (worker.state() != QProcess::NotRunning)
	{
		worker.kill();
		worker.waitForFinished(1000);
	}
}
void Editor::inputMethodEvent(QInputMethodEvent *event)
{
	// Qt reports preedit layout changes as document changes. Keep the
	// existing projections until the input method has finished the update.
	if (boxMode && !event->commitString().isEmpty() && !isReadOnly())
	{
		{
			QScopedValueRollback<bool> guard(handlingIme, true);
			QInputMethodEvent clear;
			QPlainTextEdit::inputMethodEvent(&clear);
		}
		replaceBox(event->commitString());
		event->accept();
		return;
	}
	const auto cursor = textCursor();
	const bool changed = cursor.hasSelection() || event->replacementLength() != 0 || !event->commitString().isEmpty();
	{
		QScopedValueRollback<bool> guard(handlingIme, true);
		QPlainTextEdit::inputMethodEvent(event);
	}
	if (changed)
		choices->suggest(base, light);
	else if (!event->preeditString().isEmpty())
		choices->hide();
	if (changed || textCursor().blockNumber() != cursor.blockNumber() || refresh.isActive())
		project();
}
void Editor::setAppearance(bool value, const appearance::Styles &values)
{
	if (value == light && cam::equalEntries(styles, values) && property("appearanceReady").toBool())
		return;
	setProperty("appearanceReady", true);
	styles = values;
	light = value;
	highlight->light = value;
	highlight->styles = values;
	highlight->code = styles.value(appearance::Code);
	const auto ink = styles.value(appearance::Body).color;
	setStyleSheet(ink.isValid() ? "QPlainTextEdit {color:" + ink.name() + ";}" : QString());
	applyFonts();
	for (auto b : copyButtons)
	{
		b->hide();
		b->deleteLater();
	}
	copyButtons.clear();
	project();
}
static bool manualBreak(QStringView text)
{
	if (text.endsWith(u"  "))
		return true;
	int slashes = 0;
	while (text.endsWith(u'\\'))
	{
		++slashes;
		text.chop(1);
	}
	return slashes % 2 != 0;
}

void Editor::setSourceMode(bool enabled)
{
	restoreRendered = false;
	if (highlight->sourceMode == enabled)
		return;
	closeCell();
	cancelBox();
	highlight->sourceMode = enabled;
	highlight->rehighlight();
	project();
	ensureCursorVisible();
}
void Editor::setShowBreaks(bool enabled)
{
	if (showBreaks == enabled)
		return;
	showBreaks = enabled;
	viewport()->update();
}

void Editor::focusOutEvent(QFocusEvent *event)
{
	choices->hide();
	QPlainTextEdit::focusOutEvent(event);
}

namespace
{
	const auto &ordered = editing::ordered;
	const auto &quote = appearance::quotePrefix;
	int sequenceNumber(QTextBlock b)
	{
		auto m = ordered.match(b.text());
		return m.hasMatch() ? m.captured(2).toInt() : -1;
	}
} // namespace

bool Editor::continueMarkup()
{
	auto c = textCursor();
	auto b = c.block();
	if (c.hasSelection() || b.userState() > 0)
		return false;
	auto text = b.text();
	auto q = quote.match(text), num = ordered.match(text);
	auto circle = appearance::circled.match(text);
	auto header = text.trimmed();
	if (c.atBlockEnd() && header.startsWith('|') && header.endsWith('|') &&
		!b.previous().text().trimmed().startsWith('|') && !b.next().text().trimmed().startsWith('|'))
	{
		// Let MD4C validate the header, including escaped pipes.
		int columns = 0;
		for (int i = 1; i < header.size(); ++i)
		{
			if (header[i] == '\\')
			{
				++i;
				continue;
			}
			if (header[i] == '|')
				++columns;
		}
		if (columns >= 2 && columns <= 128 && header.size() <= 4096)
		{
			auto rule = "\n|" + QString(" --- |").repeated(columns);
			bool table = false;
			for (auto &ev : cam::parse((header + rule).toStdString()))
				if (ev.kind == cam::Event::blockStart && ev.type == MD_BLOCK_TABLE)
					table = true;
			if (table)
			{
				int first = c.position() + rule.size() + 3;
				c.beginEditBlock();
				c.insertText(rule + "\n|" + QString("  |").repeated(columns));
				c.setPosition(first);
				c.endEditBlock();
				setTextCursor(c);
				if (!highlight->sourceMode)
					openCell(b.blockNumber(), 1, 0);
				return true;
			}
		}
	}
	static const QRegularExpression bullet(R"(^([ \t]*[-+*][ \t]+)(\[[ xX]\][ \t]+)?)");
	auto item = bullet.match(text);
	QString next;
	int length = 0;
	if (q.hasMatch())
	{
		next = q.captured();
		length = next.size();
		if (next.endsWith('>'))
			next += ' ';
	}
	else if (circle.hasMatch())
	{
		length = circle.capturedLength();
		QChar number = circle.captured(2).at(0);
		if (number == u'㊿' && !text.mid(length).trimmed().isEmpty())
			return false;
		QChar following = number == u'⑳' ? QChar(u'㉑') : number == u'㉟' ? QChar(u'㊱') : QChar(number.unicode() + 1);
		next = circle.captured(1) + following + circle.captured(3);
	}
	else if (num.hasMatch())
	{
		length = num.capturedLength();
		next = num.captured(1) + QString::number(sequenceNumber(b) + 1) + num.captured(3) + " ";
	}
	else if (item.hasMatch())
	{
		length = item.capturedLength();
		next = item.captured(1) + (item.capturedLength(2) > 0 ? "[ ] " : "");
	}
	else
		return false;
	if (c.positionInBlock() < length)
		return false;
	c.beginEditBlock();
	if (text.mid(length).trimmed().isEmpty())
	{
		c.movePosition(QTextCursor::StartOfBlock);
		c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
		QString parent;
		if (q.hasMatch() && editing::depth(text) > 1)
			parent = text.left(text.lastIndexOf('>'));
		else if (!q.hasMatch() && editing::indent(text) > 0)
		{
			auto pad = editing::prefix(text);
			int target = qMax(0, editing::indent(pad) - 4);
			while (editing::indent(pad) > target)
				pad.chop(1);
			parent = pad + text.mid(editing::prefix(text).size());
		}
		if (parent.isEmpty())
			c.removeSelectedText();
		else
			c.insertText(parent);
	}
	else
	{
		if (circle.hasMatch())
			c.insertBlock();
		c.insertBlock();
		c.insertText(next);
	}
	normalizeLists(c);
	c.endEditBlock();
	setTextCursor(c);
	return true;
}

static QString refKey(QString label)
{
	return label.simplified().toCaseFolded();
}
static const QRegularExpression referencePattern(R"((?<!\\)\[([^\]\n]+)\](?:\[([^\]\n]*)\]|(?![\[(])))");
QTextBlock Editor::referenceAt(QTextCursor cursor) const
{
	auto matches = referencePattern.globalMatch(cursor.block().text());
	while (matches.hasNext())
	{
		auto m = matches.next();
		if (cursor.positionInBlock() >= m.capturedStart() && cursor.positionInBlock() <= m.capturedEnd())
			return definitions.value(refKey(m.captured(2).isEmpty() ? m.captured(1) : m.captured(2)));
	}
	return {};
}
void Editor::jumpTo(QTextBlock target)
{
	if (!target.isValid())
		return;
	if (foldedBlocks.contains(target.blockNumber()))
		collapsedHeads.clear();
	setTextCursor(QTextCursor(target));
	project();
	centerCursor();
}

void Editor::normalizeLists(QTextCursor &cursor)
{
	auto changes = editing::numbering(document());
	// QTextCursor instances track document edits; apply backwards so offsets stay valid.
	for (auto it = changes.crbegin(); it != changes.crend(); ++it)
	{
		QTextCursor fix(document());
		fix.setPosition(it->pos);
		fix.setPosition(it->pos + it->length, QTextCursor::KeepAnchor);
		fix.insertText(it->value);
	}
}
static void replaceEditedText(Editor *edit, const QString &next)
{
	if (edit->isReadOnly())
		return;
	auto old = edit->document()->toRawText().replace(QChar::ParagraphSeparator, '\n');
	if (old == next)
		return;
	int prefix = 0;
	while (prefix < old.size() && prefix < next.size() && old[prefix] == next[prefix])
		++prefix;
	int suffix = 0;
	while (suffix < old.size() - prefix && suffix < next.size() - prefix &&
		   old[old.size() - 1 - suffix] == next[next.size() - 1 - suffix])
		++suffix;
	auto current = edit->textCursor();
	QTextCursor change(edit->document());
	change.beginEditBlock();
	change.setPosition(prefix);
	change.setPosition(old.size() - suffix, QTextCursor::KeepAnchor);
	change.insertText(next.mid(prefix, next.size() - prefix - suffix));
	change.endEditBlock();
	edit->setTextCursor(current);
}
void Editor::convertTabs(int operation)
{
	replaceEditedText(
		this, editing::convertTabs(document()->toRawText().replace(QChar::ParagraphSeparator, '\n'), operation));
}
void Editor::convertFormulaMarks()
{
	replaceEditedText(this, editing::convertAI(document()->toRawText().replace(QChar::ParagraphSeparator, '\n')));
}
void Editor::insertFormula()
{
	if (isReadOnly())
		return;
	auto c = textCursor();
	auto block = c.block();
	QString selected = c.selectedText();
	c.beginEditBlock();
	if (c.hasSelection() && !selected.contains(QChar::ParagraphSeparator))
	{
		int start = c.selectionStart();
		c.insertText("$" + selected + "$");
		c.setPosition(start + 1 + selected.size());
	}
	else if (block.text().trimmed().isEmpty() || c.atBlockStart())
	{
		bool empty = block.text().trimmed().isEmpty();
		c.movePosition(QTextCursor::StartOfBlock);
		if (empty)
			c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
		int start = c.selectionStart();
		c.insertText(empty ? "$$\n\n$$" : "$$\n\n$$\n\n");
		c.setPosition(start + 3);
	}
	else
	{
		int start = c.position();
		c.insertText("$$");
		c.setPosition(start + 1);
	}
	c.endEditBlock();
	setTextCursor(c);
	setFocus();
	project();
}
void Editor::setZoom(int percent)
{
	percent = qBound(50, percent, 250);
	if (zoom == percent)
		return;
	zoom = percent;
	applyFonts();
	project();
	if (zoomChanged)
		zoomChanged(zoom);
}
void Editor::applyFonts()
{
#ifdef CAM_HARMONY_UI
	auto face = styles.value(appearance::Body).font(ui::deviceFont());
#else
	auto face = styles.value(appearance::Body).font(QFont(ui::defaultFamily(), 12));
#endif
	face.setPointSizeF(appearance::pointSize(styles, appearance::Body) * zoom / 100);
	setFont(face);
	highlight->rehighlight();
	updateTabStops();
}
void Editor::setLineSpacing(double value)
{
	value = qBound(1.0, value, 3.0);
	if (qFuzzyCompare(lineSpacing, value) && qFuzzyCompare(paper->lineScale, value * 1.5))
		return;
	lineSpacing = value;
	paper->lineScale = value * 1.5;
	paper->requestUpdate();
	project();
}
void Editor::wheelEvent(QWheelEvent *e)
{
	if (!(e->modifiers() & Qt::ControlModifier))
	{
		wheelRemainder = 0;
		if (edgeBar && edgeBar->isVisible() && e->angleDelta().y())
		{
			QApplication::sendEvent(edgeBar, e);
			return;
		}
		QPlainTextEdit::wheelEvent(e);
		return;
	}
	wheelRemainder += e->angleDelta().y();
	int steps = wheelRemainder / 120;
	wheelRemainder %= 120;
	setZoom(zoom + steps * 10);
	e->accept();
}
void Editor::schedule()
{
	if (!projecting)
		refresh.start(12);
}
void Editor::pump()
{
	if (!running.isEmpty() || jobs.isEmpty())
		return;
	running = jobs.dequeue();
#ifdef CAM_HARMONY_UI
	harmony::async(this, [key = running] {
		return harmony::render(key.mid(2), key[1] == 'G', key[0] == 'L');
	}, [this](QImage image) { finished(true, std::move(image)); });
#else
	QStringList args{running[1] == 'G' ? "--flow" : "--math"};
	if (running[0] == 'L')
		args << "--light";
	worker.start(QCoreApplication::applicationDirPath() + "/camelliaRender", args);
	if (!running.isEmpty())
	{
		worker.write(running.mid(2).toUtf8());
		worker.closeWriteChannel();
		timeout.start(5000);
	}
#endif
}
void Editor::finished(bool ok, QImage im)
{
	timeout.stop();
	auto key = running;
	running.clear();
#ifndef CAM_HARMONY_UI
	auto bytes = worker.readAllStandardOutput();
	worker.readAllStandardError();
	im = ok ? QImage::fromData(bytes, "PNG") : QImage{};
#endif
	if (ok && !im.isNull())
	{
		im.setDevicePixelRatio(2);
		images.insert(key, new QImage(im), 1 + int(im.sizeInBytes() / 1024));
	}
	else
	{
		if (failed.size() > 128)
			failed.clear();
		failed.insert(key);
	}
	schedule();
	QTimer::singleShot(0, this, &Editor::pump);
}
QImage Editor::fetch(const QString &source)
{
	const QString key = (light ? "L" : "D") + source;
	if (auto *i = images.object(key))
	{
		auto im = *i;
		im.setDevicePixelRatio(200. / zoom);
		return im;
	}
	if (key.size() < 65536 && !failed.contains(key) && key != running && !jobs.contains(key))
		jobs.enqueue(key);
	return {};
}

// Load remote pictures as decoded QImages only. Nothing fetched here is fed
// to a shell, script engine or HTML renderer: only QImageReader touches it.
void Editor::requestRemoteImage(const QString &source)
{
	if (remoteRequested.contains(source))
		return;
	QUrl url(source.trimmed());
	const auto scheme = url.scheme().toLower();
	if (!url.isValid() || (scheme != "http" && scheme != "https"))
		return;
	remoteRequested.insert(source);
	if (!net)
		net = new QNetworkAccessManager(this);
	QNetworkRequest request(url);
	request.setTransferTimeout(15000);
	request.setMaximumRedirectsAllowed(4);
	request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
	auto *reply = net->get(request);
	connect(reply, &QNetworkReply::downloadProgress, this,
			[reply](qint64 got, qint64 total)
			{
				constexpr qint64 limit = 24 * 1024 * 1024;
				if (got > limit || total > limit)
					reply->abort();
			});
	connect(reply, &QNetworkReply::finished, this,
			[this, reply, source]
			{
				reply->deleteLater();
				auto bytes = reply->readAll();
				const auto finalScheme = reply->url().scheme().toLower();
				if (reply->error() != QNetworkReply::NoError || bytes.isEmpty() || bytes.size() > 24 * 1024 * 1024 ||
					(finalScheme != "http" && finalScheme != "https"))
				{
					remoteFailed.insert(source);
					return;
				}
				QBuffer buffer(&bytes);
				if (!buffer.open(QIODevice::ReadOnly))
				{
					remoteFailed.insert(source);
					return;
				}
				QImageReader reader(&buffer);
				auto size = reader.size();
				if (!size.isValid() || qint64(size.width()) * size.height() > 12000000)
				{
					remoteFailed.insert(source);
					return;
				}
				QImage image = reader.read();
				if (image.isNull())
				{
					remoteFailed.insert(source);
					return;
				}
				remoteImages.insert(source, image);
				schedule();
			});
}
// Only derive a poster and a navigation URL. Never execute embedded HTML.
struct VideoPreview
{
    QString target, poster, title;
};
static VideoPreview videoPreview(const QString &source)
{
    static const QRegularExpression tag(R"re(^\s*<(iframe|video)\b([^>]*)>(?:\s*<source\b([^>]*)>)?\s*(?:</\1>)?\s*$)re",QRegularExpression::CaseInsensitiveOption);
    auto m=tag.match(source);
    if(!m.hasMatch()) return {};
    static const QRegularExpression attr(R"re(\s+(src|poster|cover)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))re",QRegularExpression::CaseInsensitiveOption);
    QString target,poster;
    auto matches=attr.globalMatch(m.captured(2)+" "+m.captured(3));
    while(matches.hasNext()){
        auto a=matches.next();
        auto value=(a.captured(2)+a.captured(3)+a.captured(4)).replace("&amp;","&");
        if(value.startsWith("//")) value.prepend("https:");
        if(a.captured(1).compare("src",Qt::CaseInsensitive)==0) target=value;
        else poster=value;
    }
    QUrl url(target);
	if (!url.isValid() || (url.scheme() != "https" && url.scheme() != "http"))
		return {};
	QString title = url.host();
	if (url.host() == "player.bilibili.com")
	{
		QUrlQuery query(url);
		auto id = query.queryItemValue("bvid");
		if (!QRegularExpression("^BV[a-zA-Z0-9]+$").match(id).hasMatch())
			return {};
		target = "https://www.bilibili.com/video/" + id + "/";
		auto page = query.queryItemValue("p").toInt();
		if (page > 1)
			target += "?p=" + QString::number(page);
		title = "Bilibili · " + id;
		if (poster.isEmpty())
			poster = query.queryItemValue("poster", QUrl::FullyDecoded);
		if (poster.isEmpty())
			poster = query.queryItemValue("cover", QUrl::FullyDecoded);
		if (poster.startsWith("//"))
			poster.prepend("https:");
	}
	else if ((url.host() == "www.youtube.com" || url.host() == "www.youtube-nocookie.com") &&
			 url.path().startsWith("/embed/"))
	{
		auto id = url.path().section('/', 2, 2);
		if (!QRegularExpression("^[a-zA-Z0-9_-]+$").match(id).hasMatch())
			return {};
		target = "https://www.youtube.com/watch?v=" + id;
		if (poster.isEmpty())
			poster = "https://img.youtube.com/vi/" + id + "/0.jpg";
		title = "YouTube · " + id;
	}
	return {target, poster, title};
}
void Editor::normalizeVideo(QString &source)
{
	if (source.trimmed().startsWith('<'))
	{
		auto video = videoPreview(source);
		if (!video.target.isEmpty())
		{
			auto label = "▶ " + video.title;
			if (!video.poster.isEmpty() && !video.poster.contains(QRegularExpression("[<>\\r\\n]")))
				label = "![" + label + "](<" + video.poster + ">)";
			source = "[" + label + "](<" + QString::fromLatin1(QUrl(video.target).toEncoded()) + ">)";
		}
	}
}

QString Editor::referenceSuffix(const QString &source) const
{
	QString refs;
	if (!definitions.isEmpty() && source.contains('['))
	{
		auto matches = referencePattern.globalMatch(source);
		QSet<QString> seen;
		while (matches.hasNext())
		{
			auto m = matches.next();
			auto key = refKey(m.captured(2).isEmpty() ? m.captured(1) : m.captured(2));
			auto def = definitions.value(key);
			if (def.isValid() && !seen.contains(key))
			{
				seen.insert(key);
				refs += "\n\n" + def.text();
			}
		}
	}
return refs;
}

void Editor::updateTabStops()
{
	QFontMetricsF metrics(highlight->codeFont(font()), viewport());
	setTabStopDistance(metrics.horizontalAdvance(QStringLiteral("    ")));
}

void Editor::positionButtons(const QHash<int, int> &fences)
{
	QSet<int> visible;
	for (auto run : runButtons)
		run->hide();
	for (auto it = fences.cbegin(); it != fences.cend(); ++it)
	{
		int line = it.key();
		auto b = document()->findBlockByNumber(line);
		auto rect = blockBoundingGeometry(b).translated(contentOffset());
		if (rect.top() < 0 || rect.top() >= viewport()->height())
			continue;
		bool script = scripts.contains(line);
#ifdef CAM_HARMONY_UI
		if (script && !qApp->property("camDesktop").toBool())
			continue;
#endif
		int buttonWidth = script ? 98 : 64;
		int x = viewport()->width() - int(document()->documentMargin()) - buttonWidth;
		if (!script && b.layout()->lineCount() && b.layout()->lineAt(0).naturalTextRect().right() >= x - 4)
			continue;
		visible.insert(line);
		auto &button = copyButtons[line];
		if (!button)
		{
			button = new QToolButton(viewport());
			button->setFont(window()->font());
			button->setObjectName("copyCode");
			button->setFocusPolicy(Qt::NoFocus);
			button->setAccessibleName(uiText("复制代码"));
			button->setText(uiText("复制"));
			button->setToolTip(uiText("复制代码块内容"));
			button->setCursor(Qt::PointingHandCursor);
			button->setStyleSheet(theme::style(R"(
                QToolButton {color:#88abda;background:#303030;border:none;
                    border-radius:5px;padding:0;font-size:12px;}
                QToolButton:hover {background:#383838;}
                QToolButton:pressed {background:#141414;}
            )",
											   light));
			auto reset = new QTimer(button);
			reset->setSingleShot(true);
			connect(reset, &QTimer::timeout, button,
					[button]
					{
						button->setText(uiText("复制"));
					});
			connect(button, &QToolButton::clicked, this,
					[this, line, button, reset]
					{
						if (scripts.contains(line))
						{
							previewScript(line);
							return;
						}
						int end = button->property("endLine").toInt();
						QApplication::clipboard()->setText(codeText(line, end));
						button->setText(uiText("已复制"));
						reset->start(1400);
					});
		}
		button->setProperty("endLine", it.value());
		button->setObjectName(script ? "scriptPreview" : "copyCode");
		if (script || button->text() != uiText("已复制"))
			button->setText(script ? (scriptResults.contains(line) ? uiText("显示源码") : uiText("预览脚本")) : uiText("复制"));
		button->setToolTip(script ? uiText("仅在信任文档时点击，使用独立进程运行此段 JavaScript") : uiText("复制代码块内容"));
		button->setAccessibleName(button->text());
		button->setGeometry(x, qRound(rect.top()), buttonWidth, qBound(18, fontMetrics().height(), 24));
		button->show();
#ifndef CAM_HARMONY_UI
		auto lang =
			b.text().mid(editing::fence.match(b.text()).capturedEnd()).simplified().section(' ', 0, 0).toLower();
		static const QSet<QString> runnable = {"python", "py",		   "c#",  "cs",	  "csharp", "batch",
											   "bat",	 "powershell", "ps1", "bash", "cmd"};
#ifdef Q_OS_LINUX
		if (lang == "bat" || lang == "batch" || lang == "cmd")
			continue;
#endif
		if (!script && editing::fence.match(b.text()).hasMatch() && runnable.contains(lang))
		{
			auto &run = runButtons[line];
			if (!run)
			{
				run = new QToolButton(viewport());
				run->setObjectName("runCode");
				run->setFocusPolicy(Qt::NoFocus);
				run->setText(uiText("运行"));
				run->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
				run->setIcon(style()->standardIcon(QStyle::SP_VistaShield));
				run->setCursor(Qt::PointingHandCursor);
				connect(run, &QToolButton::clicked, this,
						[this, line, run]
						{
							runCode(line, run->property("endLine").toInt(), run->property("language").toString());
						});
			}
			run->setStyleSheet(button->styleSheet());
			run->setProperty("endLine", it.value());
			run->setProperty("language", lang);
			run->setGeometry(button->geometry().translated(-70, 0));
			run->show();
		}
#endif
	}
	for (auto it = runButtons.begin(); it != runButtons.end();)
	{
		if (!it.value()->isHidden())
		{
			++it;
			continue;
		}
		it.value()->deleteLater();
		it = runButtons.erase(it);
	}
	for (auto it = copyButtons.begin(); it != copyButtons.end();)
	{
		if (visible.contains(it.key()))
		{
			++it;
			continue;
		}
		it.value()->hide();
		it.value()->deleteLater();
		it = copyButtons.erase(it);
	}
}

// ATX heading level (1..6), or 0 for any other line.
static int headingLevel(const QString &s)
{
	static const QRegularExpression heading(R"(^ {0,3}(#{1,6})(?:[ \t]+|$))");
	auto m = heading.match(s);
	return m.hasMatch() ? int(m.capturedLength(1)) : 0;
}
// The editable document never contains generated text or replacement characters.
// Only the display geometry and the viewport paint pass see the previews.
void Editor::indexReferences()
{
	definitions.clear();
	static const QRegularExpression definition(R"(^ {0,3}\[([^\]]+)\]:\s*\S+)");
	for (auto row = document()->begin(); row.isValid(); row = row.next())
	{
		if (row.userState() > 0 || row.previous().userState() > 0 || !row.text().contains("]:"))
			continue;
		auto m = definition.match(row.text());
		if (m.hasMatch())
			definitions.tryEmplace(refKey(m.captured(1)), row);
	}
}

QHash<int, int> Editor::listWidths() const
{
	QHash<int, int> digits;
	for (auto row = document()->begin(); row.isValid(); row = row.next())
	{
		if (row.userState() > 0)
			continue;
		auto match = ordered.match(row.text());
		if (!match.hasMatch())
			continue;
		auto level = editing::indent(row.text());
		digits[level] = qMax(digits.value(level), int(match.capturedLength(2)));
	}
	return digits;
}

void Editor::collectFoldedBlocks()
{
	// Collapsed heading sections keep their source blocks but give them no height.
	foldedBlocks.clear();
	for (auto b = document()->begin(); b.isValid(); b = b.next())
	{
		int lvl = headingLevel(b.text());
		if (!lvl || !collapsedHeads.contains(b.blockNumber()))
			continue;
		for (auto t = b.next(); t.isValid(); t = t.next())
		{
			int l2 = headingLevel(t.text());
			if (l2 && l2 <= lvl)
				break;
			foldedBlocks.insert(t.blockNumber());
		}
	}
}

void Editor::placePreview(Preview &p, const QTextBlock &b, const QString &s, int n, int width, QHash<int, int> &extra,
						  QList<QTextEdit::ExtraSelection> &hidden)
{
	int end = b.blockNumber();
	if (!p.image.isNull() && p.image.deviceIndependentSize().width() > width)
		p.image.setDevicePixelRatio(double(p.image.width()) / width);
	p.first = n;
	p.last = end;

	for (int i = n; i <= end; ++i)
		extra.remove(i);
	int height = qCeil(p.rich ? p.rich->size().height() : p.image.deviceIndependentSize().height());
	int free = 0;
	for (auto row = document()->findBlockByNumber(n); row.isValid() && row.blockNumber() <= end; row = row.next())
	{
		free += int(paper->baseHeight(row));
		previews.insert(row.blockNumber(), p);
	}
	{
		// Collapsed blocks can be shorter than the source glyphs. Suppress
		// native text before painting the overlay, including its last row.
		QTextEdit::ExtraSelection mask;
		mask.cursor = QTextCursor(document()->findBlockByNumber(n));
		mask.cursor.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
		mask.format.setForeground(Qt::transparent);
		mask.format.setFontUnderline(false);
		mask.format.setFontStrikeOut(false);
		mask.format.setBackground(Qt::transparent);
		hidden.append(mask);
	}
	if (n == end && headingLevel(s))
		height = free;
	if (gridStart == n)
		height += 34;
	bool simpleList = n == end && !s.contains("![") &&
					  (editing::ordered.match(s).hasMatch() || editing::bullet.match(s).hasMatch() ||
					   appearance::circled.match(s).hasMatch());
	if (simpleList && qAbs(height - free) < fontMetrics().height() / 2)
		height = free;
	if (height > free)
		extra[end] = height - free + 2;
	else if (height + 6 < free)
	{
		// A long HTML table can have many more source lines than
		// visible rows. Retain the text blocks for source navigation.
		int remaining = height + 6;
		for (auto row = document()->findBlockByNumber(n); row.isValid() && row.blockNumber() <= end; row = row.next())
		{
			int h = remaining / (end - row.blockNumber() + 1);
			remaining -= h;
			extra[row.blockNumber()] = h - qRound(paper->baseHeight(row));
		}
	}
}

void Editor::reserveFrameSpace(int first, QHash<int, int> &extra)
{
	// Frame editable Mermaid source, but leave a rendered diagram unboxed.
	frames.removeIf(
		[this](const CodeFrame &f)
		{
			return previews.contains(f.first);
		});
	// Reserve breathing room without inserting blank lines into the source.
	for (const auto &frame : frames)
	{
		auto before = document()->findBlockByNumber(frame.first).previous();
		auto after = document()->findBlockByNumber(frame.last).next();
		if (before.isValid() && (frame.first - 1 >= first - 4 || !extra.contains(frame.first - 1)))
			extra[frame.first - 1] += 8;
		if (after.isValid())
			extra[frame.last] += 8;
	}
}

// Per-pass state never outlives project(). Advancing b consumes the source
// rows of one preview, even when an active selection suppresses its drawing.
struct Editor::ProjectionPass
{
	Editor &editor;
	QTextDocument *doc;
	int first, width, limit, selectionFirst, selectionLast;
	bool selecting;
	QHash<int, int> extra, fences, digits;
	QList<QTextEdit::ExtraSelection> hidden;

	explicit ProjectionPass(Editor &owner, bool changed) : editor(owner), doc(owner.document())
	{
		const auto cursor = editor.textCursor();
		selecting = cursor.hasSelection();
		selectionFirst = doc->findBlock(cursor.selectionStart()).blockNumber();
		selectionLast = doc->findBlock(cursor.selectionEnd()).blockNumber();
#ifdef CAM_HARMONY_UI
		if (editor.property("readingPane").toBool())
			selectionFirst = selectionLast = -1;
#endif
		first = editor.firstVisibleBlock().blockNumber();
		width = qMax(48, editor.viewport()->width() - 2 * int(doc->documentMargin()) - 4);
		limit = first + 2 * editor.viewport()->height() / qMax(1, editor.fontMetrics().height()) + 24;
		digits = editor.listWidths();
		// Keep measured heights on both sides of the viewport while scrolling.
		if (!changed)
			for (auto it = editor.paper->extra.cbegin(); it != editor.paper->extra.cend(); ++it)
				if (it.key() < first - 4 || it.key() > limit)
					extra.insert(it.key(), it.value());
	}

	bool intersectsSelection(int start, int end) const
	{
		return selectionFirst <= end && selectionLast >= start;
	}

	void codeBlock(QTextBlock &b, int n, Preview &p)
	{
		while (b.next().isValid() && editing::indentedCode(b.next()))
			b = b.next();
		int end = b.blockNumber();
		editor.frames.append({n, end});
		fences.insert(n, end + 1);
		if ((intersectsSelection(n, end)) || end < first - 4)
			return;
		p.rich = std::make_shared<QTextDocument>();
		p.rich->setDefaultFont(editor.highlight->codeFont(editor.font()));
		p.rich->setDocumentMargin(0);
		p.rich->setPlainText(editor.codeText(n, end + 1));
		QTextCursor codeCursor(p.rich.get());
		codeCursor.select(QTextCursor::Document);
		QTextCharFormat codeStyle;
		codeStyle.setForeground(editor.palette().text());
		codeCursor.mergeCharFormat(codeStyle);
		p.rich->setTextWidth(width);
	}
	void scriptBlock(QTextBlock &b, int n, QString js, Preview &p)
	{
		auto tail = b;
		while (!js.contains("</script>", Qt::CaseInsensitive) && tail.next().isValid() && js.size() < 65536)
		{
			tail = tail.next();
			js += "\n" + tail.text();
		}
		int stop = js.indexOf("</script>", 0, Qt::CaseInsensitive);
		if (stop < 0 || js.size() > 65536)
			return;
		b = tail;
		int end = b.blockNumber();
		if (end < first - 4)
			return;
		editor.scripts[n] = js.left(stop);
		fences.insert(n, end);
		if (!editor.scriptResults.contains(n) || selecting)
			return;
		auto markup = editor.scriptResults.value(n);
		p = editor.paragraph(markup, width);
	}
	bool fencedBlock(QTextBlock &b, int n, const QString &s, const QRegularExpressionMatch &m, Preview &p)
	{
		bool diagram = m.hasMatch();
		auto mark = diagram ? m.captured(1) : QString("$$");
		QString body;
		int depth = editing::depth(s);
		auto tail = b.next();
		for (; tail.isValid(); tail = tail.next())
		{
			auto line = editing::unquote(tail.text(), depth).trimmed();
			if (line == mark || (diagram && line.size() > mark.size() && line == QString(line.size(), mark[0])))
				break;
			if (body.size() < 65536)
				body += editing::unquote(tail.text(), depth) + "\n";
		}
		if (diagram)
		{
			const int stop = tail.isValid() ? tail.blockNumber() : doc->blockCount();
			if (depth && !(intersectsSelection(n, stop)))
			{
				for (auto row = b; row.isValid() && row.blockNumber() <= stop; row = row.next())
				{
					int length = row.text().size() - editing::unquote(row.text(), depth).size();
					if (length <= 0)
						continue;
					QTextEdit::ExtraSelection mask;
					mask.cursor = QTextCursor(row);
					mask.cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, length);
					mask.format.setForeground(Qt::transparent);
					hidden.append(mask);
				}
			}
			if (n >= first)
				fences.insert(n, stop);
			const int last = tail.isValid() ? stop : stop - 1;
			if (last >= first)
				editor.frames.append({n, last});
		}
		if (!tail.isValid())
			return false;
		b = tail;
		int end = b.blockNumber();
		if ((diagram && m.captured(2) != "mermaid") || body.trimmed().isEmpty() || end < first - 4 ||
			intersectsSelection(n, end))
			return true;
		p.image = editor.fetch((diagram ? "G" : "M") + body.trimmed());

		return true;
	}
	void scan()
	{
		static const QRegularExpression start(R"(^[ \t]*(?:>[ \t]*)*(\x60{3,}|~{3,})\s*(\S*).*$)");
		for (auto b = doc->begin(); b.isValid() && b.blockNumber() <= limit; b = b.next())
		{
			int n = b.blockNumber();
			auto s = b.text();
			if (editor.foldedBlocks.contains(n))
			{
				extra[n] = -qRound(editor.paper->baseHeight(b));
				QTextEdit::ExtraSelection mask;
				mask.cursor = QTextCursor(b);
				mask.cursor.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
				mask.format.setForeground(Qt::transparent);
				hidden.append(mask);
				continue;
			}
			// Only the first separator is paragraph spacing. Preserve further blank lines
			// even outside the selection. Fence and math interiors are skipped below.
			if (s.trimmed().isEmpty())
			{
				if (b.next().isValid())
				{
					const bool initial = b.previous().isValid() && !b.previous().text().trimmed().isEmpty();
					if (!initial)
						continue;
					extra[n] = -qCeil(editor.paper->baseHeight(b));
				}
				continue;
			}
			auto m = start.match(s);
			QString displayBody;
			auto displayEnd = s.trimmed().startsWith("\\[") ? texmarks::display(b, &displayBody) : QTextBlock();
			Preview p;
			int end = n;
			static const QRegularExpression separator(R"(^(?=.*\|)\s*\|?\s*:?-+:?\s*(\|\s*:?-+:?\s*)*\|?\s*$)");
			static const QRegularExpression scriptOpen(R"(^\s*<script\s*>)", QRegularExpression::CaseInsensitiveOption);
			auto script = scriptOpen.match(s);
			auto htmlEnd = s.contains('<') ? mdhtml::blockEnd(b) : QTextBlock();
			if (editing::indentedCode(b))
				codeBlock(b, n, p);
			else if (script.hasMatch())
				scriptBlock(b, n, s.mid(script.capturedEnd()), p);
			else if (htmlEnd.isValid() && htmlEnd != b)
			{
				QString block = s;
				while (b != htmlEnd)
				{
					b = b.next();
					block += "\n" + b.text();
				}
				end = b.blockNumber();
				if (end < first - 4 || (intersectsSelection(n, end)))
					continue;
				p = editor.paragraph(block, width);
			}
			else if (s.contains('|') && b.next().isValid() && separator.match(b.next().text()).hasMatch())
			{
				QString table = s;
				while (b.next().isValid() && b.next().text().contains('|'))
				{
					b = b.next();
					if (table.size() < 8192)
						table += "\n" + b.text();
				}
				end = b.blockNumber();
				if (end < first - 4 || table.size() >= 8192 || (selecting && intersectsSelection(n, end)))
					continue;
				p = editor.paragraph(table, width);
			}
			else if (displayEnd.isValid())
			{
				b = displayEnd;
				end = b.blockNumber();
				if (displayBody.isEmpty() || end < first - 4 || (intersectsSelection(n, end)))
					continue;
				p.image = editor.fetch("M" + displayBody);
			}
			else if (m.hasMatch() || s.trimmed() == "$$")
			{
				if (!fencedBlock(b, n, s, m, p))
					break;
			}
			else
			{
				if (n < first - 4 || (intersectsSelection(n, n)))
					continue;
				// Keep hard-break syntax in the source only, not in rich text.
				if (b.next().isValid() && manualBreak(s))
				{
					if (s.endsWith('\\'))
						s.chop(1);
					else
						while (s.endsWith(' '))
							s.chop(1);
				}
				p = editor.paragraph(s, width, sequenceNumber(b), digits.value(editing::indent(s)));
			}
			if (p.rich || !p.image.isNull())
				editor.placePreview(p, b, s, n, width, extra, hidden);
		}
	}
};

void Editor::project()
{
	if (projecting)
		return;
	projecting = true;
	const bool changed = dirtyProjection;
	dirtyProjection = false;
	refresh.stop();
	jobs.clear();
	previews.clear();
	scripts.clear();
	paper->indentWidth = firstIndent ? 2 * QFontMetricsF(font()).horizontalAdvance(QChar(0x4e00)) : 0;
	activeMath();
	indexReferences();
	if (highlight->sourceMode)
	{
		frames.clear();
		if (boxMode)
			showBox();
		else
			setExtraSelections({});
		positionButtons({});
		paper->extra.clear();
		paper->requestUpdate();
		updateScroll();
		projecting = false;
		viewport()->update();
		return;
	}
	frames.clear();
	collectFoldedBlocks();
	ProjectionPass pass(*this, changed);
	pass.scan();
	reserveFrameSpace(pass.first, pass.extra);
	if (!cam::equalEntries(pass.extra, paper->extra))
	{
		paper->extra = std::move(pass.extra);
		paper->requestUpdate();
	}
	updateScroll();
	setExtraSelections(pass.hidden);
	positionButtons(pass.fences);
	positionCell();
	projecting = false;
	viewport()->update();
	pump();
}
void Editor::changeEvent(QEvent *e)
{
	QPlainTextEdit::changeEvent(e);
	if (e->type() == QEvent::DevicePixelRatioChange || e->type() == QEvent::FontChange)
	{
		updateTabStops();
		schedule();
	}
}
void Editor::resizeEvent(QResizeEvent *event)
{
	dirtyProjection = true;
	QPlainTextEdit::resizeEvent(event);
	schedule();
}
void Editor::drawFrames(QPainter &painter)
{
	painter.save();
	painter.setRenderHint(QPainter::Antialiasing);
	const auto first = firstVisibleBlock();
	const int visibleEnd = first.blockNumber() + viewport()->height() / qMax(1, fontMetrics().height()) + 32;
	const qreal inset = document()->documentMargin() - 12;
	for (auto range : frames)
	{
		if (range.last < first.blockNumber() || range.first > visibleEnd)
			continue;
		auto begin = document()->findBlockByNumber(range.first);
		auto end = document()->findBlockByNumber(range.last);
		if (!begin.isValid() || !end.isValid())
			continue;
		// Clip long fences without forcing layout of every offscreen line.
		qreal top = range.first < first.blockNumber()
						? -12
						: blockBoundingGeometry(begin).translated(contentOffset()).top() - 4;
		qreal bottom = viewport()->height() + 12;
		if (range.last <= visibleEnd)
		{
			bottom = blockBoundingGeometry(end).translated(contentOffset()).bottom() + 4;
			bottom -= paper->extra.value(range.last);
			if (!end.next().isValid())
				bottom -= document()->documentMargin();
		}
		qreal gutter = editing::depth(begin.text()) * fontMetrics().horizontalAdvance(" >");
		QRectF box(inset + gutter, top, viewport()->width() - 2 * inset - gutter, bottom - top);
		if (!box.intersects(viewport()->rect()))
			continue;
		// The native edit control has already painted selection, caret and glyphs.
		// Lift the black paper to panel gray, preserving bright glyphs and selection.
		painter.setCompositionMode(light ? QPainter::CompositionMode_Multiply : QPainter::CompositionMode_Lighten);
		painter.setPen(Qt::NoPen);
		painter.setBrush(theme::ink(QColor("#141414"), light));
		painter.drawRoundedRect(box, 6, 6);
		painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
		painter.setBrush(Qt::NoBrush);
		auto border = styles.value(appearance::Inline).color;
		if (!border.isValid())
			border = theme::ink(QColor(appearance::specs[appearance::Inline].color), light);
		painter.setPen(QPen(border, 1));
		painter.drawRoundedRect(box, 6, 6);
	}
	painter.restore();
}
void Editor::drawBreak(QPainter &painter, const QTextBlock &b, QPointF origin)
{
	if (!b.next().isValid() || !b.layout()->preeditAreaText().isEmpty())
		return;
	const auto text = b.text();
	const auto next = b.next();
	const bool inCode = b.previous().userState() > 0 || b.userState() > 0;
	// A blank separator belongs to the preceding paragraph. There is no
	// separate symbol for its second newline, even when its source is selected.
	if (!highlight->sourceMode && !inCode && text.trimmed().isEmpty())
		return;
	const bool paragraph = b.userState() <= 0 && next.next().isValid() && next.text().trimmed().isEmpty();
	const bool manual = !paragraph && !inCode && manualBreak(text);
	const auto it = previews.constFind(b.blockNumber());
	auto layout = b.layout();
	if (it != previews.cend())
	{
		// A rendered table, formula or diagram has no visible source lines.
		if (it->first != it->last || !it->rich)
			return;
		auto last = it->rich->lastBlock();
		layout = last.layout();
		origin += QPointF(document()->documentMargin(), 0) + layout->position();
	}
	if (!layout || layout->lineCount() == 0)
		return;
	const auto line = layout->lineAt(layout->lineCount() - 1);
	painter.save();
	painter.setPen(light ? QColor("#537598") : QColor("#839cb8"));
	QFont face("Segoe UI");
	int size = qBound(11, qRound(fontMetrics().height() * .73), 22);
	face.setPixelSize(size);
	painter.setFont(face);
	const auto rect = line.naturalTextRect().translated(origin);
	qreal right = rect.right();
	if (manual && text.endsWith("  ") && layout == b.layout())
	{
		int end = text.size();
		while (end > 0 && text[end - 1] == ' ')
			--end;
		if (end >= line.textStart())
			right = origin.x() + line.cursorToX(end);
	}
	const qreal x = qMin(right + 3, viewport()->width() - size - 1.);
	const qreal y = rect.height() > fontMetrics().height() * 1.6 ? rect.bottom() - size * .6 : rect.center().y();
	if (paragraph || manual)
	{
		painter.setRenderHint(QPainter::Antialiasing);
		painter.translate(x, y);
		painter.scale(size / 16., size / 16.);
		painter.setPen(QPen(painter.pen().color(), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		if (paragraph || text.endsWith("  "))
		{
			drawing::polyline(painter, {{13, -5}, {13, 2}, {2, 2}, {5, -1}});
			painter.drawLine(2, 2, 5, 5);
		}
		else
		{
			drawing::polyline(painter, {{6, -6}, {6, 6}, {2, 2}});
			painter.drawLine(6, 6, 10, 2);
		}
	}
	else
	{
		painter.drawText(QRectF(x, y - size, size, 2 * size), Qt::AlignVCenter | Qt::AlignLeft, "¶");
	}
	painter.restore();
}
void Editor::drawCollapse(QPainter &g)
{
	if (highlight->sourceMode)
		return;
	g.save();
	g.setRenderHint(QPainter::Antialiasing);
	g.setPen(Qt::NoPen);
	g.setBrush(theme::ink(QColor("#9a9a9a"), light));
	for (auto b = firstVisibleBlock(); b.isValid(); b = b.next())
	{
		int lvl = headingLevel(b.text());
		if (!lvl || foldedBlocks.contains(b.blockNumber()))
			continue;
		auto box = blockBoundingGeometry(b).translated(contentOffset());
		if (box.top() > viewport()->height())
			break;
		bool closed = collapsedHeads.contains(b.blockNumber());
		qreal mid = box.top() + qMin<qreal>(22, box.height() / 2);
		qreal x = qMax(2., document()->documentMargin() - 17);
		QPolygonF tri;
		if (closed)
			tri << QPointF(x, mid - 4) << QPointF(x + 8, mid) << QPointF(x, mid + 4);
		else
			tri << QPointF(x, mid - 4) << QPointF(x + 8, mid - 4) << QPointF(x + 4, mid + 4);
		g.drawPolygon(tri);
	}
	g.restore();
}
void Editor::drawQuotes(QPainter &g)
{
	if (highlight->sourceMode)
		return;
	g.save();
	g.setPen(Qt::NoPen);
	g.setBrush(theme::ink(QColor("#5aa4ae"), light));
	for (auto b = firstVisibleBlock(); b.isValid(); b = b.next())
	{
		auto box = blockBoundingGeometry(b).translated(contentOffset());
		if (box.top() >= viewport()->height())
			break;
		if (foldedBlocks.contains(b.blockNumber()))
			continue;
		if ((b.previous().userState() > 0 && !previews.contains(b.blockNumber())) ||
			!quote.match(b.text()).hasMatch() ||
			(!previews.contains(b.blockNumber()) && b.userState() <= 0 && b.previous().userState() <= 0))
			continue;
		auto it = previews.constFind(b.blockNumber());
		if (it != previews.cend() && !it->image.isNull())
			continue;
		if (!b.next().isValid())
			box.setBottom(box.bottom() - document()->documentMargin());
		int top = qRound(box.top()), bottom = qRound(box.bottom());
		for (int i = 0; i < editing::depth(b.text()); ++i)
			g.drawRect(qRound(document()->documentMargin()) - 6 +
						   i * qMax(8, fontMetrics().horizontalAdvance(QChar(0x2002))),
					   top, 3, bottom - top);
	}
	g.restore();
}
static void codeBox(QPainter &g, const QTextBlock &b, int start, int length, QColor ink, QPointF origin)
{
	auto layout = b.layout();
	g.save();
	g.setRenderHint(QPainter::Antialiasing);
	g.setPen(QPen(ink, 1));
	g.setBrush(Qt::NoBrush);
	for (int i = 0; i < layout->lineCount(); ++i)
	{
		auto line = layout->lineAt(i);
		int a = qMax(start, line.textStart()), z = qMin(start + length, line.textStart() + line.textLength());
		if (z <= a)
			continue;
		auto x = line.cursorToX(a), y = line.cursorToX(z);
		// Keep the border clear of the glyphs with a small vertical pad.
		constexpr qreal pad = 2.5;
		QRectF rect(origin + QPointF(qMin(x, y) - 1, line.y() + .5 - pad),
					QSizeF(qAbs(y - x) + 2, line.height() - 1 + 2 * pad));
		g.drawRoundedRect(rect, 3, 3);
	}
	g.restore();
}
void Editor::paintEvent(QPaintEvent *event)
{
	// A queued repaint can precede the debounce timer. Never paint a frame
	// with stale block numbers or the whole document exposed as source.
	if ((dirtyProjection || refresh.isActive()) && !handlingIme && !projecting)
		project();
	QPlainTextEdit::paintEvent(event);
	QPainter g(viewport());
	QSet<int> painted;
	auto c = textCursor();
	for (auto b = firstVisibleBlock(); b.isValid(); b = b.next())
	{
		auto r = blockBoundingGeometry(b).translated(contentOffset());
		if (r.top() > viewport()->height())
			break;
		if (foldedBlocks.contains(b.blockNumber()))
			continue;
		auto it = previews.constFind(b.blockNumber());
		if (it == previews.cend())
		{
			paintInline(g, b, r.topLeft());
			for (const auto &run : b.layout()->formats())
				if (run.format.boolProperty(QTextFormat::UserProperty))
					codeBox(g, b, run.start, run.length, run.format.foreground().color(), r.topLeft());
			continue;
		}
		if (painted.contains(it->first))
			continue;
		auto begin = document()->findBlockByNumber(it->first);
		auto end = document()->findBlockByNumber(it->last);
		if (!begin.isValid() || !end.isValid() ||
			(c.hasSelection() && c.selectionStart() < end.position() + end.length() &&
			 c.selectionEnd() >= begin.position()))
			continue;
		painted.insert(it->first);
		auto top = blockBoundingGeometry(begin).translated(contentOffset()).top();
		if (firstVisibleBlock().blockNumber() >= it->first && firstVisibleBlock().blockNumber() <= it->last)
			top -= scrollInset;
		auto bottom = blockBoundingGeometry(end).translated(contentOffset()).bottom();

		g.save();
		g.setClipRect(QRectF(0, top, viewport()->width(), bottom - top), Qt::IntersectClip);
		if (backdrop && !backdrop->image.isNull())
			backdrop->paint(g, viewport(), 3);
		else
			g.fillRect(viewport()->rect(), palette().base());
		g.setRenderHint(QPainter::SmoothPixmapTransform);
		if (it->rich)
		{
			if (auto table = richTable(it->rich.get()))
			{
				auto r = cellRect(table, 0, 0).translated(document()->documentMargin(), top);
				r.setLeft(document()->documentMargin());
				r.setWidth(it->rich->documentLayout()->frameBoundingRect(table).width());
				g.save();
				g.setClipRect(r, Qt::IntersectClip);
				if (backdrop && !backdrop->image.isNull())
				{
					backdrop->prepare(window()->size(), 4);
					g.drawImage(-viewport()->mapTo(window(), QPoint()), backdrop->frost);
				}
				g.fillRect(r, light ? QColor(255, 255, 255, 50) : QColor(128, 128, 128, 38));
				g.restore();
			}
			g.translate(document()->documentMargin(), top);
			it->rich->drawContents(&g);
			// The inline-code border pads above the first line. Widen the clip a
			// little so that top border is not cut off at the block edge.
			g.save();
			g.setClipRect(QRectF(-document()->documentMargin(), -4, viewport()->width(), bottom - top + 4),
						  Qt::ReplaceClip);
			for (auto block = it->rich->begin(); block.isValid(); block = block.next())
			{
				for (auto fragment = block.begin(); !fragment.atEnd(); ++fragment)
				{
					auto f = fragment.fragment();
					auto fmt = f.charFormat();
					if (fmt.anchorHref() == "camellia:inline")
						codeBox(g, block, f.position() - block.position(), f.length(), fmt.foreground().color(),
								it->rich->documentLayout()->blockBoundingRect(block).topLeft());
				}
			}
			g.restore();
		}
		else
		{
			auto size = it->image.deviceIndependentSize();
			double x = qMax(10., (viewport()->width() - size.width()) / 2.);
			g.drawImage(QPointF(x, top), it->image);
		}
		g.restore();
	}
	g.save();
	g.setPen(theme::ink(QColor("#383838"), light));
	if (pixelPosition() == 0)
	{
		g.drawLine(0, 0, viewport()->width(), 0);
		int m = int(document()->documentMargin());
		g.setPen(theme::ink(QColor("#797979"), light));
		for (int x : {m, viewport()->width() - m})
		{
			g.drawLine(x, 6, x, m);
			g.drawLine(x, m, x + (x == m ? -16 : 16), m);
		}
		g.setPen(theme::ink(QColor("#383838"), light));
	}

	if (!edgeBar || edgeBar->value() == edgeBar->maximum())
	{
		int y = viewport()->height() - 1;
		g.drawLine(0, y, viewport()->width(), y);
		g.setPen(theme::ink(QColor("#797979"), light));
		int m = int(document()->documentMargin());
		for (int x : {m, viewport()->width() - m})
		{
			g.drawLine(x, y - m, x, y - 6);
			g.drawLine(x, y - m, x + (x == m ? -16 : 16), y - m);
		}
	}
	g.restore();
	drawFrames(g);
	drawQuotes(g);
	drawCollapse(g);
	if (boxMode)
		paintBox(g);
	if (showBreaks)
	{
		for (auto b = firstVisibleBlock(); b.isValid(); b = b.next())
		{
			const auto origin = blockBoundingGeometry(b).translated(contentOffset()).topLeft();
			if (origin.y() > viewport()->height())
				break;
			if (foldedBlocks.contains(b.blockNumber()))
				continue;
			drawBreak(g, b, origin - QPointF(0, b == firstVisibleBlock() ? scrollInset : 0));
		}
	}
}
void Editor::selectVisualLine(int y)
{
	auto c = cursorForPosition(QPoint(int(document()->documentMargin()), y));
	auto b = c.block();
	auto layout = b.layout();
	auto dy = y - blockBoundingGeometry(b).translated(contentOffset()).top();
	auto preview = previews.value(b.blockNumber());
	bool rich = preview.rich && preview.first == preview.last && preview.rich->blockCount() == 1;
	if (rich)
	{
		layout = preview.rich->begin().layout();
		dy -= layout->position().y();
		if (b == firstVisibleBlock())
			dy += scrollInset;
	}
	if (!layout->lineCount())
		return;
	int index = 0;
	while (index + 1 < layout->lineCount() && layout->lineAt(index + 1).y() <= dy)
		++index;
	auto visual = layout->lineAt(index);
	int start = visual.textStart(), end = start + visual.textLength();
	auto raw = b.text();
	if (rich)
	{
		// Map display line boundaries through hidden Markdown delimiters.
		auto text = preview.rich->begin().text();
		auto offset = [&](int boundary)
		{
			int at = 0;
			for (int i = 0; i < boundary && i < text.size(); ++i)
			{
				auto ch = text[i];
				if (ch == QChar::ObjectReplacementCharacter)
				{
					auto close = raw.indexOf(")", at);
					if (close >= 0)
						at = close + 1;
					continue;
				}
				if (ch.isSpace())
					ch = ' ';
				if (ch == QChar(0x2022) && at < raw.size())
				{
					++at;
					continue;
				}
				int pos = raw.indexOf(ch, at);
				if (pos >= 0)
					at = pos + 1;
			}
			return at;
		};
		start = offset(start);
		end = offset(end);
	}
	if (index + 1 == layout->lineCount())
		end = raw.size() + int(b.next().isValid());
	c.setPosition(b.position() + start);
	c.setPosition(b.position() + end, QTextCursor::KeepAnchor);
	setTextCursor(c);
}
void Editor::openLink(const QString &href)
{
	if (href.startsWith('#'))
	{
		auto key = QUrl::fromPercentEncoding(href.mid(1).toUtf8()).trimmed().toCaseFolded();
		for (auto b = document()->begin(); b.isValid(); b = b.next())
		{
			int level = headingLevel(b.text());
			if (!level || b.userState() > 0)
				continue;
			auto title = b.text().mid(level).trimmed().remove(QRegularExpression(R"(\s+#+$)")).toCaseFolded();
			if (title == key || title.simplified().replace(' ', '-') == key)
			{
				jumpTo(b);
				break;
			}
		}
		return;
	}
	if (!href.isEmpty())
	{
		QUrl url(href);
		if (url.scheme().isEmpty())
		{
			auto local = QDir(base).absoluteFilePath(QUrl::fromPercentEncoding(href.section('#', 0, 0).toUtf8()));
			url = QFileInfo::exists(local) ? QUrl::fromLocalFile(local) : QUrl("https://" + href);
		}
		if (url.isLocalFile() &&
			QStringList{"md", "markdown", "mdx", "mkd", "mdown"}.contains(
				QFileInfo(url.toLocalFile()).suffix().toLower()) &&
			openMarkdown)
			openMarkdown(url.toLocalFile());
		else if (url.scheme() == "http" || url.scheme() == "https" || url.scheme() == "mailto" ||
				 (url.isLocalFile() && QImageReader::imageFormat(url.toLocalFile()).size()))
			QDesktopServices::openUrl(url);
		return;
	}
}
void Editor::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::AltModifier))
	{
		startBox(event);
		return;
	}
	if (event->button() == Qt::LeftButton && event->position().x() < document()->documentMargin() - 2 &&
		!highlight->sourceMode && !(event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)))
	{
		for (auto b = firstVisibleBlock(); b.isValid(); b = b.next())
		{
			auto box = blockBoundingGeometry(b).translated(contentOffset());
			if (box.top() > event->position().y() + 10)
				break;
			int n = b.blockNumber();
			if (foldedBlocks.contains(n) || !headingLevel(b.text()))
				continue;
			QPointF center(document()->documentMargin() - 13, box.top() + qMin<qreal>(22, box.height() / 2));
			if (!QRectF(center - QPointF(9, 10), QSizeF(18, 20)).contains(event->position()))
				continue;
			if (collapsedHeads.contains(n))
				collapsedHeads.remove(n);
			else
				collapsedHeads.insert(n);
			project();
			event->accept();
			return;
		}
	}
	if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ControlModifier))
	{
		const auto href = linkAt(event->pos());
		if (!href.isEmpty())
		{
			event->accept();
			openLink(href);
			return;
		}
	}
	if (!isReadOnly() && event->button() == Qt::LeftButton)
	{
		auto end = document()->lastBlock();
		auto p = previews.value(end.blockNumber());
		if (p.rich && richTable(p.rich.get()) &&
			event->position().y() >=
				blockBoundingGeometry(end).translated(contentOffset()).bottom() - document()->documentMargin())
		{
			closeCell();
			QTextCursor tail(end);
			tail.movePosition(QTextCursor::End);
			tail.insertBlock();
			setTextCursor(tail);
			return;
		}
	}
	if (event->button() == Qt::LeftButton && highlight->active.isValid())
	{
		for (const auto &box : highlight->equations)
		{
			if (!highlight->active.text().mid(box.start, box.length).startsWith("!["))
				continue;
			auto line = highlight->active.layout()->lineForTextPosition(box.start);
			if (!line.isValid())
				continue;
			auto size = box.image.deviceIndependentSize();
			auto origin = blockBoundingGeometry(highlight->active).translated(contentOffset()).topLeft();
			if (QRectF(origin + QPointF(line.cursorToX(box.start), line.y() + (line.height() - size.height()) * .5),
					   size)
					.contains(event->position()))
			{
				QTextCursor at(highlight->active);
				at.setPosition(at.position() + box.start + 1);
				setTextCursor(at);
				project();
				event->accept();
				return;
			}
		}
	}
	auto clicked = cursorForPosition(event->pos());
	cancelBox();
	if (event->button() == Qt::LeftButton && event->position().x() < document()->documentMargin() - 6)
	{
		selectVisualLine(event->pos().y());
		event->accept();
		return;
	}
	if (event->button() == Qt::LeftButton)
	{
		closeCell();
		auto hit = cursorForPosition(event->pos());
		auto it = previews.constFind(hit.blockNumber());
		if (!isReadOnly() && it != previews.cend() && it->rich && event->modifiers() == Qt::NoModifier)
		{
			auto first = document()->findBlockByNumber(it->first);
			if (auto table = richTable(it->rich.get()); table && first.text().contains('|') && it->last > it->first)
			{
				auto local =
					event->position() - QPointF(document()->documentMargin(),
												blockBoundingGeometry(first).translated(contentOffset()).top());
				auto tc = table->cellAt(it->rich->documentLayout()->hitTest(local, Qt::FuzzyHit));
				if (tc.isValid())
				{
					openCell(it->first, tc.row(), tc.column());
					return;
				}
			}
		}
		if (!isReadOnly() && !highlight->sourceMode && it != previews.cend() && it->rich && it->first == it->last &&
			event->modifiers() == Qt::NoModifier)
		{
			auto block = hit.block();
			auto marker = editing::task.match(block.text());
			auto top = blockBoundingGeometry(block).translated(contentOffset()).top();
			// A rendered equation and its TeX source rarely have the same
			// width. Test the rich layout before the plain-text cursor lookup.
			QPointF local = event->position() - QPointF(document()->documentMargin(), top);
			int offset = it->rich->documentLayout()->hitTest(local, Qt::ExactHit);
			if (offset >= 0 && offset < it->rich->characterCount() - 1)
			{
				QTextCursor rich(it->rich.get());
				rich.setPosition(offset);
				rich.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
				auto id = rich.charFormat().toImageFormat().name();
				if (id.startsWith("math:"))
				{
					int at = id.section(':', 1, 1).toInt();
					if (at >= 0 && at < block.length())
					{
						QTextCursor inside(block);
						inside.setPosition(block.position() + at);
						setTextCursor(inside);
						project();
						event->accept();
						return;
					}
				}
			}
			QRectF box(document()->documentMargin() - 2, top, 19, it->rich->size().height());
			if (marker.hasMatch() && box.contains(event->position()) && textCursor().block() != block)
			{
				QTextCursor edit(block);
				edit.setPosition(block.position() + marker.capturedStart(1));
				edit.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
				edit.beginEditBlock();
				edit.insertText(marker.captured(1) == " " ? "x" : " ");
				edit.endEditBlock();
				project();
				event->accept();
				return;
			}
		}
		if (it != previews.cend() && it->first != it->last && !it->rich)
		{
			auto b = document()->findBlockByNumber(it->first + 1);
			if (b.isValid() && !(event->modifiers() & Qt::ShiftModifier))
			{
				setTextCursor(QTextCursor(b));
				project();
				return;
			}
		}
	}
	QPlainTextEdit::mousePressEvent(event);
	schedule();
}

void Editor::previewScript(int line)
{
	if (scriptResults.remove(line))
	{
		project();
		return;
	}
	if (property("previewBusy").toBool() || findChild<QProcess *>("scriptWorker"))
		return;
	auto script = scripts.value(line);
	if (script.isEmpty())
		return;
	auto revision = document()->revision();
	auto report = [this, line, revision](const QByteArray &result)
	{
		setProperty("previewBusy", false);
		if (document()->revision() != revision || !scripts.contains(line))
			return;
		if (!result.isEmpty() && result.size() <= 65536)
		{
			// Sanitize once before parsing markup. No local resources from scripts.
			auto safe = mdhtml::fragment(QString::fromUtf8(result),
										 [](QString)
										 {
											 return QString();
										 });
			scriptResults[line] = safe;
		}
		else
			scriptResults[line] = uiText("<p>预览失败，脚本超时、没有输出或使用了不支持的接口。</p>");
		project();
	};
	setProperty("previewBusy", true);
#ifdef CAM_OHOS
	harmony::async(this, [input = script.toUtf8()] { return harmony::previewScript(input); }, report);
#else
	auto process = new QProcess(this);
	process->setObjectName("scriptWorker");
	connect(process, &QProcess::finished, this,
			[report, process](int code, QProcess::ExitStatus status)
			{
				process->deleteLater();
				report(!code && status == QProcess::NormalExit ? process->readAllStandardOutput() : QByteArray{});
			});
	connect(process, &QProcess::errorOccurred, this,
			[report, process](auto e)
			{
				if (e == QProcess::FailedToStart)
				{
					process->deleteLater();
					report({});
				}
			});
	QTimer::singleShot(2500, process,
					   [process]
					   {
						   if (process->state() != QProcess::NotRunning)
							   process->kill();
					   });
	process->start(QCoreApplication::applicationDirPath() + "/camelliaScript", QStringList{});
	process->write(script.toUtf8());
	process->closeWriteChannel();
#endif
}

QString Editor::linkAt(QPoint pos) const
{
	auto c = cursorForPosition(pos);
    auto text=c.block().text();
    auto p = previews.value(c.blockNumber());
    auto video=videoPreview(text);
    if(!video.target.isEmpty()) return video.target;
    // In source and inline-image mode the inner image occupies the clickable
    // text range. Resolve its enclosing link before the plain image fallback.
    static const QRegularExpression linkedImage(R"re(\[!\[[^\]]*\]\((?:[^()]|\([^()]*\))*\)\]\(\s*(?:<([^>]+)>|((?:[^\s()]|\([^()]*\))+))(?:\s+["'][^"']*["'])?\s*\))re");
    auto images=linkedImage.globalMatch(text);
    while(images.hasNext()){
        auto match=images.next();
        if(c.positionInBlock()>=match.capturedStart() && c.positionInBlock()<=match.capturedEnd())
            return match.captured(1)+match.captured(2);
    }
	if (p.rich)
	{
		auto origin = blockBoundingGeometry(document()->findBlockByNumber(p.first)).translated(contentOffset()).top();
		auto href = p.rich->documentLayout()->anchorAt(QPointF(pos) -
													   QPointF(document()->documentMargin(), origin - scrollInset));
		if (!href.isEmpty() && href != "camellia:inline")
			return href;
	}
	auto def = referenceAt(c);
	if (def.isValid())
	{
		static const QRegularExpression target(R"(^ {0,3}\[[^\]]+\]:\s*(?:<([^>]+)>|(\S+)))");
		auto m = target.match(def.text());
		if (m.hasMatch())
			return m.captured(1) + m.captured(2);
	}
	static const QRegularExpression link(R"(!?\[[^\]]*\]\((?:<([^>]+)>|([^)]+))\))");
	auto matches = link.globalMatch(c.block().text());
	while (matches.hasNext())
	{
		auto m = matches.next();
		if (c.positionInBlock() >= m.capturedStart() && c.positionInBlock() <= m.capturedEnd())
			return m.captured(1).isEmpty() ? m.captured(2).remove(QRegularExpression(R"re(\s+["'].*["']\s*$)re"))
										   : m.captured(1);
	}
	return {};
}
