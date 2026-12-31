module;
#include <QtWidgets/QtWidgets>
#include <filesystem>

export module cam.ui:window;
import cam.document;
export import :editor;
export import :reading;
export import :caption;
import :toolbar;
import :outline;
import :preferences;

export {
	bool exportMarkdown(const QString &target, int mode, const QString &path, const QString &markdown,
						const appearance::Styles &styles);
	class Window final : public QMainWindow
	{
		struct Commands
		{
			QToolBar *bar = nullptr;
			Outline *outline = nullptr;
			QHash<QAction *, toolbar::Symbol> symbols;
			QAction *settings = nullptr, *blank = nullptr, *sample = nullptr, *saveAs = nullptr;
			QAction *marks = nullptr, *dark = nullptr, *light = nullptr;
		} commands;
		void loadProfile(QString ini);
		void setupFrame(const QSettings &config);
		void setupAutosave(const QSettings &config);
		void setupWorkspace(const QSettings &config);
		void openLinkedDocument(const QString &fileName);
		void setupStatus();
		void setupSearch();
		void setupFileActions();
		void setupEditingActions(const QSettings &config);
		void setupThemeActions(const QSettings &config);
		void applyTheme(bool isLight, bool reload = true);
		void showPreferences(int section);
		void configurePreferences(appearance::Preferences *page, bool original);
		void bindPreferenceFiles(appearance::Preferences *page);
		void bindPreview(appearance::Preferences *page);
		void previewAppearance(appearance::Preferences *page);
		void savePreferences(appearance::Preferences *page, const std::function<void()> &closePage);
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
