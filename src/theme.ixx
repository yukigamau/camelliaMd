module;
#include <QtWidgets/QtWidgets>

export module cam.ui:theme;

export {
	// Qinglan tokens and their light-paper counterparts.
	namespace theme
	{
		inline bool followsSystem(const QSettings &prefs)
		{
			return prefs.value("view/followSystem", !prefs.contains("view/light")).toBool();
		}
		inline bool systemLight()
		{
			const auto scheme = qApp->styleHints()->colorScheme();
			return scheme == Qt::ColorScheme::Light ||
				   (scheme == Qt::ColorScheme::Unknown && qApp->palette().window().color().lightness() >= 128);
		}
		inline bool lightMode(const QSettings &prefs)
		{
			return followsSystem(prefs) ? systemLight() : prefs.value("view/light").toBool();
		}
		inline const QColor rose("#f486a5");
		inline const QHash<QString, QString> lightColors{
			{"#000000", "#ffffff"}, {"#ffffff", "#243342"}, {"#141414", "#f3f6fa"}, {"#383838", "#cbd5e1"},
			{"#303030", "#e4edf8"}, {"#344d68", "#c9e0ff"}, {"#9a9a9a", "#617080"}, {"#66ccff", "#13578a"},
			{"#88abda", "#245fa5"}, {"#5aa4ae", "#006d78"}, {"#5da39d", "#20766a"}, {"#4994c4", "#1066aa"},
			{"#f0a1a8", "#a23250"}, {"#41b349", "#217139"}, {"#b0a4e3", "#7853a0"}, {"#6a9955", "#008000"},
			{"#ce9178", "#a31515"}, {"#b5cea8", "#098658"}, {"#c586c0", "#af00db"}, {"#569cd6", "#0000ff"},
			{"#4ec9b0", "#2b91af"}, {"#dcdcaa", "#795e26"}, {"#9cdcfe", "#001080"}};
		inline QColor ink(QColor c, bool light)
		{
			if (!light)
				return c;
			auto it = lightColors.constFind(c.name());
			return it == lightColors.cend() ? c : QColor(it.value());
		}
		inline QString style(QString s, bool light, bool markup = false)
		{
			if (!light)
				return s;
			bool tag = !markup;
			for (int i = 0; i < s.size(); ++i)
			{
				if (markup && s[i] == '<')
					tag = true;
				if (markup && s[i] == '>')
					tag = false;
				if (tag && s[i] == '#')
				{
					auto it = lightColors.constFind(s.mid(i, 7));
					if (it != lightColors.cend())
					{
						s.replace(i, 7, it.value());
						i += 6;
					}
				}
			}
			return s;
		}
	} // namespace theme
}
