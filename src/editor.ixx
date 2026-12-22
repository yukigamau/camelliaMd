module;
#include <QtWidgets/QtWidgets>

export module cam.ui:editor;
export import :appearance;
export import :backdrop;
export import :highlight;
export import :path_choices;
export import :editing;

export {

class PaperLayout final : public QPlainTextDocumentLayout {
public:
    using QPlainTextDocumentLayout::QPlainTextDocumentLayout;
    QHash<int,int> extra;
    QRectF blockBoundingRect(const QTextBlock& b) const override {
        auto r=QPlainTextDocumentLayout::blockBoundingRect(b);
        r.setHeight(r.height()+extra.value(b.blockNumber()));
        return r;
    }
};

class Editor final : public QPlainTextEdit {
    struct Preview {
        QImage image;
        int first=0, last=0;
        std::shared_ptr<QTextDocument> rich;
    };
    PaperLayout* paper;
    QLineEdit* cell=nullptr;
    QToolButton *insertRow=nullptr,*insertColumn=nullptr;
    int gridStart=-1,gridRow=0,gridColumn=0;
    bool editingCell=false;
    void openCell(int first,int row,int column);
    void closeCell();
    void positionCell();
    void addCell(bool column);
    bool eventFilter(QObject*,QEvent*) override;
    Highlight* highlight;
    PathChoices* choices;
    void focusOutEvent(QFocusEvent*) override;
    bool continueMarkup();
    void drawQuotes(QPainter&);
    void activeMath();
    void paintInline(QPainter&,QTextBlock,QPointF);
    bool light=false;
    bool dirtyProjection=false;
    bool handlingIme=false;
    bool showBreaks=false;
    void keyPressEvent(QKeyEvent*) override;
    void drawBreak(QPainter&,const QTextBlock&,QPointF origin);
    void inputMethodEvent(QInputMethodEvent*) override;
    appearance::Styles styles;
    void applyFonts();
    int zoom=100, wheelRemainder=0;
    void wheelEvent(QWheelEvent*) override;
    QHash<int,Preview> previews;
    QHash<int,QToolButton*> copyButtons;
    QHash<int,QString> scripts,scriptResults;
    void previewScript(int line);
    struct CodeFrame { int first, last; };
    QList<CodeFrame> frames;
    void drawFrames(QPainter& painter);
    void positionButtons(const QHash<int,int>& fences);
    void updateTabStops();
    QCache<QString,QImage> images{24576};
    QQueue<QString> jobs;
    QSet<QString> failed;
    QProcess worker;
    QString running;
    QString base;
    QTimer timeout, refresh;
    bool projecting=false;
    void schedule();
    void pump();
    void finished(bool ok);
    QImage fetch(const QString& key);
    Preview paragraph(QString source,int width,int number=-1,bool indentFirst=true);
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void insertImagePath(QString path);
    void exportAt(QTextBlock block);
    void normalizeLists(QTextCursor& cursor);
public:
    void insertFromMimeData(const QMimeData*) override;
    bool canInsertFromMimeData(const QMimeData*) const override;
    bool doubleBreak=true, literalTab=true;
    bool imageInSameFolder=false;
    QString imageFolder="images";
    std::function<bool()> ensureSaved;
    void insertFormula();
    void convertTabs(int operation);
    void convertFormulaMarks();
    const QString& basePath() const{return base;}
    bool sourceMode() const{return highlight->sourceMode;}
    Backdrop* backdrop=nullptr;
    QTextBlock topBlock() const{return firstVisibleBlock();}
    explicit Editor(QWidget* parent=nullptr);
    ~Editor() override;
    void project();
    void setAppearance(bool value,const appearance::Styles& values);
    void setZoom(int percent);
    void setShowBreaks(bool enabled);
    void setSourceMode(bool enabled);
    const appearance::Styles& componentStyles() const {return styles;}
    bool isLight() const {return light;}
    int zoomPercent() const {return zoom;}
    std::function<void(int)> zoomChanged;
    void setBase(const QString& path){base=path;}
    bool idle() const {return jobs.isEmpty()&&running.isEmpty()&&!refresh.isActive();}
    QString previewText(int line) const {
        auto item=previews.value(line);
        return item.rich?item.rich->toPlainText():QString();
    }
    bool rendered(int line) const {return previews.contains(line);}
    int activeFormulas() const {return highlight->equations.size();}
    int errors() const {return failed.size();}
    int renderedImages() const {return images.size();}
};
}
