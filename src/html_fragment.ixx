module;
#include <QtWidgets/QtWidgets>

export module cam.ui:html_fragment;

export {
	namespace mdhtml
	{
		// Rebuild formatting tags. Do not pass arbitrary CSS, scripts or resource
		// references to the rich text document. Markdown code bypasses this path.
		inline QString text(QStringView raw)
		{
			static const QRegularExpression reference(
				R"(&(?:#[0-9]{1,7}|#[xX][0-9a-fA-F]{1,6}|[a-zA-Z][a-zA-Z0-9]{1,31});)");
			auto matches = reference.globalMatchView(raw);
			QString out;
			int last = 0;
			while (matches.hasNext())
			{
				auto m = matches.next();
				out += raw.mid(last, m.capturedStart() - last).toString().toHtmlEscaped();
				auto entity = m.captured();
				auto digits = entity.mid(2, entity.size() - 3);
				bool hex = digits.startsWith('x', Qt::CaseInsensitive);
				bool tab = entity == "&Tab;" ||
						   (entity.startsWith("&#") && digits.mid(hex ? 1 : 0).toUInt(nullptr, hex ? 16 : 10) == 9);
				out += tab ? "<span style='white-space:pre'>&#9;</span>" : entity;
				last = m.capturedEnd();
			}
			return out + raw.mid(last).toString().toHtmlEscaped();
		}

		inline QString fragment(const QString &raw, const std::function<QString(QString)> &image)
		{
			static const QStringList allowed =
				QStringLiteral(
					"b strong i em u s del strike ins sub sup code kbd tt pre br hr p div span font mark small big "
					"h1 h2 h3 h4 h5 h6 a img blockquote ul ol li dl dt dd table thead tbody tfoot tr th td center "
					"caption title")
					.split(' ');
			static const QRegularExpression tag(
				R"(<!--.*?-->|<(/?)([A-Za-z][A-Za-z0-9]*)\b((?:[^<>"']|"[^"]*"|'[^']*')*)>)");
			static const QRegularExpression attr(R"re(\b([a-zA-Z-]+)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+)))re");
			auto matches = tag.globalMatch(raw);
			int last = 0;
			QString out;
			while (matches.hasNext())
			{
				auto m = matches.next();
				out += text(QStringView(raw).mid(last, m.capturedStart() - last));
				last = m.capturedEnd();
				auto name = m.captured(2).toLower();
				if (name.isEmpty())
					continue;
				if (!allowed.contains(name))
				{
					out += m.captured().toHtmlEscaped();
					continue;
				}
				QString css;
				if (name == "title")
					name = "strong";
				if (name == "del")
					name = "s";
				if (name == "ins" || name == "a")
					name = "u";
				if (name == "kbd")
					name = "code";
				if (name == "mark")
				{
					name = "span";
					css = "background-color:#ffe082;color:#202020;";
				}
				if (name == "font")
					name = "span";
				if (!m.captured(1).isEmpty())
				{
					out += "</" + name + ">";
					continue;
				}
				QString source, alt, attrs, title;
				auto attributes = attr.globalMatch(m.captured(3));
				while (attributes.hasNext())
				{
					auto pair = attributes.next();
					auto key = pair.captured(1).toLower();
					auto val = pair.captured(2) + pair.captured(3) + pair.captured(4);
					if (key == "src")
						source = val;
					if (key == "title")
						title = val;
					if (key == "alt")
						alt = val;
					if (key == "align" && QStringList{"left", "center", "right", "justify"}.contains(val))
						attrs += " align='" + val + "'";
					if ((key == "colspan" || key == "rowspan") && val.toInt() > 0 && val.toInt() <= 32)
						attrs += " " + key + "='" + QString::number(val.toInt()) + "'";
					if (key == "color")
						val = "color:" + val;
					if (key != "style" && key != "color")
						continue;
					for (auto declaration : val.split(';'))
					{
						auto prop = declaration.section(':', 0, 0).trimmed().toLower();
						auto value = declaration.section(':', 1).trimmed().toLower();
						if ((prop == "color" || prop == "background-color") && QColor(value).isValid())
							css += prop + ":" + QColor(value).name() + ";";
						if ((prop == "font-weight" && value == "bold") || (prop == "font-style" && value == "italic") ||
							(prop == "text-decoration" && (value == "underline" || value == "line-through")))
							css += prop + ":" + value + ";";
					}
				}
				if (name == "img")
				{
					auto img = image(source);
					if (!title.isEmpty())
						img.replace("<img ", "<img title=\"" + title.toHtmlEscaped() + "\" ");
					out += img.isEmpty() ? alt.toHtmlEscaped() : img;
					continue;
				}
				if (name == "table")
					attrs += " border='1' cellspacing='0' cellpadding='5'";
				if (!css.isEmpty())
					attrs += " style='" + css + "'";
				out += "<" + name + attrs + ">";
			}
			return out + text(QStringView(raw).mid(last));
		}

		inline QTextBlock blockEnd(QTextBlock b)
		{
			static const QRegularExpression opening(
				R"(^ {0,3}<(table|div|ul|ol|blockquote|pre|p|center|dl|h[1-6])\b[^>]*>)",
				QRegularExpression::CaseInsensitiveOption);
			auto m = opening.match(b.text());
			if (!m.hasMatch())
				return {};
			QString close = "</" + m.captured(1) + ">";
			int length = 0;
			for (auto row = b; row.isValid() && row.blockNumber() - b.blockNumber() < 128; row = row.next())
			{
				auto line = row.text();
				length += line.size() + 1;
				if (length > 8192 || row.userState() > 0)
					break;
				if (line.contains(close, Qt::CaseInsensitive))
					return row;
			}
			return {};
		}
	} // namespace mdhtml
}
