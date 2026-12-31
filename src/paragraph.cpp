module;
#include <QtWidgets/QtWidgets>
#include <md4c.h>
module cam.ui;
import cam.markdown;

QTextTable *richTable(QTextDocument *);

namespace
{
	// Link labels written by URL tools often keep %20/%E4.. escapes. Decode
	// them only for display; the stored href stays untouched.
	static QString linkLabel(const QString &value)
	{
		if (!value.contains('%'))
			return value;
		const QByteArray raw = value.toUtf8();
		const QByteArray decoded = QByteArray::fromPercentEncoding(raw);
		if (decoded == raw)
			return value;
		const QString text = QString::fromUtf8(decoded);
		return text.isEmpty() ? value : text;
	}
	void expandEmptyLinks(QString &source)
	{
		// MD4C emits link start/end with no text for [](...). Rewrite the
		// destination into the label so the target stays visible as a link.
		if (source.contains("[]("))
		{
			int ticks = 0;
			for (int i = 0; i < source.size(); ++i)
			{
				if (source[i] == '\\')
				{
					++i;
					continue;
				}
				if (source[i] == '\x60')
				{
					int run = 1;
					while (i + run < source.size() && source[i + run] == '\x60')
						++run;
					if (!ticks || ticks == run)
						ticks = ticks ? 0 : run;
					i += run - 1;
					continue;
				}
				if (ticks || (i > 0 && source[i - 1] == '!') || QStringView(source).mid(i, 3) != u"[](")
					continue;
				int depth = 0, j = i + 3;
				for (; j < source.size(); ++j)
				{
					if (source[j] == '\\')
					{
						++j;
						continue;
					}
					if (source[j] == '(')
						++depth;
					else if (source[j] == ')')
					{
						if (!depth)
							break;
						--depth;
					}
				}
				if (j >= source.size())
					continue;
				auto url = source.mid(i + 3, j - (i + 3));
				source.replace(i, j - i + 1, "[" + url + "](" + url + ")");
				i += url.size() * 2 + 3;
			}
		}
	}

} // namespace

struct Editor::Paragraph
{
	using E = cam::Event;
	Editor &editor;
	QString source;
	int width, number, digits;
	bool list, circle, escaped;
	int indentation, quoteDepth;
	std::shared_ptr<QTextDocument> layoutDoc = std::make_shared<QTextDocument>();
	QTextDocument &doc = *layoutDoc;
	QString html, math;
	bool rich = false, collecting = false, alt = false, missingImage = false, indentable = true;
	int count = 0, strong = 0, emphasis = 0, mathOffset = -1, linkDepth = 0;

	QString css(int role) const
	{
		using namespace appearance;
		const auto spec = specs[role];
		const auto s = editor.styles.value(role);
		QString out;
		if (s.color.isValid())
			out += QString("color:rgb(%1,%2,%3);").arg(s.color.red()).arg(s.color.green()).arg(s.color.blue());
		else if (spec.color)
			out += "color:" + QString(spec.color) + ";";
		if (!s.family.isEmpty())
		{
			auto name = s.family;
			name.remove(QRegularExpression("[;{}'\"]"));
			out += "font-family:\"" + name.toHtmlEscaped() + "\";";
		}
		if (s.points >= 0 || role == Body)
			out +=
				"font-size:" + QString::number(appearance::pointSize(editor.styles, role) * editor.zoom / 100.) + "pt;";
		if (s.bold || spec.bold)
			out += s.bold.value_or(spec.bold) ? "font-weight:bold;" : "font-weight:normal;";
		if (s.italic || spec.italic)
			out += s.italic.value_or(spec.italic) ? "font-style:italic;" : "font-style:normal;";
		return out;
	}

	QString span(int role) const
	{
		return "<span style='" + css(role) + "'>";
	}

	QString photo(const QString &value)
	{
#ifdef CAM_HARMONY_UI
		if (editor.property("readingPane").toBool())
			return {};
#endif
		QString filename = editing::localImagePath(editor.base, value);
		QImage img;
		if (!filename.isEmpty())
		{
			QImageReader reader(filename);
			auto size = reader.size();
			if (!size.isValid() || qint64(size.width()) * size.height() > 12000000)
				return {};
			if (size.width() > width || size.height() > 480)
				size.scale(width, 480, Qt::KeepAspectRatio);
			reader.setScaledSize(size);
			img = reader.read();
		}
		else
		{
			QUrl url(value.trimmed());
			const auto scheme = url.scheme().toLower();
			if (!url.isValid() || (scheme != "http" && scheme != "https"))
				return {};
			if (!editor.remoteImages.contains(value))
			{
				editor.requestRemoteImage(value);
				return {};
			}
			img = editor.remoteImages.value(value);
			if (img.width() > width || img.height() > 480)
				img = img.scaled(width, 480, Qt::KeepAspectRatio);
		}
		if (img.isNull())
			return {};
		auto id = "photo:" + QString::number(++count);
		doc.addResource(QTextDocument::ImageResource, QUrl(id), img);
		return "<img src='" + id + "'>";
	}

	void appendListMarker()
	{
		using namespace appearance;
		html += span(List);
		static const QRegularExpression marker(R"(^\s*(\d+[.)]))");
		auto m = marker.match(source);
		// Draw task markers locally. Unicode ballot-box glyphs cause an expensive
		// font fallback on Windows and may be missing entirely.
		auto match = editing::task.match(source);
		if (match.hasMatch())
		{
			QImage box(32, 32, QImage::Format_ARGB32_Premultiplied);
			box.fill(Qt::transparent);
			bool checked = match.captured(1) != " ";
			QPainter pen(&box);
			pen.setRenderHint(QPainter::Antialiasing);
			auto accent = QColor(editor.window()->property("accent").toString());
			if (!accent.isValid())
				accent = theme::rose;
			pen.setPen(QPen(accent, 2.5));
			if (checked)
				pen.setBrush(accent);
			pen.drawRoundedRect(QRectF(2, 2, 28, 28), 5, 5);
			if (checked)
			{
				pen.setPen(QPen(accent.lightness() > 140 ? Qt::black : Qt::white, 3, Qt::SolidLine, Qt::RoundCap));
				pen.drawLine(8, 16, 14, 22);
				pen.drawLine(14, 22, 24, 10);
			}
			pen.end();
			doc.addResource(QTextDocument::ImageResource, QUrl("task:box"), box);
			html += "<img src='task:box' width='15' height='15' style='vertical-align:middle'>&nbsp; ";
		}
		else
			html += "<span style='color:#4994c4'>" +
					(m.hasMatch()
						 ? (number >= 0 ? QString::number(number) + m.captured(1).right(1) : m.captured(1)) + "&#160;"
						 : QString("•&#160;")) +
					"</span>";
		rich = true;
	}

	void startBlock(const E &e, const QString &value)
	{
		using namespace appearance;
		if (e.type == MD_BLOCK_QUOTE || e.type == MD_BLOCK_UL || e.type == MD_BLOCK_OL || e.type == MD_BLOCK_LI ||
			e.type == MD_BLOCK_HR || e.type == MD_BLOCK_H || e.type == MD_BLOCK_CODE || e.type == MD_BLOCK_HTML ||
			e.type == MD_BLOCK_TABLE || e.type == MD_BLOCK_TR || e.type == MD_BLOCK_TH || e.type == MD_BLOCK_TD)
			indentable = false;
		if (e.type == MD_BLOCK_TABLE)
		{
			rich = true;
			html += "<table width='100%' cellspacing='0' cellpadding='5' border='1' style='border-color:#383838'>";
		}
		else if (e.type == MD_BLOCK_TR)
			html += "<tr>";
		else if (e.type == MD_BLOCK_TH)
			html += "<th align='" + value + "' style='" + css(Header) + "'>";
		else if (e.type == MD_BLOCK_TD)
			html += "<td align='" + value + "' style='" + css(Cell) + "'>";
		else if (e.type == MD_BLOCK_H)
		{
			html += "<span style='" + css(H1 + int(e.level) - 1) + "font-size:" +
					QString::number(appearance::pointSize(editor.styles, H1 + int(e.level) - 1) * editor.zoom / 100.) +
					"pt;'>";
			rich = true;
		}
		else if (e.type == MD_BLOCK_QUOTE)
		{
			html += span(Quote);
			rich = true;
		}
		else if (e.type == MD_BLOCK_LI)
			appendListMarker();
		else if (e.type == MD_BLOCK_HR)
		{
			html += "<hr>";
			rich = true;
		}
	}

	void endBlock(const E &e)
	{
		if (e.type == MD_BLOCK_TABLE)
			html += "</table>";
		if (e.type == MD_BLOCK_TR)
			html += "</tr>";
		if (e.type == MD_BLOCK_TH)
			html += "</th>";
		if (e.type == MD_BLOCK_TD)
			html += "</td>";
		if (e.type == MD_BLOCK_H || e.type == MD_BLOCK_LI)
			html += "</span>";
		if (e.type == MD_BLOCK_QUOTE)
			html += "</span>";
	}

	void appendContent(const E &e, const QString &value, const std::string &utf8)
	{
		if (alt)
		{
			if (missingImage)
				html += value.toHtmlEscaped();
			return;
		}
		if (collecting)
		{
			if (math.isEmpty() && e.offset != std::string::npos)
				mathOffset = QString::fromUtf8(utf8.data(), e.offset).size();
			math += value;
		}
		else if (e.type == MD_TEXT_HTML)
		{
			html += mdhtml::fragment(value,
									 [this](const QString &url)
									 {
										 return photo(url);
									 });
			rich = true;
		}
		else if (e.type == MD_TEXT_ENTITY)
		{
			html += mdhtml::text(value);
			rich = true;
		}
		else
			html += (linkDepth > 0 ? linkLabel(value) : value).toHtmlEscaped();
	}

	bool appendMath()
	{
		if (auto image = editor.fetch("M" + math); !image.isNull())
		{
			// Qt AlignMiddle puts the image centre half an x-height
			// above the text baseline. Balance the transparent margins
			// using the TeX box baseline, including superscripts/depth.
			bool valid = false;
			auto baseline = image.text("tex-baseline").toDouble(&valid);
			auto scale = image.devicePixelRatio();
			auto xHeight = QFontMetricsF(editor.font(), editor.viewport()).xHeight();
			int pad = valid ? qRound(2 * baseline - image.height() - xHeight * scale) : 0;
			if (pad && qAbs(pad) < image.height())
			{
				QImage aligned(image.width(), image.height() + qAbs(pad), QImage::Format_ARGB32_Premultiplied);
				aligned.fill(Qt::transparent);
				aligned.setDevicePixelRatio(scale);
				QPainter paint(&aligned);
				paint.drawImage(QPointF(0, qMax(0, -pad) / scale), image);
				paint.end();
				image = aligned;
			}
			auto id = "math:" + QString::number(mathOffset) + ":" + QString::number(++count);
			doc.addResource(QTextDocument::ImageResource, QUrl(id), image);
			auto size = image.deviceIndependentSize().toSize();
			if (size.width() > width)
				size.scale(width, 2000, Qt::KeepAspectRatio);
			html += QString("<img src='%1' width='%2' height='%3' style='vertical-align:middle'>")
						.arg(id)
						.arg(size.width())
						.arg(size.height());
		}
		else
			return false;
		return true;
	}

	bool appendSpan(const E &e, const QString &value)
	{
		using namespace appearance;
		bool open = e.kind == E::spanStart;
		rich = true;
		switch (e.type)
		{
		case MD_SPAN_STRONG:
			strong += open ? 1 : -1;
			html += open ? span(emphasis ? Both : Strong) : "</span>";
			break;
		case MD_SPAN_EM:
			emphasis += open ? 1 : -1;
			html += open ? span(strong ? Both : Emphasis) : "</span>";
			break;
		case MD_SPAN_DEL:
			html += open ? "<s>" + span(Strike) : "</span></s>";
			break;
		case MD_SPAN_CODE:
			html += open ? "<a href='camellia:inline' style='text-decoration:none;'>" + span(Inline) : "</span></a>";
			break;
		case MD_SPAN_A:
			linkDepth += open ? 1 : -1;
			html += open ? QString("<a href=\"%1\" title=\"%2\"><u>")
								   .arg(value.toHtmlEscaped(), QString::fromStdString(e.title).toHtmlEscaped()) +
							   span(Link)
						 : "</span></u></a>";
			break;
		case MD_SPAN_IMG:
		{
			alt = open;
			if (!open)
				break;
			auto image = photo(value);
			if (image.isEmpty())
			{
				if (!list && !linkDepth && e.title.empty())
					return {};
				html += "▧ ";
				missingImage = true;
			}
			else
			{
				missingImage = false;
				image.replace("<img ", "<img title=\"" + QString::fromStdString(e.title).toHtmlEscaped() + "\" ");
				html += linkDepth ? image : "<a href='" + value.toHtmlEscaped() + "'>" + image + "</a>";
			}
			break;
		}
		case MD_SPAN_LATEXMATH:
		case MD_SPAN_LATEXMATH_DISPLAY:
			collecting = open;
			if (open)
			{
				math.clear();
				break;
			}
			return appendMath();
		default:
			return {};
		}
		return true;
	}

	bool parseMarkup()
	{
		using namespace appearance;
		QString padding =
			!list && !quoteDepth && indentation > 0 ? QString("&nbsp;").repeated(qMin(80, indentation)) : QString();
		html = padding;
		if (circle)
		{
			auto m = appearance::circled.match(source);
			html += span(List) + "<span style='color:#4994c4'>" + m.captured(2) + "</span>";
			if (!m.captured(3).isEmpty())
				html += "&nbsp;";
			source = source.mid(m.capturedEnd());
		}
		rich = escaped || circle || indentation > 0 || editor.firstIndent;

		const auto utf8 = (source + editor.referenceSuffix(source)).toStdString();
		for (const auto &event : cam::parse(utf8, true))
		{
			auto value = QString::fromStdString(event.value);
			switch (event.kind)
			{
			case E::blockStart:
				startBlock(event, value);
				break;
			case E::blockEnd:
				endBlock(event);
				break;
			case E::content:
				appendContent(event, value, utf8);
				break;
			default:
				if (!appendSpan(event, value))
					return false;
			}
		}
		if (circle)
			html += "</span>";
		if (html.contains("<caption>"))
		{
			static const QRegularExpression caption(R"((<table\b[^>]*>)\s*<caption>(.*?)</caption>)",
													QRegularExpression::DotMatchesEverythingOption);
			html.replace(caption, "<p><b>\\2</b></p>\\1");
		}
		if (!rich || html.isEmpty())
			return {};
		if (count && !padding.isEmpty() && source.startsWith("![") && source.trimmed().endsWith(')'))
			html.remove(0, padding.size());
		auto bodyStyle = css(Body);

		doc.setHtml(theme::style("<body style='" + bodyStyle + "'>" + html + "</body>", editor.light, true));
		return true;
	}

	void formatMargins()
	{
		if ((list || quoteDepth) && !html.contains("<table"))
		{
			QTextBlockFormat fmt;
			qreal offset =
				qMin(80, indentation) * QFontMetricsF(editor.font(), editor.viewport()).horizontalAdvance(' ');
			if (quoteDepth)
				offset += quoteDepth * qMax(8, editor.fontMetrics().horizontalAdvance(QChar(0x2002)));
			if (number >= 0 && digits > 0)
			{
				auto fragment = doc.begin().begin().fragment();
				QFontMetricsF fm(fragment.charFormat().font().resolve(doc.defaultFont()), editor.viewport());
				offset += qMax(0., digits * fm.horizontalAdvance("0") - fm.horizontalAdvance(QString::number(number)));
			}
			qreal left = qMin(offset, qMax(0, width - 24) * 1.), markerWidth = 0;
			if (list)
			{
				// Keep the body (including wrapped continuation lines) at the same
				// text column: the first line starts after the marker, the rest at
				// the column the first line's text begins.
				doc.setTextWidth(width);
				auto block = doc.begin();
				auto layout = block.layout();
				doc.size();
				if (layout && layout->lineCount() > 0)
				{
					auto text = block.text();
					int k = 0;
					while (k < text.size() && !text[k].isSpace())
						++k;
					while (k < text.size() && text[k].isSpace())
						++k;
					if (k > 0 && k < text.size())
						markerWidth = layout->lineAt(0).cursorToX(k) - layout->lineAt(0).cursorToX(0);
				}
			}
			if (markerWidth > 0)
			{
				fmt.setLeftMargin(left + markerWidth);
				fmt.setTextIndent(-markerWidth);
			}
			else
			{
				fmt.setLeftMargin(left);
			}
			QTextCursor margins(&doc);
			margins.select(QTextCursor::Document);
			margins.mergeBlockFormat(fmt);
		}
		if (editor.firstIndent && indentable && !list && !circle && quoteDepth == 0 && !html.contains("<table"))
		{
			const qreal em = QFontMetricsF(editor.font(), editor.viewport()).horizontalAdvance(QChar(0x4e00));
			QTextBlockFormat fmt;
			fmt.setTextIndent(em * 2);
			QTextCursor c(&doc);
			c.select(QTextCursor::Document);
			c.mergeBlockFormat(fmt);
		}
	}

	void insertColorChips()
	{
		auto matches = rgbLiteral.globalMatch(doc.toRawText());
		QList<QRegularExpressionMatch> marks;
		while (matches.hasNext())
			marks.append(matches.next());
		int edge = qMax(10, qRound(editor.fontMetrics().height() * .76));
		while (!marks.isEmpty())
		{
			auto m = marks.takeLast();
			QImage chip((edge + 3) * 2, edge * 2, QImage::Format_ARGB32_Premultiplied);
			chip.fill(Qt::transparent);
			chip.setDevicePixelRatio(2);
			{
				QPainter painter(&chip);
				paintColorChip(painter, {}, edge, cssColor(m.captured()));
			}
			auto id = "chip:" + m.captured().mid(1);
			doc.addResource(QTextDocument::ImageResource, QUrl(id), chip);
			QTextImageFormat fmt;
			fmt.setName(id);
			fmt.setWidth(edge + 3);
			fmt.setHeight(edge);
			fmt.setVerticalAlignment(QTextCharFormat::AlignMiddle);
			QTextCursor cursor(&doc);
			cursor.setPosition(m.capturedStart());
			cursor.insertImage(fmt);
		}
	}

	void formatDocument()
	{
		if (auto table = richTable(&doc))
		{
			auto fmt = table->format();
			fmt.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
			fmt.setBorderCollapse(true);
			fmt.setBorderBrush(QColor("#808080"));
			table->setFormat(fmt);
		}
		formatMargins();
		// Only center standalone photos. Inline icons stay on the text baseline.
		if (count && !html.contains("<table"))
		{
			for (auto b = doc.begin(); b.isValid(); b = b.next())
			{
				auto text = b.text();
				if (!text.contains(QChar::ObjectReplacementCharacter))
					continue;
				text.remove(QChar(QChar::ObjectReplacementCharacter));
				if (!text.trimmed().isEmpty())
					continue;
				QTextBlockFormat fmt;
				fmt.setTextIndent(0);
				fmt.setAlignment(Qt::AlignHCenter);
				QTextCursor(b).mergeBlockFormat(fmt);
			}
		}
		if (source.contains('#'))
			insertColorChips();
		// Match PaperLayout's fixed extra gap. A large inline glyph must
		// not multiply spacing on every wrapped line of the paragraph.
		if (!count && !html.contains("<table>"))
		{
			QTextBlockFormat spacing;
			spacing.setLineHeight(QFontMetricsF(editor.font(), editor.viewport()).height() *
									  (editor.lineSpacing * 1.5 - 1),
								  QTextBlockFormat::LineDistanceHeight);
			spacing.setTopMargin(0);
			spacing.setBottomMargin(0);
			QTextCursor all(&doc);
			all.select(QTextCursor::Document);
			all.mergeBlockFormat(spacing);
		}
		doc.setTextWidth(width);
	}

	Preview build()
	{
		// Keep glyphs as text until the widget paint pass, including fractional DPI.
		doc.setUndoRedoEnabled(false);
		doc.documentLayout()->setPaintDevice(editor.viewport());
		doc.setDocumentMargin(0);
		doc.setDefaultFont(editor.font());
		auto opt = doc.defaultTextOption();
		opt.setTabStopDistance(editor.tabStopDistance());
		opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
		doc.setDefaultTextOption(opt);
		if (!parseMarkup())
			return {};
		formatDocument();
		int h = qCeil(doc.size().height());
		if (h < 1 || h > 1800)
			return {};
		return {{}, 0, 0, std::move(layoutDoc)};
	}
};

Editor::Preview Editor::paragraph(QString source, int width, int number, int digits)
try
{
	if (source.size() > 65536 || source.trimmed().isEmpty())
		return {};
	if (source.trimmed().startsWith('>') && !appearance::quotePrefix.match(source).hasMatch())
		source.insert(source.indexOf('>'), '\\');
	expandEmptyLinks(source);
	source = texmarks::normalize(source);
	bool circle = appearance::circled.match(source).hasMatch();
	const bool list = editing::ordered.match(source).hasMatch() || editing::bullet.match(source).hasMatch() || circle;
	int indentation = editing::indent(source);
	if (indentation > 0 && !source.contains('\n'))
	{
		int pos = 0;
		while (pos < source.size() && (source[pos] == ' ' || source[pos] == '\t'))
			++pos;
		source = source.mid(pos);
	}

	normalizeVideo(source);
	static const QRegularExpression escapePattern(R"(\\[!-/:-@\[-\x60{-~])");
	bool escaped = escapePattern.match(source).hasMatch();
	if (!escaped && !source.contains('<') && !firstIndent && !circle && !source.contains('&') &&
		!source.contains('|') && !source.contains(QRegularExpression(R"([\[\]*_~#$>\x60]|^\s*([-+]|\d+[.)]))")))
		return {};
	const auto depth = editing::depth(source);
	return Paragraph{*this, std::move(source), width, number, digits, list, circle, escaped, indentation, depth}
		.build();
}

catch (...)
{
	// Unrenderable markup stays visible as editable source.
	return {};
}
