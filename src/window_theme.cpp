module;
#include "hash_equal.h"
#include <QtWidgets/QtWidgets>

module cam.ui;

namespace
{
	QString windowSheet(bool isLight, const QColor &accent, bool hasImage)
	{
		return theme::style(R"(
        QWidget#caption {background:#141414;}
        QWidget#caption QLabel,QWidget#caption QCheckBox,QWidget#caption QToolButton {color:#ffffff;background:transparent;}
        QWidget#caption QToolButton:hover,QWidget#caption QToolButton#maximize[snapHover="true"] {background:#383838;}
        QWidget#caption QToolButton#minimize,QWidget#caption QToolButton#maximize,QWidget#caption QToolButton#closeWindow {
            font-family:"Segoe MDL2 Assets";font-size:11px;border-radius:0;padding:0;}
        QWidget#caption QToolButton#closeWindow:hover {background:#c42b1c;color:white;}
        QLineEdit#search {border:1px solid #383838;border-radius:5px;color:#ffffff;background:#303030;padding:1px 5px;}
        QWidget#outline {background:#141414;border:1px solid #383838;}
        QPushButton#welcome {background:transparent;color:#ffffff;border:1px solid #9a9a9a;text-align:left;padding:12px;}
        QWidget#preferences QTreeWidget#recentFiles {border:none;outline:none;}
        QWidget#preferences QHeaderView,QWidget#preferences QHeaderView QWidget {background:transparent;}
        QWidget#preferences QHeaderView::section {background:transparent;color:#9a9a9a;padding:8px;border:none;border-bottom:1px solid #383838;}
        QTabBar::tab {padding:8px 14px;background:transparent;color:#ffffff;border-bottom:3px solid transparent;}
        QTabBar::tab:hover:!selected {border-bottom-color:#9a9a9a;}
        QWidget#outline QLabel,QWidget#outline QListWidget,QToolButton#newWindow {color:#ffffff;}
        QTreeWidget#headings {background:#141414;color:#ffffff;border:none;outline:none;}
        QToolButton#preface {background:#303030;color:#88abda;padding:2px;font-size:16px;}
        QWidget#preferences, QWidget#preferences QWidget {background:#141414;color:#ffffff;}
        QWidget#preferences {border-top:1px solid #383838;}
        QWidget#preferences QWidget#side, QWidget#preferences QListWidget {background:#141414;border:none;outline:none;}
        QWidget#preferences QWidget#side QPushButton {background:transparent;border:none;padding:0;}
        QWidget#preferences QFrame#settingsRule {background:#9a9a9a;border:none;}
        QWidget#preferences QPushButton, QWidget#preferences QComboBox, QWidget#preferences QLineEdit {
            color:#ffffff;background:#303030;padding:6px;border:1px solid #383838;border-radius:4px;}
        QWidget#preferences QPushButton:hover {background:#344d68;}
        QWidget#preferences QCheckBox {spacing:8px;}
        QMainWindow, QWidget#workspace {background:#141414;color:#ffffff;}
        QToolBar {background:#141414;border:none;border-bottom:1px solid #383838;padding:7px 12px;spacing:2px;}
        QToolBar::separator {width:1px;background:#383838;margin:5px 7px;}
        QToolBar QToolButton {color:#ffffff;min-height:22px;border-radius:0;border-bottom:3px solid transparent;background:transparent;}
        QToolBar QToolButton:hover:!checked {border-bottom-color:#9a9a9a;background:transparent;}
        QToolBar QToolButton:pressed {background:#303030;}
        QToolBar QToolButton:disabled {color:#9a9a9a;}
        QToolBar QLabel,QToolButton,QStatusBar QLabel {background:transparent;}
        QToolButton {padding:5px 6px;border:0;border-radius:5px;}
        QToolButton:hover,QMenu::item:selected {background:#303030;color:#66ccff;}
        QToolButton::menu-indicator {image:none;}
        QMenu {color:#ffffff;background:#000000;border:1px solid #383838;padding:5px;}
        QMenu::item {padding:7px 28px;}
        QMenu::item:disabled {color:#9a9a9a;}
        QMenu::separator {height:1px;background:#383838;margin:4px 6px;}
        QStatusBar {background:#141414;color:#88abda;border-top:1px solid #383838;padding:3px 14px;}
        QStatusBar::item {border:none;}
        QStatusBar QToolButton {color:#ffffff;padding:2px 6px;}
        QStatusBar QLabel {color:#9a9a9a;font-size:12px;}
        QPlainTextEdit {background:#000000;color:#ffffff;border:1px solid #383838;border-top:0;border-bottom:0;
            selection-background-color:#344d68;selection-color:#ffffff;}
        QMenu::indicator:checked {background:#88abda;border-radius:4px;width:8px;height:8px;}
    )",
							isLight) +
			   QString(
				   "QWidget#preferences QWidget#side, QWidget#preferences QListWidget#sections, QWidget#preferences "
				   "QListWidget#sections QWidget {background:%1;}")
				   .arg(isLight ? "#e7ecf3" : "#212624") +
			   QString("QPushButton#welcome:hover {color:%1;} QLineEdit#search:focus {border-color:%1;}"
					   "QToolBar QToolButton:checked,QTabBar::tab:selected {border-bottom:3px solid "
					   "%1;color:%1;font-weight:bold;}"
					   "QWidget#outline QListWidget {background:transparent;border:none;outline:none;}"
					   "QWidget#preferences QPushButton:hover {border-color:%1;}"
					   "QComboBox#language QAbstractItemView {background:%2;color:%3;border:1px solid %1;"
					   "outline:0;selection-background-color:%1;selection-color:%4;}"
					   "QComboBox#language QAbstractItemView::item {padding:5px 10px;}"
					   "QComboBox#language QAbstractItemView::item:selected {background:%1;color:%4;}"
					   "QWidget#preferences QLineEdit:focus,QWidget#preferences QComboBox:focus,"
					   "QWidget#preferences QComboBox:editable:focus {border:1px solid %1;border-bottom:2px solid %1;}"
					   "QWidget#preferences QToolButton:hover {background:rgba(128,128,128,42);color:%1;} "
					   "QToolButton:hover,QMenu::item:selected {color:%1;}")
				   .arg(accent.name(), isLight ? "#ffffff" : "#303030", isLight ? "#243342" : "#ffffff",
						qGray(accent.rgb()) > 145 ? "#101010" : "#ffffff") +
			   (!hasImage ? QString() : QString(R"(
        QWidget#caption,QStatusBar,QWidget#workspace,QWidget#outline,QTreeWidget#headings,QPlainTextEdit,QToolBar,
        QWidget#preferences,QWidget#preferences QWidget,QWidget#preferences QWidget#side,
        QWidget#preferences QListWidget,QWidget#preferences QListWidget#sections,
        QWidget#preferences QListWidget#sections QWidget {background:transparent;}
        )"));
	}
} // namespace

void Window::applyTheme(bool isLight, bool reload)
{
	const auto &ini = settingsPath;
	const auto &symbols = commands.symbols;
	QSettings config(ini, QSettings::IniFormat);
	if (reload)
	{
		bool flip = !background.file.isEmpty() && isLight != background.light;
		background.load(config, isLight);
		if (flip && config.value("view/light", !isLight).toBool() != isLight)
		{
			background.brightness = isLight ? 50 : -50;
			config.setValue("view/brightness", background.brightness);
		}
	}
	else
		background.light = isLight;
	auto accent = QColor(background.accent);
	if (!accent.isValid())
		accent = theme::rose;
	setProperty("accent", accent.name());
	setProperty("lightUI", isLight);
	if (regions[0])
		static_cast<appearance::Preferences *>(regions[0])
			->browse->setIcon(toolbar::icon(toolbar::Symbol::Open, isLight));
	for (auto i = symbols.cbegin(); i != symbols.cend(); ++i)
		i.key()->setIcon(toolbar::icon(i.value(), isLight, accent));

	const auto sheet = windowSheet(isLight, accent, !background.image.isNull());
	if (styleSheet() != sheet)
	{
		setStyleSheet(sheet);
		ui::refresh(this, font());
	}
	update();
	if (!regions[0])
	{
		auto resolved = appearance::resolve(appearance::load(ini, isLight), font().family());
		bool changed = edit->isLight() != isLight || !cam::equalEntries(edit->componentStyles(), resolved);
		edit->setAppearance(isLight, resolved);
		if (changed)
			commands.outline->rebuild();
	}
}
