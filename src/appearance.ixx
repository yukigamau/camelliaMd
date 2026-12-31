module;
#include <QtWidgets/QtWidgets>
#include <optional>

export module cam.ui:appearance;
export import :theme;

export {
	namespace appearance
	{
		enum Role
		{
			Body,
			H1,
			H2,
			H3,
			H4,
			H5,
			H6,
			Quote,
			List,
			Strong,
			Emphasis,
			Both,
			Strike,
			Link,
			Inline,
			Code,
			Header,
			Cell,
			Count
		};
		struct Spec
		{
			const char *key, *title, *color;
			bool bold = false, italic = false;
		};
		inline constexpr Spec specs[Count] = {{"body", "正文", "#ffffff"},
											  {"h1", "一级标题", "#66ccff", true},
											  {"h2", "二级标题", "#88abda", true},
											  {"h3", "三级标题", "#5aa4ae", true},
											  {"h4", "四级标题", "#5da39d", true},
											  {"h5", "五级标题", "#f0a1a8", true},
											  {"h6", "六级标题", "#9a9a9a", true},
											  {"quote", "引用", nullptr},
											  {"list", "列表", nullptr},
											  {"strong", "加粗", "#f0a1a8", true},
											  {"em", "斜体", "#41b349", false, true},
											  {"both", "粗斜体", "#b0a4e3", true, true},
											  {"strike", "删除线", "#9a9a9a"},
											  {"link", "链接", "#4994c4"},
											  {"inline", "行内代码", "#5aa4ae"},
											  {"code", "代码块", "#ffffff"},
											  {"th", "表头", "#88abda", true},
											  {"td", "表格正文", nullptr}};
		struct Style
		{
			QString family;
			QColor color;
			std::optional<bool> bold, italic;
			double points = -1;
			int fontSource = -1; // -1 legacy, 0 explicit, 1 body, 2 UI
			bool operator==(const Style &) const = default;
			QFont font(QFont base) const
			{
				if (!family.isEmpty())
					base.setFamily(family);
				if (bold)
					base.setBold(*bold);
				if (italic)
					base.setItalic(*italic);
				return base;
			}
		};
		using Styles = QHash<int, Style>;
		inline double pointSize(const Styles &styles, int role)
		{
			static constexpr double defaults[] = {12, 22, 18, 16, 15, 14, 13};
			auto size = styles.value(role).points;
			if (size >= 5 && size <= 144)
				return size;
			if (role == Body)
				return 12;
			return size < 0 && role <= H6 ? defaults[role] : pointSize(styles, Body);
		}
		inline int fontSource(const Style &s, int role)
		{
			if (s.fontSource >= 0)
				return role == Body && s.fontSource == 1 ? 2 : s.fontSource;
			return s.family.isEmpty() ? (role == Body ? 2 : 1) : 0;
		}
		inline Styles resolve(Styles values, QString ui)
		{
			auto body = values.value(Body);
			QString bodyFamily = fontSource(body, Body) == 2 || body.family.isEmpty() ? ui : body.family;
			for (int i = 0; i < Count; ++i)
			{
				auto &s = values[i];
				int mode = fontSource(s, i);
#if defined(Q_OS_LINUX) || defined(CAM_HARMONY_UI)
				if (!s.family.isEmpty() && !QFontDatabase::hasFamily(s.family))
					s.family = ui;
				if (!QFontDatabase::hasFamily(bodyFamily))
					bodyFamily = ui;
#endif
				if (mode == 1)
					s.family = bodyFamily;
				else if (mode == 2)
					s.family = ui;
			}
			return values;
		}
		inline bool exportStyles(const QString &file, const Styles &values)
		{
			QJsonObject rows;
			for (auto it = values.begin(); it != values.end(); ++it)
			{
				const auto &s = it.value();
				QJsonObject row;
				row["points"] = s.points;
				if (!s.family.isEmpty())
					row["font"] = s.family;
				if (s.color.isValid())
					row["color"] = s.color.name();
				if (s.bold)
					row["bold"] = *s.bold;
				if (s.italic)
					row["italic"] = *s.italic;
				if (s.fontSource >= 0)
					row["fontSource"] = s.fontSource;
				rows[specs[it.key()].key] = row;
			}
			QSaveFile out(file);
			auto bytes = QJsonDocument(QJsonObject{{"format", "camellia.styles.1"}, {"roles", rows}}).toJson();
			return out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit();
		}
		inline bool importStyles(const QString &file, Styles &values)
		{
			QFile input(file);
			if (!input.open(QIODevice::ReadOnly) || input.size() > 1048576)
				return false;
			auto data = QJsonDocument::fromJson(input.readAll()).object();
			if (data["format"] != "camellia.styles.1" || !data["roles"].isObject())
				return false;
			Styles next;
			auto rows = data["roles"].toObject();
			for (int i = 0; i < Count; ++i)
			{
				auto val = rows.take(specs[i].key);
				if (val.isUndefined())
					continue;
				if (!val.isObject())
					return false;
				const auto row = val.toObject();
				Style s;
				s.points = row["points"].toDouble(-1);
				s.family = row["font"].toString();
				s.color = QColor(row["color"].toString());
				if ((row.contains("color") && !s.color.isValid()) || (row.contains("font") && !row["font"].isString()))
					return false;
				for (auto key : {"bold", "italic"})
					if (row.contains(key) && !row[key].isBool())
						return false;
				if (row.contains("bold"))
					s.bold = row["bold"].toBool();
				if (row.contains("italic"))
					s.italic = row["italic"].toBool();
				if (row.contains("fontSource"))
				{
					s.fontSource = row["fontSource"].toInt(-1);
					if (s.fontSource < 0 || s.fontSource > 2)
						return false;
				}
				next.insert(i, s);
			}
			if (!rows.isEmpty())
				return false;
			values = next;
			return true;
		}
		inline QString group(bool light)
		{
			return light ? "stylesLight" : "stylesDark";
		}
		inline Styles load(const QString &path, bool light)
		{
			QSettings ini(path, QSettings::IniFormat);
			ini.beginGroup(group(light));
			Styles result;
			for (int i = 0; i < Count; ++i)
			{
				if (!ini.contains(specs[i].key))
					continue;
				const auto v = ini.value(specs[i].key).toStringList();
				if (v.size() < 4 || v.size() > 6)
					continue;
				Style s;
				s.family = v[0];
				s.color = QColor(v[1]);
				if (!v[2].isEmpty())
					s.bold = v[2] == "1";
				if (!v[3].isEmpty())
					s.italic = v[3] == "1";
				if (v.size() >= 5)
					s.fontSource = v[4].toInt();
				if (v.size() == 6)
					s.points = v[5].toDouble();
				result.insert(i, s);
			}
#ifndef CAM_HARMONY_UI
			// New default body typeface: KaiTi (楷体). An explicit saved body style
			// (including 同界面) still wins.
			if (!result.contains(Body) && QFontDatabase::hasFamily("KaiTi"))
			{
				Style s;
				s.family = "KaiTi";
				s.fontSource = 0;
				result.insert(Body, s);
			}
#endif
			return result;
		}
		inline bool save(const QString &path, bool light, const Styles &styles)
		{
			QSettings ini(path, QSettings::IniFormat);
			ini.beginGroup(group(light));
			ini.remove("");
			auto flag = [](std::optional<bool> v) -> QString
			{
				return v ? (*v ? "1" : "0") : "";
			};
			for (auto it = styles.cbegin(); it != styles.cend(); ++it)
			{
				const auto &s = it.value();
				ini.setValue(specs[it.key()].key,
							 QStringList{s.family, s.color.isValid() ? s.color.name() : QString(), flag(s.bold),
										 flag(s.italic), QString::number(s.fontSource), QString::number(s.points)});
			}
			ini.sync();
			return ini.status() == QSettings::NoError;
		}
	} // namespace appearance
}
