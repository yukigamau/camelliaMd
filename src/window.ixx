module;
#include <QtWidgets/QtWidgets>
#include <filesystem>

export module cam.ui:window;
import cam.document;
export import :editor;
export import :reading;
export import :caption;

export {
	class Window final : public QMainWindow
	{
		cam::Document file;
		QString path, historyFile, settingsPath, profileOverride;
		struct Shared
		{
			QList<Window *> views;
			bool syncing = false;
		};
		std::shared_ptr<Shared> session = std::make_shared<Shared>();
		void detachSession();
		void broadcastChange(int pos, int removed, int added);
		void broadcastSaved();
		Window *newWindow(bool same = false);
		bool hasDocument() const;
		bool countMarkup = false, readOnlyView = false;
		QToolButton *words = nullptr;
		QTimer countTimer;
		void updateWordCount();
		QToolButton *encodingButton;
		void populateInformation(QWidget *);
		void pickEncoding(int mode = 0);
		void changeEncoding(cam::Encoding, bool reopen);
		void moveDocument(bool carry, bool copy);
		void updateAccess();
		void buildStatusBar();
		QListWidget *encodingList = nullptr;
		QString savedSearch, savedHint;
		void endPicker();
		void acceptEncoding();
		void filterEncoding();
		Reading history;
		Backdrop background;
		bool autoResume = false;
		Caption *caption = nullptr;
		QTimer autosave, searchDelay;
		void saveAutomatically();
		void findText(int direction);
		bool nativeEvent(const QByteArray &, void *, qintptr *) override;
		QPushButton *welcome = nullptr;
		QWidget *regions[4]{};
		bool eventFilter(QObject *, QEvent *) override;
		void remember();
		void resumeReading();
		void paintEvent(QPaintEvent *) override;
		void resizeEvent(QResizeEvent *) override;
		QLabel *position;
		QLabel *name;
		void status();
		void toggleStyle(const QString &tag);
		bool confirm();
		void closeEvent(QCloseEvent *) override;
		void keyPressEvent(QKeyEvent *) override;

	  public:
		Editor *edit;
		explicit Window(QString ini = {});
		~Window() override;
		bool load(const QString &target, cam::Encoding codec = cam::Encoding::Auto);
		bool save(QString target);
		bool exportDocument(const QString &target, int mode);
		bool exportHtml(const QString &target);
		bool relocate(QString destination, bool carry, bool copy);
		QString source() const;
	};
}
