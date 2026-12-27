module;
#include <QtWidgets/QtWidgets>
#include <md4c.h>

export module cam.ui:inline_styles;
import cam.markdown;
export import :appearance;
export import :tex_marks;
export import :editing;

export {
	namespace appearance
	{
		struct StyledLine
		{
			QString text;
			QList<QTextLayout::FormatRange> runs;
		};

		inline QTextCharFormat applyRole(int role, const Styles &styles, bool light, QTextCharFormat fmt)
		{
			const auto &spec = specs[role];
			auto custom = styles.value(role);
			auto font = fmt.font();
			if (spec.bold)
				font.setBold(true);
			if (spec.italic)
				font.setItalic(true);
			if (custom.points >= 0 && role != Body)
				font.setPointSizeF(font.pointSizeF() * pointSize(styles, role) / pointSize(styles, Body));
			fmt.setFont(custom.font(font));
			if (custom.color.isValid())
				fmt.setForeground(custom.color);
			else if (spec.color)
				fmt.setForeground(theme::ink(QColor(spec.color), light));
			if (role == Link)
				fmt.setFontUnderline(true);
			if (role == Strike)
				fmt.setFontStrikeOut(true);
			return fmt;
		}

		// Use the same inline runs for visible source and the navigation tree.
		// Retain all source positions in UTF-16, including Markdown delimiters.
		inline StyledLine styledLine(const QString &line, int role, const Styles &styles, const QFont &body, bool light,
									 bool source)
		{
			StyledLine out;
			QTextCharFormat base;
			base.setFont(body);
			base = applyRole(role, styles, light, base);
			if (source)
			{
				out.text = line;
				out.runs.append({0, int(line.size()), base});
			}
			if (line.size() > 16384)
			{
				out.text = line;
				return out;
			}
			int offset = 0, bold = 0, em = 0, link = 0, strike = 0, code = 0, underline = 0;
			QString parsed = texmarks::normalize(line);
			if (role == List || role == Body)
			{
				int start = 0;
				while (start < parsed.size() && (parsed[start] == ' ' || parsed[start] == '\t'))
					++start;
				parsed = parsed.mid(start);
				offset = start;
			}
			const auto bytes = parsed.toStdString();
			const int leading = offset;
			using E = cam::Event;
			try
			{
				for (const auto &e : cam::parse(bytes))
				{
					if (e.kind == E::spanStart || e.kind == E::spanEnd)
					{
						const int delta = e.kind == E::spanStart ? 1 : -1;
						switch (e.type)
						{
						case MD_SPAN_STRONG:
							bold += delta;
							break;
						case MD_SPAN_EM:
							em += delta;
							break;
						case MD_SPAN_A:
							link += delta;
							break;
						case MD_SPAN_CODE:
							code += delta;
							break;
						case MD_SPAN_DEL:
							strike += delta;
							break;
						}
						continue;
					}
					if (e.kind != E::content)
						continue;
					auto value = QString::fromStdString(e.value);
					int start = e.offset != std::string::npos
									? leading + int(QString::fromUtf8(bytes.data(), e.offset).size())
									: line.indexOf(value, offset);
					if (start < offset)
						start = line.indexOf(value, offset);
					if (start < 0)
						start = offset;
					offset = start + value.size();
					auto append = [&](QString part, int pos)
					{
						if (part.isEmpty())
							return;
						auto fmt = base;
						if (bold || em)
							fmt = applyRole(bold && em ? Both : bold ? Strong : Emphasis, styles, light, fmt);
						if (strike)
							fmt = applyRole(Strike, styles, light, fmt);
						if (code)
						{
							fmt = applyRole(Inline, styles, light, fmt);
							fmt.setProperty(QTextFormat::UserProperty, true);
						}
						if (link)
							fmt = applyRole(Link, styles, light, fmt);
						if (underline)
							fmt.setFontUnderline(true);
						if (!source)
						{
							pos = out.text.size();
							out.text += part;
						}
						if (pos + part.size() <= out.text.size())
							out.runs.append({pos, int(part.size()), fmt});
					};
					static const QRegularExpression tags("</?u>", QRegularExpression::CaseInsensitiveOption);
					int from = 0;
					if (!code)
					{
						auto matches = tags.globalMatch(value);
						while (matches.hasNext())
						{
							auto m = matches.next();
							append(value.mid(from, m.capturedStart() - from), start + from);
							underline = qMax(0, underline + (m.capturedLength() == 3 ? 1 : -1));
							from = m.capturedEnd();
						}
					}
					append(value.mid(from), start + from);
				}
			}
			catch (...)
			{
				out.text = line;
			}
			return out;
		}
		inline const QRegularExpression circled(R"(^([ \t]*)([①-⑳㉑-㉟㊱-㊿])([ \t]*))");
		inline const QRegularExpression quotePrefix(R"(^[ \t]*(?:>[ \t]*)+)");
		inline const QRegularExpression atx(R"(^ {0,3}(#{1,6})(?:[ \t]+|$))");
	} // namespace appearance
}
