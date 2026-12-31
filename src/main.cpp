#include <filesystem>
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>
#include <md4c.h>

import cam.ui;
import cam.document;
import cam.markdown;

int main(int argc, char **argv)
{
	QApplication app(argc, argv);
	
	app.setApplicationName("camelliaMd");
	app.setApplicationVersion(CAM_VERSION);
	QDir root(app.applicationDirPath());
    if(root.exists("installed.ini")) root=QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    QSettings prefs(root.filePath("data/settings/camelliaMd.ini"),QSettings::IniFormat);
    locale_ui::initialize(locale_ui::choose(prefs.value("view/language").toString()));
    installResources(app);
    app.setFont(ui::font());
	Window window;
	if (app.arguments().size() > 1)
		window.load(QFileInfo(app.arguments()[1]).absoluteFilePath());
	else
		window.findChild<QAction *>("settings")->trigger();
	window.show();
	return app.exec();
}
