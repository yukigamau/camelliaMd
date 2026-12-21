#include <filesystem>
#include <QtWidgets/QtWidgets>
#include <md4c.h>

import cam.ui;
import cam.document;
import cam.markdown;

int main(int argc,char** argv) {
    QApplication app(argc,argv);
    installResources(app);
    app.setApplicationName("camelliaMd");
    app.setApplicationVersion("0.1.23");
    app.setFont(ui::font());
    Window window;
    if(app.arguments().size()>1) window.load(QFileInfo(app.arguments()[1]).absoluteFilePath());
    else window.findChild<QAction*>("settings")->trigger();
    window.show();
    return app.exec();
}
