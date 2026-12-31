module;
#include <QtWidgets/QtWidgets>
#include <QtNetwork/QtNetwork>

export module cam.ui:editor;
export import :appearance;
export import :backdrop;
export import :highlight;
export import :path_choices;
export import :editing;

export {

	class PaperLayout final : public QPlainTextDocumentLayout
	{
	  public:
		using QPlainTextDocumentLayout::QPlainTextDocumentLayout;
		QHash<int, int> extra;
		int insetRow = -1, inset = 0;
		qreal lineScale = 1.0, indentWidth = 0;
		void indent(const QTextBlock &b) const
		{
			auto tl = b.layout();
			if (!tl->lineCount() || !tl->preeditAreaText().isEmpty())
				return;
			auto l = tl->lineAt(0);
			auto margin = document()->documentMargin();
			auto width = l.width() + l.x() - margin;
			static const QRegularExpression skip(
				R"(^\s*(?:>|#|[-+*]\s|\d+[.)]\s|[①-⑳㉑-㉟㊱-㊿]|\||\$\$|\\\[|\x60{3}|~~~))");
			qreal shift =
				indentWidth && b.userState() <= 0 && b.previous().userState() <= 0 && !skip.match(b.text()).hasMatch()
					? qMin(indentWidth, qMax(0., width - 12))
					: 0;
			if (qAbs(l.x() - margin - shift) < .1)
				return;
			tl->beginLayout();
			qreal y = 0;
			for (int i = 0;; ++i)
			{
				auto line = tl->createLine();
				if (!line.isValid())
					break;
				auto dx = i ? 0. : shift;
				line.setLineWidth(qMax(1., width - dx));
				line.setPosition({margin + dx, y});
				y += line.height();
			}
			tl->endLayout();
			auto block = b;
			block.setLineCount(tl->lineCount());
		}
		// QPlainTextDocumentLayout ignores QTextBlockFormat::lineHeight. Spread
		// the lines ourselves so source-mode text keeps the same line spacing as
		// rendered paragraphs. The trailing gap of each block is added here too.
		void scaleLines(const QTextBlock &b, QRectF &r) const
		{
			if (lineScale <= 1.0001)
				return;
			auto *tl = b.layout();
			const int n = tl->lineCount();
			if (n <= 0)
				return;
			qreal y = 0;
			for (int i = 0; i < n; ++i)
			{
				auto line = tl->lineAt(i);
				line.setPosition(QPointF(line.x(), y));
				y += line.height() +
					 qMin(line.height(), QFontMetricsF(document()->defaultFont()).height()) * (lineScale - 1.);
			}
			if (y > r.height())
				r.setHeight(y);
		}
		qreal baseHeight(const QTextBlock &b) const
		{
			auto r = QPlainTextDocumentLayout::blockBoundingRect(b);
			indent(b);
			r = QPlainTextDocumentLayout::blockBoundingRect(b);
			scaleLines(b, r);
			return r.height();
		}
		QRectF blockBoundingRect(const QTextBlock &b) const override
		{
			auto r = QPlainTextDocumentLayout::blockBoundingRect(b);
			indent(b);
			r = QPlainTextDocumentLayout::blockBoundingRect(b);
			scaleLines(b, r);
			r.setHeight(
				qMax(0., r.height() + extra.value(b.blockNumber()) - (b.blockNumber() == insetRow ? inset : 0)));
			return r;
		}
	};

	class Editor final : public QPlainTextEdit
	{
		struct Preview
		{
			QImage image;
			int first = 0, last = 0;
			std::shared_ptr<QTextDocument> rich;
		};
		PaperLayout *paper;
		QLineEdit *cell = nullptr;
		QToolButton *insertRow = nullptr, *insertColumn = nullptr;
		int gridStart = -1, gridRow = 0, gridColumn = 0;
		bool editingCell = false;
		void openCell(int first, int row, int column);
		void closeCell();
		void positionCell();
		void addCell(bool column);
		void removeCell(bool column);
		QToolButton *deleteRow = nullptr, *deleteColumn = nullptr;
		QHash<QString, QTextBlock> definitions;
		QTextBlock referenceAt(QTextCursor cursor) const;
		void jumpTo(QTextBlock target);
		void openLink(const QString &href);
		int verticalX = -1;
		bool movingVertically = false;
		bool eventFilter(QObject *, QEvent *) override;
		Highlight *highlight;
		PathChoices *choices;
		void focusOutEvent(QFocusEvent *) override;
		bool continueMarkup();
		void setHeadingLevel(int level);
		void selectCodeOrDocument();
		void moveVertical(QKeyEvent *event);
		void moveHorizontal(QKeyEvent *event);
		bool handlePreviewKey(QKeyEvent *event);
		void insertTab();
		void handleTextKey(QKeyEvent *event);
		void insertLineBreak(bool paragraph);
		void drawQuotes(QPainter &);
		void activeMath();
		void paintInline(QPainter &, QTextBlock, QPointF);
		bool light = false;
		bool dirtyProjection = false;
		bool handlingIme = false;
		bool showBreaks = false;
		void keyPressEvent(QKeyEvent *) override;
		void drawBreak(QPainter &, const QTextBlock &, QPointF origin);
		void inputMethodEvent(QInputMethodEvent *) override;
		appearance::Styles styles;
		void applyFonts();
		int zoom = 100, wheelRemainder = 0;
		void wheelEvent(QWheelEvent *) override;
		QHash<int, Preview> previews;
		QHash<int, QToolButton *> copyButtons;
		QHash<int, QString> scripts, scriptResults;
		void previewScript(int line);
		struct CodeFrame
		{
			int first, last;
		};
		QList<CodeFrame> frames;
		void drawFrames(QPainter &painter);
		void positionButtons(const QHash<int, int> &fences);
		void updateTabStops();
		QCache<QString, QImage> images{24576};
		QQueue<QString> jobs;
		QSet<QString> failed;
		QProcess worker;
		QString running;
		QString base;
		QTimer timeout, refresh;
		bool projecting = false;
		void schedule();
		void pump();
		void finished(bool ok, QImage im = {});
		QImage fetch(const QString &key);
		QSet<int> collapsedHeads, foldedBlocks;
		void drawCollapse(QPainter &);
		QNetworkAccessManager *net = nullptr;
		QHash<QString, QImage> remoteImages;
		QSet<QString> remoteRequested, remoteFailed;
		void requestRemoteImage(const QString &source);
		struct Paragraph;
		struct ProjectionPass;
		static void normalizeVideo(QString &source);
		QString referenceSuffix(const QString &source) const;
		void indexReferences();
		void collectFoldedBlocks();
		QHash<int, int> listWidths() const;
		void placePreview(Preview &p, const QTextBlock &b, const QString &s, int n, int width,
						  QHash<int, int> &extra, QList<QTextEdit::ExtraSelection> &hidden);
		void reserveFrameSpace(int first, QHash<int, int> &extra);
		Preview paragraph(QString source, int width, int number = -1, int digits = 0);
		void paintEvent(QPaintEvent *) override;
		void changeEvent(QEvent *) override;
		void resizeEvent(QResizeEvent *) override;
		void mousePressEvent(QMouseEvent *) override;
		void mouseMoveEvent(QMouseEvent *) override;
		void mouseReleaseEvent(QMouseEvent *) override;
		bool boxDrag = false, boxMode = false, restoreRendered = false;
		struct BoxRange
		{
			QTextCursor cursor;
			int padding = 0;
		};
		QList<BoxRange> boxRanges, boxBefore;
		QPoint boxAnchor;
		int boxRow = 0;
		void cancelBox();
		void startBox(QMouseEvent *);
		void paintBox(QPainter &);
		void boxTo(QPoint pos);
		void showBox();
		bool boxKey(QKeyEvent *);
		void replaceBox(QString text, int remove = 0);
		bool selectionKey(QKeyEvent *);
		QHash<int, QToolButton *> runButtons;
		QString codeText(int start, int end) const;
		void runCode(int start, int end, QString lang);
		QScrollBar *edgeBar = nullptr;
		QVector<int> rowY;
		bool scrolling = false;
		int scrollInset = 0;
		void updateScroll();
		void scrollPixels(int);

		void contextMenuEvent(QContextMenuEvent *) override;
		void insertImagePath(QString path);
		void exportAt(QTextBlock block);
		void normalizeLists(QTextCursor &cursor);

	  public:
		void insertFromMimeData(const QMimeData *) override;
		bool canInsertFromMimeData(const QMimeData *) const override;
		bool doubleBreak = true, literalTab = true;
		double lineSpacing = 1;
		void setLineSpacing(double value);
		bool firstIndent = false;
		int pixelPosition() const
		{
			return edgeBar ? edgeBar->value() : 0;
		}
		void restorePosition(int y)
		{
			project();
			if (edgeBar)
				scrollPixels(qBound(0, y, edgeBar->maximum()));
		}
		std::function<void(QString)> openMarkdown;
		QString linkAt(QPoint pos) const;
		bool imageInSameFolder = false;
		QString imageFolder = ".images";
		std::function<bool()> ensureSaved;
		void bindEdge(QScrollBar *bar);
		void insertFormula();
		void convertTabs(int operation);
		void convertFormulaMarks();
		const QString &basePath() const
		{
			return base;
		}
		bool sourceMode() const
		{
			return highlight->sourceMode;
		}
		Backdrop *backdrop = nullptr;
		QTextBlock topBlock() const
		{
			return firstVisibleBlock();
		}
		explicit Editor(QWidget *parent = nullptr);
		~Editor() override;
		void project();
		void setAppearance(bool value, const appearance::Styles &values);
		void setZoom(int percent);
		void selectVisualLine(int y);
		void setShowBreaks(bool enabled);
		void setSourceMode(bool enabled);
		const appearance::Styles &componentStyles() const
		{
			return styles;
		}
		bool isLight() const
		{
			return light;
		}
		int zoomPercent() const
		{
			return zoom;
		}
		std::function<void(int)> zoomChanged;
		void setBase(const QString &path)
		{
			base = path;
		}
		bool idle() const
		{
			return jobs.isEmpty() && running.isEmpty() && !refresh.isActive();
		}
		QString previewText(int line) const
		{
			auto item = previews.value(line);
			return item.rich ? item.rich->toPlainText() : QString();
		}
		bool rendered(int line) const
		{
			return previews.contains(line);
		}
		int activeFormulas() const
		{
			return highlight->equations.size();
		}
		int errors() const
		{
			return failed.size();
		}
		int renderedImages() const
		{
			return images.size();
		}
	};
}
