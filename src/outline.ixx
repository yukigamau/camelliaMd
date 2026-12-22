module;
#include <QtWidgets/QtWidgets>

export module cam.ui:outline;
export import :editor;
export import :files_view;

export {
class Outline final:public QWidget {
    struct Heading {
        int row,level,lines,parent=-1,end=0;
        QString label;
        QTreeWidgetItem* item=nullptr;
    };
    Editor* edit;
    QTreeWidget* tree;
    QToolButton* top;
    QTimer refresh;
    QList<Heading> heads;
    int depth=6;
    int sibling(int index,int delta) const;
    void go(int row);
    void selectCurrent();
    void menuAt(QPoint pos);
    void change(int index,QChar key);
    void expandLevels();
public:
    FilesView* files;
    std::function<void()> newWindow;
    explicit Outline(Editor* editor);
    void rebuild();
};
}
