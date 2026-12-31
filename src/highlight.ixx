module;
#include <QtWidgets/QtWidgets>
#include <tree_sitter/api.h>
export module cam.ui:highlight;
export import :inline_styles;

extern "C"
{
	const TSLanguage *tree_sitter_cam_cpp();
	const TSLanguage *tree_sitter_cam_python();
	const TSLanguage *tree_sitter_cam_javascript();
}

export {
	// HTML, CSS and Markdown share the same RGB literal notation.
	inline const QRegularExpression rgbLiteral(
		R"((?<![\w#&])#(?:[a-fA-F0-9]{8}|[a-fA-F0-9]{6}|[a-fA-F0-9]{4}|[a-fA-F0-9]{3})(?!\w))");
	inline QColor cssColor(QString s)
	{
		if (s.size() == 5 || s.size() == 9)
		{
			s.remove(0, 1);
			if (s.size() == 4)
			{
				QString expanded;
				for (auto c : s)
				{
					expanded += c;
					expanded += c;
				}
				s = expanded;
			}
			return QColor("#" + s.right(2) + s.left(6));
		}
		return QColor(s);
	}
	inline void paintColorChip(QPainter &p, QPointF at, qreal size, QColor color)
	{
		p.save();
		p.setRenderHint(QPainter::Antialiasing, false);
		auto box = QRectF(at, QSizeF(size, size)).toAlignedRect();
		p.fillRect(box, Qt::black);
		p.fillRect(box.adjusted(1, 1, -1, -1), Qt::white);
		p.fillRect(box.adjusted(2, 2, -2, -2), color);
		p.restore();
	}
	struct FormulaBox
	{
		int start, length;
		QImage image;
		bool operator==(const FormulaBox &rhs) const
		{
			return start == rhs.start && length == rhs.length && image.cacheKey() == rhs.image.cacheKey() &&
				   image.devicePixelRatio() == rhs.image.devicePixelRatio();
		}
	};
	class Highlight final : public QSyntaxHighlighter
	{
		TSParser *parser = ts_parser_new();
		// Approximate Visual Studio's lexical and semantic categories without a compiler.
		static QColor tokenColor(int language, QByteArrayView kind, const QString &word, const QString &text, int start,
								 int end)
		{
			static const QSet<QString> flow = {"break",	   "case",	  "catch",	"co_await", "co_return", "co_yield",
											   "continue", "default", "do",		"else",		"for",		 "goto",
											   "if",	   "return",  "switch", "throw",	"try",		 "while"};
			static const QSet<QString> keywords = {
				"and",			 "and_eq",		 "asm",		 "bitand",	"bitor",	  "bool",
				"char8_t",		 "char16_t",	 "char32_t", "compl",	"const_cast", "decltype",
				"dynamic_cast",	 "not",			 "not_eq",	 "or",		"or_eq",	  "reinterpret_cast",
				"static_assert", "thread_local", "typeid",	 "wchar_t", "xor",		  "xor_eq"};
			static const QSet<QString> types = {
				"array",	  "deque",	  "map",	 "multimap",  "pair",		   "set",			"list",
				"span",		  "tuple",	  "vector",	 "string",	  "string_view",   "wstring",		"unique_ptr",
				"shared_ptr", "optional", "variant", "size_t",	  "unordered_map", "unordered_set", "queue",
				"stack",	  "ostream",  "istream", "exception", "nullptr_t"};
			if (kind == "comment")
				return QColor("#6A9955");
			if (kind == "string")
				return word.startsWith('#') ? QColor("#9a9a9a") : QColor("#CE9178");
			if (kind == "number")
				return QColor("#B5CEA8");
			if (kind != "keyword" && kind != "identifier")
				return QColor("#ffffff");
			if (flow.contains(word))
				return QColor("#C586C0");
			if (language != 1)
			{
				if (kind == "keyword")
					return QColor("#569CD6");
				auto tail = QStringView(text).mid(end).trimmed();
				static const QRegularExpression arrow(R"(^=\s*(?:async\s+)?(?:\([^)]*\)|[\w$]+)\s*=>)");
				if (tail.startsWith('(') || (language == 3 && arrow.matchView(tail).hasMatch()))
					return QColor("#DCDCAA");
				if (start > 0 && text[start - 1] == '.')
					return QColor("#9CDCFE");
				return QColor("#ffffff");
			}
			if (word == "std")
				return QColor("#ffffff");
			if (kind == "keyword" || keywords.contains(word))
				return QColor("#569CD6");
			int next = end;
			while (next < text.size() && text[next].isSpace())
				++next;
			if (types.contains(word) || (!word.isEmpty() && word.front().isUpper() && word.toUpper() != word))
				return QColor("#4EC9B0");
			if (next < text.size() && text[next] == '(')
				return QColor("#DCDCAA");
			if (start > 0 && text[start - 1] == '.')
				return QColor("#9CDCFE");
			return QColor("#ffffff");
		}

	  public:
		appearance::Style code;
		QFont codeFont(const QFont &font) const
		{
			QFont result = font;
#ifndef CAM_HARMONY_UI
			if (code.family.isEmpty())
				result.setFamily(QFontDatabase::hasFamily("Consolas")
									 ? QString("Consolas")
									 : QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
#endif
			result = code.font(result);
			result.setPointSizeF(font.pointSizeF() * appearance::pointSize(styles, appearance::Code) /
								 appearance::pointSize(styles, appearance::Body));
			if (!code.family.isEmpty())
				return result;
#ifdef CAM_HARMONY_UI
			if (qApp->property("camPhone").toBool())
				return result;
#endif
			result.setStyleStrategy(QFont::NoFontMerging);
			return result;
		}
		QTextBlock active;
		QList<FormulaBox> equations;
		bool light = false, sourceMode = false;
		appearance::Styles styles;
		explicit Highlight(QTextDocument *doc) : QSyntaxHighlighter(doc)
		{
		}
		~Highlight() override
		{
			ts_parser_delete(parser);
		}
		void highlightBlock(const QString &text) override
		{
			// Bits 0..2 language, 3 tilde, 4 continued C++ comment, 5+ fence length.
			int state = qMax(previousBlockState(), 0);
			static const QRegularExpression fence(R"(^[ \t]*(?:>[ \t]*)*(\x60{3,}|~{3,})\s*([^\s]*)(.*)$)");
			auto m = fence.match(text);
			if (m.hasMatch() &&
				(!state || (m.captured(2).isEmpty() && m.captured(3).trimmed().isEmpty() &&
							(m.captured(1).startsWith('~') == bool(state & 8)) && m.capturedLength(1) >= (state >> 5))))
			{
				QString lang = m.captured(2).toLower();
				int id = (lang == "cpp" || lang == "c++" || lang == "cxx")	  ? 1
						 : (lang == "python" || lang == "py")				  ? 2
						 : (lang == "javascript" || lang == "js")			  ? 3
						 : (lang == "html" || lang == "xml" || lang == "htm") ? 5
						 : (lang == "c#" || lang == "cs" || lang == "csharp") ? 7
						 : lang == "mermaid"								  ? 6
																			  : 4;
				setCurrentBlockState(
					state ? 0 : id + (m.captured(1).startsWith('~') ? 8 : 0) + int(m.capturedLength(1)) * 32);
				setFormat(0, text.size(), theme::ink(QColor("#9a9a9a"), light));
				return;
			}
			setCurrentBlockState(state);
			int id = state & 7;
			if (!id)
			{
				if (text.isEmpty() || text.size() > 16384)
					return;
				using namespace appearance;
				auto heading = atx.match(text);
				static const QRegularExpression list(R"(^\s*(?:[-+*]|\d+[.)])\s)");
				int role = heading.hasMatch()					? H1 + heading.capturedLength(1) - 1
						   : quotePrefix.match(text).hasMatch() ? Quote
						   : (list.match(text).hasMatch() || circled.match(text).hasMatch()) ? List
						   : text.contains('|')												 ? Cell
																							 : Body;
				auto line = styledLine(text, role, styles, document()->defaultFont(), light, true);
				for (const auto &run : line.runs)
					setFormat(run.start, run.length, run.format);
				markup(text);
				for (int i = 0; i + 1 < text.size(); ++i)
				{
					if (text[i] != '\\' ||
						!QStringLiteral(R"esc(!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~)esc").contains(text[i + 1]))
						continue;
					auto fmt = format(i);
					QColor accent;
					if (auto widget = qobject_cast<QWidget *>(document()->parent()))
						accent = QColor(widget->window()->property("accent").toString());
					fmt.setForeground(accent.isValid() ? accent : theme::rose);
					setFormat(i++, 1, fmt);
				}
				static const QRegularExpression emptyLink(R"((?<![!\\])\[\]\(([^)\s]+)\))");
				auto links = emptyLink.globalMatch(text);
				while (links.hasNext())
				{
					auto link = links.next();
					for (int i = link.capturedStart(1); i < link.capturedEnd(1); ++i)
						setFormat(i, 1, applyRole(Link, styles, light, format(i)));
				}
				// Desktop source mode uses body size; mobile retains the preview hierarchy.
				bool keepHeadingSize = !sourceMode;
#ifdef CAM_HARMONY_UI
				keepHeadingSize |= !qApp->property("camDesktop").toBool();
#endif
				if (heading.hasMatch() && keepHeadingSize)
				{
					for (int pos = 0; pos < text.size(); ++pos)
					{
						auto fmt = format(pos);
						fmt.setFontPointSize(document()->defaultFont().pointSizeF() *
											 appearance::pointSize(styles, role) / appearance::pointSize(styles, Body));
						setFormat(pos, 1, fmt);
					}
				}
				if (!sourceMode && currentBlock() == active)
				{
					for (auto &box : equations)
					{
						if (box.start + box.length > text.size())
							continue;
						auto fmt = QTextCharFormat();
						fmt.setForeground(Qt::transparent);
						QFont tiny = document()->defaultFont();
						tiny.setPixelSize(1);
						tiny.setLetterSpacing(QFont::PercentageSpacing, 0.01);
						fmt.setFont(tiny);
						setFormat(box.start, box.length, fmt);
						auto face = document()->defaultFont();
						auto size = box.image.deviceIndependentSize();
						auto metrics = QFontMetricsF(face);
						if (size.height() > metrics.height())
							face.setPixelSize(qCeil(size.height()));
						face.setLetterSpacing(QFont::AbsoluteSpacing,
											  size.width() + 3 -
												  QFontMetricsF(face).horizontalAdvance(text[box.start]));
						fmt.setFont(face);
						setFormat(box.start, 1, fmt);
					}
				}
				return;
			}
			QTextCharFormat base;
			base.setFont(codeFont(document()->defaultFont()));
			base.setForeground(code.color.isValid() ? code.color : theme::ink(QColor("#ffffff"), light));
			setFormat(0, text.size(), base);
			if (!code.color.isValid())
			{
				if (id == 6)
					mermaid(text, base);
				else if (id == 7)
				{
					static const QRegularExpression cs(
						R"cs(//.*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])'|\b(?:using|namespace|public|private|protected|internal|static|class|record|interface|struct|enum|override|virtual|abstract|sealed|void|string|int|var|double|float|bool|long|char|new|return|if|else|for|foreach|in|while|async|await|true|false|null|this|base|throw|try|catch|finally|switch|case|break|continue|out|ref|is|as|get|set)\b|\b[A-Z]\w*|\b\d+\b)cs");
					auto matches = cs.globalMatch(text);
					while (matches.hasNext())
					{
						auto m = matches.next();
						auto word = m.captured();
						auto fmt = base;
						fmt.setForeground(theme::ink(QColor(word.startsWith("//")							? "#6a9955"
															: word.startsWith('"') || word.startsWith('\'') ? "#ce9178"
															: word.front().isUpper()						? "#4ec9b0"
															: word.front().isDigit() ? "#b5cea8"
																					 : "#569cd6"),
													 light));
						setFormat(m.capturedStart(), m.capturedLength(), fmt);
					}
				}
				else
					highlightTokens(text, state, id, base);
			}
			if (id == 5)
				markup(text);
			else
				swatches(text);
			// Keep non-ASCII runs in the normal font, even in unknown languages
			// and continued comments. Do not split UTF-16 surrogate pairs.
			for (int i = 0; i < text.size();)
			{
				if (text[i].unicode() < 128)
				{
					++i;
					continue;
				}
				int begin = i++;
				auto fmt = format(begin);
				while (i < text.size() && text[i].unicode() >= 128 && format(i) == fmt)
					++i;
				fmt.setFont(code.font(document()->defaultFont()));
				setFormat(begin, i - begin, fmt);
			}
		}

	  private:
		void swatches(const QString &text)
		{
			if (!text.contains('#'))
				return;
			auto matches = rgbLiteral.globalMatch(text);
			while (matches.hasNext())
			{
				auto m = matches.next();
				auto fmt = format(m.capturedStart());
				fmt.setProperty(QTextFormat::UserProperty + 1, cssColor(m.captured()));
				fmt.setProperty(QTextFormat::UserProperty + 2, fmt.foreground().color());
				auto font = fmt.font().resolve(document()->defaultFont());
				font.setLetterSpacing(QFont::AbsoluteSpacing, QFontMetricsF(font).height() * .86);
				fmt.setFont(font);
				fmt.setForeground(Qt::transparent);
				setFormat(m.capturedStart(), 1, fmt);
			}
		}
		void markup(const QString &text)
		{
			auto tint = [&](int start, int n, const char *color)
			{
				for (int i = start; i < start + n; ++i)
				{
					auto fmt = format(i);
					if (fmt.boolProperty(QTextFormat::UserProperty))
						continue;
					fmt.setForeground(theme::ink(QColor(color), light));
					setFormat(i, 1, fmt);
				}
			};
			static const QRegularExpression tags(
				R"re(<!--.*?-->|</?([a-zA-Z][\w:-]*)\b(?:[^<>"']|"[^"]*"|'[^']*')*>)re");
			static const QRegularExpression parts(R"re("[^"]*"|'[^']*'|[\w:-]+(?=\s*=))re");
			auto it = tags.globalMatch(text);
			while (it.hasNext())
			{
				auto m = it.next();
				if (m.captured(1).isEmpty())
				{
					tint(m.capturedStart(), m.capturedLength(), "#6a9955");
					continue;
				}
				tint(m.capturedStart(), m.capturedLength(), "#9a9a9a");
				tint(m.capturedStart(1), m.capturedLength(1), "#569cd6");
				auto attrs = parts.globalMatch(m.captured());
				while (attrs.hasNext())
				{
					auto a = attrs.next();
					tint(m.capturedStart() + a.capturedStart(), a.capturedLength(),
						 a.captured().startsWith('"') || a.captured().startsWith('\'') ? "#ce9178" : "#9cdcfe");
				}
			}
			static const QRegularExpression entities(R"(&(?:#\d+|#[xX][a-fA-F0-9]+|[a-zA-Z]\w+);)");
			auto refs = entities.globalMatch(text);
			while (refs.hasNext())
			{
				auto m = refs.next();
				tint(m.capturedStart(), m.capturedLength(), "#b5cea8");
			}
			swatches(text);
		}
		void mermaid(const QString &text, const QTextCharFormat &base)
		{
			auto tint = [&](const QRegularExpression &pattern, const char *color)
			{
				auto matches = pattern.globalMatch(text);
				auto f = base;
				f.setForeground(theme::ink(QColor(color), light));
				while (matches.hasNext())
				{
					auto m = matches.next();
					setFormat(m.capturedStart(), m.capturedLength(), f);
				}
			};
			tint(
				QRegularExpression(
					R"(\b(graph|flowchart|subgraph|end|direction|classDef|class|style|linkStyle|click|TB|TD|BT|LR|RL)\b)"),
				"#569cd6");
			tint(QRegularExpression(R"((?:-->|---|==>|-.->|<--|--|==|[\[\]{}()|]))"), "#5aa4ae");
			tint(QRegularExpression(R"re("[^"]*"|'[^']*'|\|[^|]*\|)re"), "#ce9178");
			tint(QRegularExpression(R"(%%.*$)"), "#6a9955");
		}
		void highlightTokens(const QString &text, int state, int id, const QTextCharFormat &base)
		{
			if (id > 3 || text.size() > 65536)
				return;
			auto paint = [&](int begin, int length, QColor color)
			{
				auto fmt = base;
				fmt.setForeground(theme::ink(color, light));
				setFormat(begin, length, fmt);
			};
			int pos = 0;
			if (id == 1 && (state & 16))
			{
				int close = text.indexOf("*/");
				pos = close < 0 ? int(text.size()) : close + 2;
				paint(0, pos, QColor("#6A9955"));
				if (close < 0)
					return;
				setCurrentBlockState(state &= ~16);
			}
			const TSLanguage *langs[] = {nullptr, tree_sitter_cam_cpp(), tree_sitter_cam_python(),
										 tree_sitter_cam_javascript()};
			if (!ts_parser_set_language(parser, langs[id]))
				return;
			auto bytes = text.mid(pos).toUtf8();
			auto tree = ts_parser_parse_string(parser, nullptr, bytes.constData(), bytes.size());
			if (!tree)
				return;
			auto root = ts_tree_root_node(tree);
			int offset = 0;
			for (unsigned i = 0; i < ts_node_child_count(root); ++i)
			{
				auto n = ts_node_child(root, i);
				int start = ts_node_start_byte(n), end = ts_node_end_byte(n);
				auto advance = [&](int to)
				{
					while (offset < to)
					{
						auto b = static_cast<unsigned char>(bytes[offset++]);
						if ((b & 192) != 128)
							pos += 1 + (b >= 240);
					}
				};
				advance(start);
				int begin = pos;
				advance(end);
				QByteArrayView kind(ts_node_type(n));
				if (id == 1)
				{
					if (kind == "punctuation" && QStringView(text).mid(begin, 2) == u"/*")
					{
						paint(begin, text.size() - begin, QColor("#6A9955"));
						setCurrentBlockState(state | 16);
						break;
					}
				}
				paint(begin, pos - begin, tokenColor(id, kind, text.mid(begin, pos - begin), text, begin, pos));
			}
			ts_tree_delete(tree);
			if (id == 1)
			{
				static const QRegularExpression include(R"(^\s*#\s*include\s*(<[^>]+>))");
				auto path = include.match(text);
				if (path.hasMatch() &&
					format(path.capturedStart(1)).foreground().color() != theme::ink(QColor("#6A9955"), light))
					paint(path.capturedStart(1), path.capturedLength(1), QColor("#CE9178"));
			}
		}
	};
}
