module;
#include <QtWidgets/QtWidgets>

export module cam.ui:tex_marks;

export {
	namespace texmarks
	{
		// An even number of preceding backslashes leaves the delimiter unescaped.
		inline int closing(QStringView line, QChar end, int from = 0)
		{
			for (int i = from; i + 1 < line.size(); ++i)
			{
				if (line[i] != '\\')
					continue;
				if (line[++i] == end)
					return i - 1;
			}
			return -1;
		}

		// Only normalize a parser copy. Two ASCII bytes on each side preserve the
		// byte and UTF-16 offsets used by the search index and source highlighting.
		inline QString normalize(QString text)
		{
			if (!text.contains("\\(") && !text.contains("\\["))
				return text;
			QString fence;
			static const QRegularExpression start(R"(^[ \t]*(?:>[ \t]*)*(\x60{3,}|~{3,}))");
			for (int line = 0; line < text.size();)
			{
				int end = text.indexOf('\n', line);
				if (end < 0)
					end = text.size();
				auto part = QStringView(text).mid(line, end - line);
				auto m = start.matchView(part);
				if (!fence.isEmpty())
				{
					auto t = part.trimmed();
					if (t.size() >= fence.size() && t == QString(t.size(), fence[0]))
						fence.clear();
				}
				else if (m.hasMatch())
				{
					fence = m.captured(1);
				}
				else
				{
					for (int i = line; i + 1 < end; ++i)
					{
						if (text.at(i) == '\x60')
						{
							int n = 1;
							while (i + n < end && text.at(i + n) == '\x60')
								++n;
							int j = i + n;
							while (j < end)
							{
								if (text.at(j) != '\x60')
								{
									++j;
									continue;
								}
								int k = j + 1;
								while (k < end && text.at(k) == '\x60')
									++k;
								if (k - j == n)
								{
									i = k - 1;
									break;
								}
								j = k;
							}
							if (j == end)
								i += n - 1;
							continue;
						}
						if (text.at(i) != '\\')
							continue;
						auto next = text.at(i + 1);
						if (next != '(' && next != '[')
						{
							++i;
							continue;
						}
						int j = closing(QStringView(text).left(end), next == '(' ? ')' : ']', i + 2);
						if (j < 0)
							break;
						if (j > i + 2)
						{
							text[i] = text[i + 1] = text[j] = text[j + 1] = '$';
						}
						i = j + 1;
					}
				}
				line = end + 1;
			}
			return text;
		}

		// A display formula may be on a single line or have text beside either delimiter.
		inline QTextBlock display(QTextBlock first, QString *body = nullptr)
		{
			auto s = first.text().trimmed();
			if (!s.startsWith("\\["))
				return {};
			QString result;
			auto b = first;
			for (int count = 0; b.isValid() && count <= 256; ++count, b = b.next())
			{
				auto line = count == 0 ? s.mid(2) : b.text();
				int close = closing(line, ']');
				if (close >= 0)
				{
					if (!line.mid(close + 2).trimmed().isEmpty())
						return {};
					if (body)
						*body = (result + line.left(close)).trimmed();
					return b;
				}
				if (count > 0 && (line.trimmed().startsWith("\\[") || line.trimmed().startsWith("\x60\x60\x60") ||
								  line.trimmed().startsWith("~~~")))
					return {};
				result += line + '\n';
				if (result.size() > 65536)
					return {};
			}
			return {};
		}
	} // namespace texmarks
}
