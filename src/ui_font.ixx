module;
#include <QtWidgets/QtWidgets>

export module cam.ui:ui_font;

export {
	namespace ui
	{
#ifdef CAM_HARMONY_UI
		// Capture the platform font before applying any saved application override.
		inline QFont deviceFont()
		{
			if (qApp->property("camPhone").toBool())
				return QApplication::font();
			static const QFont platform = QApplication::font();
			return platform;
		}
#endif
		inline QString defaultFamily()
		{
#ifdef CAM_HARMONY_UI
			return deviceFont().family();
#else
#ifdef Q_OS_LINUX
			for (auto face : {"Noto Sans CJK SC", "WenQuanYi Micro Hei", "Ubuntu"})
				if (QFontDatabase::hasFamily(face))
					return face;
#endif
			static const QString family = QFontDatabase::hasFamily("Microsoft YaHei UI")
											  ? QString("Microsoft YaHei UI")
											  : QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
			return family;
#endif
		}
		inline QFont font(QString family = {})
		{
#ifdef CAM_HARMONY_UI
			auto result = deviceFont();
			if (!family.isEmpty() && QFontDatabase::hasFamily(family))
				result.setFamily(family);
			return result;
#else
			if (family.isEmpty() || !QFontDatabase::hasFamily(family))
				family = defaultFamily();
			QFont result(family, 10);
			if (family != defaultFamily())
				result.setFamilies({family, defaultFamily()});
			return result;
#endif
		}
		// Stylesheets and native Qt classes can keep an explicit family even after
		// QApplication::setFont. Preserve local size and weight, replacing only the family.
		inline void refresh(QWidget *root, const QFont &face)
		{
			for (auto widget : root->findChildren<QWidget *>())
			{
				if (widget->inherits("QPlainTextEdit") || widget->property("ownTypeface").toBool())
					continue;
				auto current = widget->font();
				if (current.families() == face.families())
					continue;
				current.setFamilies(face.families());
				widget->setFont(current);
			}
		}
		inline void applyFont(QWidget *window, const QString &family)
		{
			const auto face = font(family);
			// App defaults also reach widgets created later and independent popups.
			if (qApp->font() != face)
				QApplication::setFont(face);
			QToolTip::setFont(face);
			window->setFont(face);
			refresh(window, face);
		}
	} // namespace ui
}
