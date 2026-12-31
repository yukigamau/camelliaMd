module;
#include <QtWidgets/QtWidgets>
export module cam.ui:editing;
export {
	namespace editing
	{
		inline const QRegularExpression ordered(R"(^([ \t]*)(\d{1,9})([.)])([ \t]+|$))");
		inline const QRegularExpression circled(R"(^([ \t]*)([①-⑳㉑-㉟㊱-㊿])([ \t]*))");
		inline const QRegularExpression task(R"(^\s*(?:[-+*]|\d+[.)])\s+\[([ xX])\](?:\s|$))");
		inline const QRegularExpression bullet(R"(^([ \t]*)[-+*][ \t]+)");
		inline const QRegularExpression fence(R"(^[ \t]*(?:>[ \t]*)*(\x60{3,}|~{3,}))");
		inline const QRegularExpression quote(R"(^[ \t]*(?:>[ \t]*)+)");
		inline int depth(const QString &s)
		{
			return int(quote.match(s).captured().count('>'));
		}
		inline QString unquote(QString line, int count)
		{
			for (int i = 0; i < count; ++i)
			{
				int at = line.indexOf('>');
				if (at < 0 || !line.left(at).trimmed().isEmpty())
					break;
				line.remove(0, at + 1);
				if (line.startsWith(' ') || line.startsWith('\t'))
					line.remove(0, 1);
			}
			return line;
		}
		inline QString prefix(const QString &text)
		{
			int n = 0;
			while (n < text.size() && (text[n] == ' ' || text[n] == '\t'))
				++n;
			return text.left(n);
		}
		inline int indent(QStringView s)
		{
			int n = 0;
			for (auto c : s)
			{
				if (c == ' ')
					++n;
				else if (c == '\t')
					n += 4 - n % 4;
				else
					break;
			}
			return n;
		}
		inline bool indentedCode(QTextBlock b)
		{
			auto s = b.text();
			if (indent(s) < 4 || fence.match(s).hasMatch() || b.previous().userState() > 0)
				return false;
			auto previous = b.previous().text();
			return !ordered.match(previous).hasMatch() && !bullet.match(previous).hasMatch() &&
				   !ordered.match(s).hasMatch() && !bullet.match(s).hasMatch() && !circled.match(s).hasMatch();
		}
		inline int circleNumber(QChar c)
		{
			int n = c.unicode();
			return n >= 0x2460 && n <= 0x2473	? n - 0x2460 + 1
				   : n >= 0x3251 && n <= 0x325f ? n - 0x3251 + 21
				   : n >= 0x32b1 && n <= 0x32bf ? n - 0x32b1 + 36
												: 0;
		}
		inline QString circle(int n)
		{
			if (n < 1 || n > 50)
				return {};
			return QString(QChar(n <= 20 ? 0x2460 + n - 1 : n <= 35 ? 0x3251 + n - 21 : 0x32b1 + n - 36));
		}
		inline bool literalLine(const QString &s, QString &mark)
		{
			const auto t = unquote(s, depth(s)).trimmed();
			if (!mark.isEmpty())
			{
				if ((mark == "$$" && t == "$$") || (mark == "\\[" && t.endsWith("\\]")) ||
					(mark != "$$" && mark != "\\[" && t.size() >= mark.size() && t == QString(t.size(), mark.front())))
					mark.clear();
				return true;
			}
			auto f = fence.match(s);
			if (f.hasMatch())
			{
				mark = f.captured(1);
				return true;
			}
			if (t == "$$")
			{
				mark = t;
				return true;
			}
			if (t.startsWith("\\["))
			{
				if (!t.endsWith("\\]"))
					mark = "\\[";
				return true;
			}
			return false;
		}
		struct ListItem
		{
			int pos, length;
			QString value;
		};
		inline QList<ListItem> numbering(QTextDocument *doc)
		{
			struct Level
			{
				int next = 0;
				QString type;
			};
			QMap<int, Level> levels;
			QList<ListItem> changes;
			QString mark;
			int blanks = 0;
			for (auto b = doc->begin(); b.isValid(); b = b.next())
			{
				const auto s = b.text();
				if (literalLine(s, mark))
				{
					levels.clear();
					blanks = 0;
					continue;
				}
				if (s.trimmed().isEmpty())
				{
					++blanks;
					if (blanks > 1)
						levels.clear();
					continue;
				}
				auto num = ordered.match(s), ring = circled.match(s), dot = bullet.match(s);
				if (!num.hasMatch() && !ring.hasMatch() && !dot.hasMatch())
				{
					if (levels.isEmpty() || indent(s) <= levels.firstKey())
						levels.clear();
					blanks = 0;
					continue;
				}
				int depth = indent(s);
				for (auto it = levels.upperBound(depth); it != levels.end();)
					it = levels.erase(it);
				if (dot.hasMatch())
				{
					levels[depth] = {0, "bullet"};
					blanks = 0;
					continue;
				}
				auto m = num.hasMatch() ? num : ring;
				QString type = num.hasMatch() ? num.captured(3) : "circle";
				int n = num.hasMatch() ? num.captured(2).toInt() : circleNumber(ring.captured(2).at(0));
				auto prior = levels.value(depth);
				if (prior.type != type || !prior.next || (type == "circle" && n == 1 && blanks > 0))
					prior = {n, type};
				int expected = prior.next;
				if (type == "circle" && expected > 50)
				{
					levels[depth] = {n + 1, type};
					blanks = 0;
					continue;
				}
				QString value = type == "circle" ? circle(expected) : QString::number(expected);
				if (value != m.captured(2))
					changes.append({b.position() + int(m.capturedStart(2)), int(m.capturedLength(2)), value});
				levels[depth] = {expected + 1, type};
				blanks = 0;
			}
			return changes;
		}
		inline QString convertTabs(QString source, int operation)
		{
			auto lines = source.split('\n');
			QString state;
			for (auto &line : lines)
			{
				auto old = state;
				bool literal = literalLine(line, state);
				bool code = literal && (old.startsWith('~') || old.startsWith('\x60') || state.startsWith('~') ||
										state.startsWith('\x60'));
				if (fence.match(line).hasMatch())
					continue;
				if ((operation <= 3 && literal) || (operation >= 4 && !code))
					continue;
				int n = 0;
				while (n < line.size() && (line[n] == ' ' || line[n] == '\t'))
					++n;
				if (operation == 3)
				{
					auto tail = line.mid(n);
					tail.replace("\t", "&#9;");
					line = line.left(n) + tail;
					continue;
				}
				auto prefix = line.left(n);
				if (operation == 1 || operation == 4)
				{
					QString spaces;
					for (auto c : prefix)
					{
						if (c == '\t')
							spaces += QString(4, ' ');
						else
							spaces += c;
					}
					line = spaces + line.mid(n);
				}
				else
				{
					prefix.replace("    ", "\t");
					line = prefix + line.mid(n);
				}
			}
			return lines.join('\n');
		}
		inline QString convertAI(QString source)
		{
			QString out, mark;
			auto lines = source.split('\n');
			for (int i = 0; i < lines.size(); ++i)
			{
				auto s = lines[i];
				auto t = s.trimmed();
				if (!mark.isEmpty() || fence.match(s).hasMatch() || t == "$$")
				{
					literalLine(s, mark);
					out += s;
				}
				else
				{
					// Preserve fenced and inline code. Only convert matched AI delimiters.
					static const QRegularExpression token(R"re((\x60+)(.*?)\1|\\\((.+?)\\\)|\\\[(.*?)\\\])re");
					auto matches = token.globalMatch(s);
					int from = 0;
					QString converted;
					while (matches.hasNext())
					{
						auto m = matches.next();
						if (m.capturedStart() > 0 && s[m.capturedStart() - 1] == '\\')
							continue;
						converted += s.mid(from, m.capturedStart() - from);
						if (!m.captured(1).isEmpty())
							converted += m.captured();
						else if (!m.captured(3).isEmpty())
							converted += "$" + m.captured(3) + "$";
						else
							converted += "$$\n" + m.captured(4).trimmed() + "\n$$";
						from = m.capturedEnd();
					}
					s = converted + s.mid(from);
					if (t.startsWith("\\[") && !t.endsWith("\\]"))
					{
						int end = i + 1;
						while (end < lines.size() && !lines[end].trimmed().endsWith("\\]") &&
							   !fence.match(lines[end]).hasMatch())
							++end;
						if (end < lines.size() && lines[end].trimmed().endsWith("\\]"))
						{
							QString body = t.mid(2);
							for (int k = i + 1; k <= end; ++k)
								body += "\n" + lines[k];
							body.chop(2);
							s = "$$\n" + body.trimmed() + "\n$$";
							i = end;
						}
					}
					out += s;
				}
				if (i + 1 < lines.size())
					out += '\n';
			}
			return out;
		}
		inline QString localImagePath(const QString &base, QString value)
		{
			value = QDir::fromNativeSeparators(QUrl::fromPercentEncoding(value.toUtf8()));
			if (value.startsWith("file:", Qt::CaseInsensitive))
				value = QUrl(value).toLocalFile();
			if (value.contains("://") || value.startsWith("//") || value.startsWith("data:"))
				return {};
			if (QDir::isAbsolutePath(value))
				return QDir::cleanPath(value);
			if (base.isEmpty())
				return {};
			return QDir::cleanPath(QDir(base).absoluteFilePath(value));
		}
		inline QString mdPath(QString path)
		{
			path = QDir::fromNativeSeparators(path);
			return QString::fromLatin1(QUrl::toPercentEncoding(path, "/:.-_~"));
		}
	} // namespace editing
}
