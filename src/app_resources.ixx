module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>
#ifdef _WIN32
#include <qt_windows.h>
#endif

export module cam.ui:app_resources;

export {
	inline void installResources(QApplication &app)
	{
		auto translator = new QTranslator(&app);
		if (translator->load(app.applicationDirPath() + "/qtbase_" + locale_ui::language() + ".qm"))
			app.installTranslator(translator);
		auto loadIcon = [](int id)
		{
#ifdef _WIN32
			QIcon icon;
			for (int size : {16, 24, 32, 48, 64, 128, 256})
			{
				auto h = static_cast<HICON>(
					LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(id), IMAGE_ICON, size, size, 0));
				if (!h)
					continue;
				icon.addPixmap(QPixmap::fromImage(QImage::fromHICON(h)));
				DestroyIcon(h);
			}
			return icon;
#else
			return QIcon(qApp->applicationDirPath() + (id == 1 ? "/camellia.ico" : "/camellia-file.ico"));
#endif
		};
		app.setWindowIcon(loadIcon(1));
		app.setProperty("markdownIcon", loadIcon(2));
	}
	inline bool isMarkdownFile(const QString &path)
	{
		static const QStringList suffixes = {"md",	  "markdown", "mdown", "mkdn", "mkd", "mdwn",
											 "mdtxt", "mdtext",	  "mdx",   "rmd",  "qmd"};
		return suffixes.contains(path.section('.', -1).toLower());
	}
	inline QIcon markdownIcon()
	{
		return qApp->property("markdownIcon").value<QIcon>();
	}
}
