module;
#include "locale_ui.h"
#include "crop.h"
#include <QtWidgets/QtWidgets>
#include "draw_points.h"

#if defined(CAM_HARMONY_UI)
#include "privacy.h"
#define CAM_PLATFORM "HarmonyOS ARM64"
#elif defined(Q_OS_LINUX)
#define CAM_PLATFORM "Ubuntu x64"
#elif defined(_M_ARM64)
#define CAM_PLATFORM "Windows arm64"
#elif defined(_WIN64)
#define CAM_PLATFORM "Windows x64"
#else
#define CAM_PLATFORM "Windows x86"
#endif
export module cam.ui:preferences;
export import :appearance;
export import :ui_font;
export import :toggle;
export import :font_choice;
export import :reading;
export import :backdrop;
export import :settings_nav;
export import :toolbar;
export import :popup_glass;

export {
	namespace appearance
	{
		class GlassColorDialog final : public QColorDialog
		{
			void paintEvent(QPaintEvent *event) override
			{
				QColorDialog::paintEvent(event);
				if (!surface.isNull())
				{
					QPainter p(this);
					p.drawPixmap(rect(), surface);
				}
			}

		  public:
			using QColorDialog::QColorDialog;
			QPixmap surface;
		};
		inline QColor chooseColorDialog(QWidget *parent, QColor initial, const QString &title)
		{
			GlassColorDialog dialog(initial, parent);
			dialog.setWindowTitle(title);
			dialog.setOption(QColorDialog::DontUseNativeDialog);
			dialog.ensurePolished();
			dialog.adjustSize();
			auto owner = parent->window();
			dialog.move(owner->mapToGlobal(owner->rect().center() - dialog.rect().center()));
			auto surface = PopupGlass::capture(owner, &dialog);
			dialog.surface = surface;
			QPalette palette = dialog.palette();
			palette.setBrush(QPalette::Window, QBrush(surface));
			dialog.setPalette(palette);
			dialog.setAutoFillBackground(true);
			dialog.setStyleSheet("QColorDialog{background:transparent;} QLabel{background:transparent;}");
			for (auto label : dialog.findChildren<QLabel *>())
			{
				auto text = label->text();
				text.remove('&');
				if (text.contains("HTML", Qt::CaseInsensitive) || text.contains("Hex", Qt::CaseInsensitive))
					label->setText("&Hex(H)：");
			}
			return dialog.exec() == QDialog::Accepted ? dialog.selectedColor() : QColor();
		}
		class AccentSpin final : public QSpinBox
		{
		  public:
			AccentSpin()
			{
				setFrame(false);
				setStyleSheet(
					"QSpinBox{background:transparent;border:1px solid #777;border-radius:4px;padding:3px 14px 3px "
					"5px;} QSpinBox::up-button,QSpinBox::down-button{background:transparent;border:0;width:13px;}");
			}
			void paintEvent(QPaintEvent *event) override
			{
				QSpinBox::paintEvent(event);
				if (hasFocus() || lineEdit()->hasFocus())
				{
					QPainter p(this);
					p.setRenderHint(QPainter::Antialiasing);
					auto accent = QColor(window()->property("accent").toString());
					p.setPen(QPen(accent.isValid() ? accent : theme::rose, 1));
					p.setBrush(Qt::NoBrush);
					p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 4, 4);
				}
			}
		};
		class LanguageChoice final : public QComboBox
		{
		  public:
			LanguageChoice()
			{
				setView(new QListView);
				setSizeAdjustPolicy(QComboBox::AdjustToContents);
			}
			QSize sizeHint() const override
			{
				auto size = QComboBox::sizeHint();
				for (int i = 0; i < count(); ++i)
					size.setWidth(qMax(size.width(), fontMetrics().horizontalAdvance(itemText(i)) + 52));
				return size;
			}
			void paintEvent(QPaintEvent *) override
			{
				// Keep the native combo's input and accessibility, but never draw its platform bevel.
				QPainter p(this);
				p.setRenderHint(QPainter::Antialiasing);
				const auto accent = QColor(window()->property("accent").toString());
				const bool light = window()->property("lightUI").toBool();
				const bool active = hasFocus() || underMouse() || view()->isVisible();
				p.setBrush(theme::ink(QColor("#303030"), light));
				p.setPen(active ? accent : theme::ink(QColor("#383838"), light));
				p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 4, 4);
				p.setPen(theme::ink(Qt::white, light));
				p.drawText(rect().adjusted(10, 0, -30, 0), Qt::AlignVCenter | Qt::AlignLeft, currentText());
				p.translate(width() - 16, height() / 2);
				p.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				drawing::polyline(p, {{-4, -2}, {0, 2}, {4, -2}});
			}
		};
		class BrightnessSlider final : public QSlider
		{
		  public:
			BrightnessSlider() : QSlider(Qt::Horizontal)
			{
				setMinimumHeight(30);
			}
			void paintEvent(QPaintEvent *) override
			{
				QPainter p(this);
				p.setRenderHint(QPainter::Antialiasing);
				auto accent = QColor(window()->property("accent").toString());
				auto ink = palette().windowText().color();
				auto x = [this](int n)
				{
					return 8 + QStyle::sliderPositionFromValue(minimum(), maximum(), n, width() - 16);
				};
				int y = height() / 2 - (minimum() < 0 ? 3 : 0);
				ink.setAlpha(110);
				p.setPen(QPen(ink, 3, Qt::SolidLine, Qt::RoundCap));
				p.drawLine(x(minimum()), y, x(maximum()), y);
				p.setPen(QPen(accent, 3, Qt::SolidLine, Qt::RoundCap));
				p.drawLine(x(minimum()), y, x(value()), y);
				p.setPen(QPen(ink, 1));
				if (minimum() < 0)
					for (int tick : {-50, 0, 50})
						p.drawLine(x(tick), y + 8, x(tick), y + 12);
				p.setBrush(accent);
				p.setPen(QPen(palette().windowText().color(), hasFocus() ? 2 : 1));
				p.drawEllipse(QPoint(x(value()), y), 6, 6);
			}
		};

		class Preferences final : public QWidget
		{
			bool loading = false;

		  public:
			Styles styles;
			Reading history;
			QCheckBox *resume, *blur[4];
			QLineEdit *accent, *imagePath;
			QSlider *brightness;
			std::function<void(QString, bool)> openRecent;
			QToolButton *blank, *sample;
			QToolButton *browse;
			QWidget *information;
			QFontComboBox *uiFont;
            QComboBox *language;
            QRectF crop;
            std::function<void()> cropChanged;
			QCheckBox *mode, *follow;
			Styles alternate;
			bool styleLight;
			QCheckBox *breaks, *automatic, *doubleBreak, *imageEnabled, *sameImageFolder;
			QLineEdit *imageFolder;
			QSpinBox *minutes;
			QDoubleSpinBox *lineSpacing;
			QCheckBox *firstIndent;
			QPushButton *back;
			std::function<void()> discard;
			QListWidget *nav;
			Preferences(Styles values, bool light, const QFont &ui, bool marked, QAction *saveAs, const Backdrop &bg,
						const Reading &visits, bool autoResume, double spacing, bool indent, const QString &docDir)
				: styles(std::move(values)), history(visits), styleLight(light)
			{
				setObjectName("preferences");
				auto root = new QHBoxLayout(this);
				root->setContentsMargins(0, 0, 0, 0);
				auto sidebar = new QWidget;
				sidebar->setObjectName("side");
				auto left = new QVBoxLayout(sidebar);
				left->setContentsMargins(0, 0, 0, 6);
				left->setSpacing(0);
				back = new NavigationButton({}, light, true);
				back->setObjectName("back");
				left->addWidget(back);
				nav = new QListWidget;
				nav->setObjectName("sections");
				nav->addItems({uiText("开始"), uiText("常规"), uiText("界面外观"), uiText("组件样式"), uiText("信息"),
							   uiText("另存为"), uiText("导出")});
				left->addWidget(nav, 1);
				new NavigationDelegate(nav, light, true);
				sidebar->setFixedWidth(184);
				root->addWidget(sidebar);
				root->setSpacing(0);
				auto boundary = new QFrame;
				boundary->setObjectName("navBoundary");
				boundary->setFixedWidth(1);
				boundary->setStyleSheet("background:rgba(140,140,140,115);");
				root->addWidget(boundary);
				auto main = new QVBoxLayout;
				main->setContentsMargins(20, 18, 24, 18);
				main->setSpacing(18);
				root->addLayout(main, 1);
				auto heading = new QLabel;
				heading->setStyleSheet("font-size:22px;font-weight:bold;");
				main->addWidget(heading);
				auto pages = new QStackedWidget;
				auto scroll = new QScrollArea;
				scroll->setWidgetResizable(true);
				scroll->setFrameShape(QFrame::NoFrame);
				scroll->setWidget(pages);
				main->addWidget(scroll, 1);
				addGeneral(pages, marked, docDir);
				addAppearance(pages, ui, bg);
				auto components = new QWidget;
				pages->addWidget(components);
				addHome(pages, autoResume);
				for (auto area : QList<QAbstractScrollArea *>{nav, scroll})
					area->setVerticalScrollBar(new EditorScrollBar(area));
				addInformation(pages);
				addExports(pages);
				bindNavigation(pages, scroll, heading, saveAs);
				setupComponents(components, heading, spacing, indent);
				// Like the About block, static setting text can be selected and copied.
				for (auto label : findChildren<QLabel *>())
					if (label->textInteractionFlags() == Qt::NoTextInteraction &&
						!label->property("ownTypeface").toBool())
						label->setTextInteractionFlags(Qt::TextSelectableByMouse);
			}

		  private:
			void addGeneral(QStackedWidget *pages, bool marked, const QString &docDir)
			{
				auto general = new QWidget;
				auto options = new QFormLayout(general);
				options->setVerticalSpacing(18);
				options->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
				auto separatorRow = [options]
				{
					auto rule = new QFrame;
					rule->setFixedHeight(1);
					rule->setStyleSheet("background:rgba(130,130,130,70);");
					options->addRow(rule);
				};
				language = new LanguageChoice;
				language->setObjectName("language");
				language->addItem("English", "en");
				language->addItem("日本語", "ja");
				language->addItem("简体中文", "zh_CN");
				language->addItem("繁體中文", "zh_TW");
				auto languageRow = new QHBoxLayout;
				languageRow->setSpacing(16);
				languageRow->addWidget(language);
				languageRow->addWidget(new QLabel(uiText("重启后生效")));
				languageRow->addStretch();
				options->addRow(uiText("语言"), languageRow);
				auto themes = new QHBoxLayout;
				follow = new Switch(uiText("跟随系统"));
				follow->setObjectName("followSystem");
				mode = new Switch(uiText("深色模式"));
				mode->setObjectName("themeChoice");
				mode->setChecked(!styleLight);
				themes->addWidget(follow);
				themes->addSpacing(24);
				themes->addWidget(mode);
				themes->addStretch();
				options->addRow(uiText("主题"), themes);
				separatorRow();
				breaks = new Switch(uiText("显示换行标记"));
				breaks->setChecked(marked);
				options->addRow(uiText("文档"), breaks);
				doubleBreak = new Switch(uiText("双换行"));
				doubleBreak->setObjectName("doubleBreak");
				doubleBreak->setToolTip(uiText("正文按 Enter 开始新段落，方向键跳过段间空行"));
				options->addRow("", doubleBreak);
				sameImageFolder = new Switch(uiText("保存在同一文件夹"));
				sameImageFolder->setObjectName("sameImageFolder");
				options->addRow(uiText("图片文件夹"), sameImageFolder);
				imageFolder = new QLineEdit(".images");
				imageFolder->setObjectName("imageFolder");
				imageFolder->setValidator(
					new QRegularExpressionValidator(QRegularExpression(R"re([^<>:"/\\|?*]+)re"), imageFolder));
				auto childLabel = new QLabel(uiText("子文件夹名："));
				auto childRow = new QHBoxLayout;
				childRow->addWidget(childLabel);
				childRow->addWidget(imageFolder, 1);
				auto pickFolder = new QPushButton(uiText("选择…"));
				pickFolder->setObjectName("pickImageFolder");
				pickFolder->setToolTip(uiText("在系统文件管理器中选择图片文件夹"));
				childRow->addWidget(pickFolder);
				connect(pickFolder, &QPushButton::clicked, this,
						[=, this]
						{
							auto start = docDir.isEmpty() ? QDir::homePath() : docDir;
							auto sub = QDir(start).filePath(imageFolder->text().trimmed());
							if (QFileInfo::exists(sub))
								start = sub;
							auto dir = QFileDialog::getExistingDirectory(this, uiText("选择图片文件夹"), start);
							if (dir.isEmpty())
								return;
							imageFolder->setText(QFileInfo(dir).fileName());
						});
				options->addRow("", childRow);
				connect(sameImageFolder, &QCheckBox::toggled, imageFolder,
						[imageFolder = imageFolder, childLabel](bool on)
						{
							imageFolder->setEnabled(!on);
							childLabel->setEnabled(!on);
						});
				separatorRow();
				automatic = new Switch(uiText("自动保存"));
				automatic->setObjectName("autoSetting");
				minutes = new AccentSpin;
				minutes->setObjectName("saveInterval");
				minutes->setRange(1, 1440);
				minutes->setSuffix(uiText(" 分钟"));
				auto interval = new QHBoxLayout;
				interval->addWidget(automatic);
				interval->addSpacing(18);
				interval->addWidget(new QLabel(uiText("每隔")));
				interval->addWidget(minutes);
				interval->addStretch();
				options->addRow(uiText("保存"), interval);
				connect(automatic, &QCheckBox::toggled, minutes, &QSpinBox::setEnabled);
				options->addRow("", new QLabel(uiText("仅自动保存已有路径的文档。未命名文档请先按 Ctrl+S。")));
				separatorRow();
				for (int row = 0; row < options->rowCount(); ++row)
				{
					auto item = options->itemAt(row, QFormLayout::LabelRole);
					if (auto label = item ? qobject_cast<QLabel *>(item->widget()) : nullptr)
					{
						label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
						label->setMinimumHeight(30);
					}
				}
				addShortcutGuide(options);
				separatorRow();
				options->addRow(uiText("版本"), new QLabel("camelliaMd  " + QCoreApplication::applicationVersion() +
														   "    ·    " CAM_PLATFORM ""));
				pages->addWidget(general);
			}

			void addShortcutGuide(QFormLayout *options)
			{
				auto keys = new QGridLayout;
				keys->setHorizontalSpacing(22);
				keys->setVerticalSpacing(9);
				auto keyRow = [keys](QString chord, QString action)
				{
					int row = keys->count() ? keys->rowCount() : 0;
					if (row)
					{
						auto rule = new QFrame;
						rule->setFixedHeight(1);
						rule->setStyleSheet("background:rgba(130,130,130,55);");
						keys->addWidget(rule, row++, 0, 1, 2);
					}
					auto key = new QLabel(chord);
					key->setStyleSheet("font-weight:600;");
					keys->addWidget(key, row, 0, Qt::AlignLeft);
					keys->addWidget(new QLabel(action), row, 1);
				};
				keyRow("Ctrl + 1–6", uiText("设置标题级别"));
				keyRow("Ctrl + F", uiText("搜索文档（点击放大镜切换源码搜索）"));
				keyRow("Ctrl + /", uiText("切换源码"));
				keyRow("Ctrl + \\", uiText("显示或隐藏视图"));
				keyRow("Ctrl + 0", uiText("恢复 100% 缩放"));
				keyRow("Ctrl + Shift + 8", uiText("显示或隐藏换行标记"));
				keys->setColumnStretch(1, 1);
				auto keyTitle = new QLabel(uiText("快捷键"));
				keyTitle->setAlignment(Qt::AlignLeft | Qt::AlignTop);
				options->addRow(keyTitle, keys);
				options->setAlignment(keyTitle, Qt::AlignTop);
			}

			void addAppearance(QStackedWidget *pages, const QFont &ui, const Backdrop &bg)
			{
				auto fonts = new QWidget;
				auto fontPanel = new QVBoxLayout(fonts);
				fontPanel->setSpacing(16);
				fontPanel->addWidget(new QLabel(uiText("应用于工具栏、菜单、状态栏和设置。正文与大纲沿用文档样式。")));
				uiFont = new FontChoice;
				uiFont->setObjectName("uiFont");

				uiFont->setCurrentFont(QFont(ui.family()));

				auto appearanceForm = new QFormLayout;
				fontPanel->addLayout(appearanceForm);
				appearanceForm->addRow(uiText("界面字体"), uiFont);
#ifdef CAM_HARMONY_UI
				auto followFont = new QCheckBox(uiText("设备默认字体"));
				followFont->setObjectName("deviceFont");
				appearanceForm->addRow(followFont);
#endif
				accent = new QLineEdit(bg.accent);
				accent->setObjectName("accent");
				accent->setPlaceholderText(uiText("默认玫红 · ") + theme::rose.name().toUpper());
				accent->setClearButtonEnabled(true);
				accent->setValidator(new QRegularExpressionValidator(QRegularExpression("(#[0-9a-fA-F]{6})?"), accent));
				auto chooseColor = new QPushButton(uiText("选择颜色…"));
				chooseColor->setObjectName("chooseAccent");
				auto colorsRow = new QHBoxLayout;
				colorsRow->addWidget(accent);
				colorsRow->addWidget(chooseColor);
				appearanceForm->addRow(uiText("强调色"), colorsRow);
				connect(chooseColor, &QPushButton::clicked, this,
						[=, this]
						{
							auto value =
								chooseColorDialog(this, accent->text().isEmpty() ? theme::rose : QColor(accent->text()),
												  uiText("强调色"));
							if (value.isValid())
								accent->setText(value.name());
						});
				addBackgroundControls(appearanceForm, bg);
				fontPanel->addStretch();
				pages->addWidget(fonts);
			}

			void addBackgroundControls(QFormLayout *appearanceForm, const Backdrop &bg)
			{
				imagePath = new QLineEdit(bg.file);
				imagePath->setObjectName("wallpaper");
				imagePath->setReadOnly(true);
				imagePath->setPlaceholderText(uiText("使用主题背景"));
				auto choose = new QPushButton(uiText("选择图片…"));
				auto remove = new QPushButton(uiText("移除"));
				auto fileRow = new QHBoxLayout;
				imageEnabled = new Switch("");
				imageEnabled->setObjectName("imageEnabled");
				imageEnabled->setAccessibleName(uiText("启用背景图片"));
				imageEnabled->setChecked(bg.enabled);
				fileRow->addWidget(imageEnabled);
				fileRow->addWidget(imagePath);
				fileRow->addWidget(choose);
				crop = bg.crop;
				auto cropButton = new QPushButton(uiText("裁剪…"));
				cropButton->setObjectName("cropBackground");
				cropButton->setEnabled(!bg.file.isEmpty());
				fileRow->addWidget(cropButton);
				fileRow->addWidget(remove);
				connect(imagePath, &QLineEdit::textChanged, this,
						[this, cropButton](const QString &path)
						{
							crop = {};
							cropButton->setEnabled(!path.isEmpty());
						});
				connect(cropButton, &QPushButton::clicked, this,
						[this]
						{
							if (chooseCrop(this, imagePath->text(), crop, new BrightnessSlider))
							{
								imageEnabled->setChecked(true);
								if (cropChanged)
									cropChanged();
							}
						});
				appearanceForm->addRow(uiText("背景图片"), fileRow);
				connect(remove, &QPushButton::clicked, imagePath, &QLineEdit::clear);
				connect(choose, &QPushButton::clicked, this,
						[this]
						{
							auto file = QFileDialog::getOpenFileName(this, uiText("选择背景图片"), imagePath->text(),
																	 uiText("图片 (*.png *.jpg *.jpeg *.bmp *.gif)"));
							if (file.isEmpty())
								return;
							if (!QImageReader(file).canRead())
								QMessageBox::warning(this, uiText("背景图片"), uiText("无法读取图片。"));
							else
							{
								imagePath->setText(file);
								imageEnabled->setChecked(true);
							}
						});
				auto glass = new QGridLayout;
				QStringList labels = {uiText("设置页面"), uiText("标题栏、工具栏和底栏"), uiText("视图"),
									  uiText("编辑区")};
				for (int i = 0; i < 4; ++i)
				{
					blur[i] = new Switch(labels[i]);
					blur[i]->setObjectName("blur" + QString::number(i));
					blur[i]->setChecked(bg.glass[i]);
					glass->addWidget(blur[i], i / 2, i % 2);
				}
				appearanceForm->addRow(uiText("亚克力"), glass);
				auto amount = new QHBoxLayout;
				brightness = new BrightnessSlider;
				brightness->setObjectName("brightness");
				brightness->setRange(-100, 100);
				brightness->setTickInterval(50);
				brightness->setTickPosition(QSlider::TicksBelow);
				brightness->setFocusPolicy(Qt::StrongFocus);
				auto spin = new AccentSpin;
				spin->setObjectName("brightnessValue");
				spin->setRange(-100, 100);
				connect(spin, &QSpinBox::valueChanged, brightness, &QSlider::setValue);
				connect(brightness, &QSlider::valueChanged, spin, &QSpinBox::setValue);
				brightness->setValue(bg.brightness);
				amount->addWidget(brightness);
				amount->addWidget(spin);
				appearanceForm->addRow(uiText("背景明暗"), amount);
			}

			void addHome(QStackedWidget *pages, bool autoResume)
			{
				auto recent = historyPanel(&history,
										   [this](QString file, bool readOnly)
										   {
											   if (openRecent)
												   openRecent(file, readOnly);
										   });
				resume = new Switch(uiText("直接打开上次位置"));
				resume->setObjectName("resume");
				resume->setChecked(autoResume);
				static_cast<QVBoxLayout *>(recent->layout())->insertWidget(1, resume);
				auto start = new QWidget;
				auto home = new QVBoxLayout(start);
				home->setContentsMargins(0, 0, 0, 0);
				home->setSpacing(10);
				auto create = new QHBoxLayout;
				create->setSpacing(16);
				auto tile = [&](QString id, QString label, QIcon icon)
				{
					auto button = new QToolButton;
					button->setObjectName(id);
					button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
					button->setIcon(icon);
					button->setIconSize({86, 86});
					button->setText(label);
					button->setFixedSize(140, 132);
					button->setCursor(Qt::PointingHandCursor);
					create->addWidget(button);
					return button;
				};
				blank = tile("blankDocument", uiText("空白文档"), markdownIcon());
				sample = tile("sampleDocument", uiText("教程"), qApp->windowIcon());
				browse =
					tile("browseDocument", uiText("打开本地文件"), toolbar::icon(toolbar::Symbol::Open, styleLight));
				create->addStretch();
				home->addLayout(create);
				auto line = new QFrame;
				line->setFixedHeight(1);
				line->setStyleSheet("background:rgba(130,130,130,115);");
				home->addWidget(line);
				auto openRow = new QHBoxLayout;
				auto title = new QLabel(uiText("历史记录"));
				title->setStyleSheet("font-weight:600;font-size:18px;");
				openRow->addWidget(title);
				openRow->addStretch();
				home->addLayout(openRow);
				recent->layout()->setContentsMargins(0, 0, 0, 0);
				recent->findChild<QTreeWidget *>()->setMinimumHeight(135);
				home->addWidget(recent, 1);
				pages->insertWidget(0, start);
			}

			QLabel *aboutLabel()
			{
				auto about = new QLabel;
				about->setObjectName("aboutText");
				about->setTextFormat(Qt::RichText);
				about->setTextInteractionFlags(Qt::TextBrowserInteraction);
				about->setOpenExternalLinks(true);
#ifdef CAM_HARMONY_UI
				const auto licenses = QUrl("camellia:licenses");
				about->setOpenExternalLinks(false);
				connect(about, &QLabel::linkActivated, about,
						[about, licenses](const QString &url)
						{
							const bool privacy = url == "camellia:privacy";
							if (!privacy && QUrl(url) != licenses)
							{
								if (url.startsWith("https://"))
									QDesktopServices::openUrl(QUrl(url));
								return;
							}
							QFile file(":/notices.txt");
							if (!privacy && !file.open(QIODevice::ReadOnly))
								return;
							auto viewer = new QPlainTextEdit(about->window());
							viewer->setWindowFlag(Qt::Window);
							viewer->setAttribute(Qt::WA_DeleteOnClose);
							viewer->setWindowTitle(privacy ? harmony::privacyTitle() : QStringLiteral("camelliaMd · Licenses"));
							viewer->setReadOnly(true);
							viewer->setPlainText(privacy ? harmony::privacyText() : QString::fromUtf8(file.readAll()));
							viewer->resize(760, 560);
							viewer->show();
						});
#else
				const auto licenses = QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/licenses");
#endif
				const auto linkColor = theme::ink(QColor("#66ccff"), styleLight).name();
				about->setText(
					(QString(uiText("<p>本程序为【山茶花】系列作品</p>")) + "<p>camelliaMd &nbsp; " +
					 QCoreApplication::applicationVersion() + " &nbsp; · &nbsp; " CAM_PLATFORM "</p>" +
					 uiText("<p>离线 Markdown 编辑器</p>") +
					 "<p>Qt Widgets &nbsp; / &nbsp; MD4C &nbsp; / &nbsp; MicroTeX &nbsp; / &nbsp; Mermaid "
					 "&nbsp; / &nbsp; Tree-sitter</p>" +
#ifdef CAM_HARMONY_UI
					 QString("<p><a style='color:%1' href='camellia:privacy'>") + harmony::privacyTitle() + "</a></p>" +
                     QString("<p><a style='color:%1' href='%2'>Third-party licenses</a></p>") +
#else
					 uiText("<p>第三方许可见程序目录中的 <a style='color:%1' href='%2'>licenses</a> 文件夹。</p>") +
#endif
					 uiText("<p>开源仓库：<a style='color:%1' ") +
					 "href='https://github.com/yukigamau/camelliaMd'>github.com/yukigamau/camelliaMd</a></p>")
						.arg(linkColor, licenses.toString(QUrl::FullyEncoded).toHtmlEscaped()));
				about->setAlignment(Qt::AlignLeft | Qt::AlignTop);
				about->setWordWrap(true);
				return about;
			}

			void addInformation(QStackedWidget *pages)
			{
				auto about = aboutLabel();
				auto info = new QWidget;
				auto content = new QVBoxLayout(info);
				content->setContentsMargins(0, 0, 0, 0);
				content->setSpacing(14);
				information = new QWidget;
				content->addWidget(information);
				auto split = new QFrame;
				split->setFixedHeight(1);
				split->setStyleSheet("background:rgba(130,130,130,115);");
				content->addWidget(split);
				auto scripts = new QLabel(uiText("脚本"));
				scripts->setStyleSheet("font-size:20px;font-weight:600;");
				content->addWidget(scripts);
#ifndef CAM_HARMONY_UI
				auto languages = new QLabel;
				languages->setTextFormat(Qt::RichText);
				languages->setTextInteractionFlags(Qt::TextBrowserInteraction);
				languages->setOpenExternalLinks(true);
				languages->setWordWrap(true);
				languages->setObjectName("scriptLanguages");
				{
					QStringList names = {"Python", "C#", "Batch", "PowerShell", "Bash", "CMD"};
#ifdef Q_OS_LINUX
					names.removeAll("Batch");
					names.removeAll("CMD");
#endif
					std::sort(names.begin(), names.end(),
							  [](const QString &a, const QString &b)
							  {
								  return a.compare(b, Qt::CaseInsensitive) < 0;
							  });
					languages->setText(names.join("、"));
				}
#endif
				content->addSpacing(10);
				auto scriptGrid = new QGridLayout;
				scriptGrid->setHorizontalSpacing(32);
				scriptGrid->setVerticalSpacing(22);
				scriptGrid->setColumnStretch(1, 1);
#ifndef CAM_HARMONY_UI
				scriptGrid->addWidget(new QLabel(uiText("<b>代码块运行</b>")), 0, 0);
				scriptGrid->addWidget(languages, 0, 1);
#endif
				content->addLayout(scriptGrid);
				content->addSpacing(10);
				auto jsLabel = new QLabel(uiText("JavaScript（HTML 中的 &lt;script&gt;，离线运行）"));
				jsLabel->setObjectName("scriptPreviewInfo");
				jsLabel->setWordWrap(true);
				scriptGrid->addWidget(new QLabel(uiText("<b>脚本预览</b>")), 1, 0);
				scriptGrid->addWidget(jsLabel, 1, 1);
				content->addSpacing(10);
#ifndef CAM_HARMONY_UI
				content->addWidget(new QLabel(uiText("请先安装对应的命令行环境，仅运行可信代码。")));
				auto clearCache = new QPushButton(uiText("清理代码运行缓存"));
				content->addWidget(clearCache, 0, Qt::AlignLeft);
				QObject::connect(
					clearCache, &QPushButton::clicked, clearCache,
					[clearCache]
					{
						QDir dir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/script-build");
						if (QMessageBox::question(clearCache, uiText("清理代码运行缓存"),
												  uiText("请先关闭正在运行的代码。清理本软件专用的临时编译目录？")) !=
							QMessageBox::Yes)
							return;
						if (dir.exists() && (QFileInfo(dir.path()).isSymLink() || !dir.removeRecursively()))
							QMessageBox::warning(clearCache, uiText("清理失败"), uiText("部分文件可能仍在使用。"));
						else
							QMessageBox::information(clearCache, uiText("代码运行缓存"), uiText("已清理。"));
					});
#endif
				auto scriptRule = new QFrame;
				scriptRule->setFixedHeight(1);
				scriptRule->setStyleSheet(split->styleSheet());
				content->addWidget(scriptRule);
				auto aboutTitle = new QLabel(uiText("关于"));
				aboutTitle->setStyleSheet("font-size:20px;font-weight:600;");
				content->addWidget(aboutTitle);
				content->addWidget(about);
				content->addStretch();
				pages->addWidget(info);
			}

			void addExports(QStackedWidget *pages)
			{
				auto exports = new QWidget;
				pages->addWidget(exports);
				auto columns = new QHBoxLayout(exports);
				auto formats = new QListWidget;
				formats->setFixedWidth(145);
				formats->addItems({"HTML", "PDF", "DOCX"});
				new NavigationDelegate(formats, styleLight, false);
				columns->addWidget(formats);
				auto exportRule = new QFrame;
				exportRule->setFixedWidth(1);
				exportRule->setObjectName("settingsRule");
				auto dividerLayout = new QVBoxLayout;
				dividerLayout->setContentsMargins(8, 12, 8, 12);
				dividerLayout->addWidget(exportRule);
				columns->addLayout(dividerLayout);
				auto choices = new QStackedWidget;
				columns->addWidget(choices, 1);
				int id = 0;
				for (auto names : QList<QStringList>{{uiText("导出单个 HTML"), uiText("导出无格式 HTML"),
													  uiText("导出 HTML 与 CSS"), uiText("打包文件夹")},
													 {uiText("直接导出"), uiText("导出带目录")},
													 {uiText("直接导出"), uiText("清空样式")}})
				{
					auto panel = new QWidget;
					auto grid = new QGridLayout(panel);
					grid->setVerticalSpacing(20);
					grid->setHorizontalSpacing(24);
					choices->addWidget(panel);
					for (int j = 0; j < names.size(); ++j, ++id)
					{
						auto btn = new QPushButton(names[j]);
						btn->setMinimumSize(165, 48);
						btn->setProperty("exportMode", id);
						btn->setObjectName("exportMode" + QString::number(id));
						grid->addWidget(btn, j, 0);
						auto description = new QLabel(QStringList{
							uiText("样式内嵌到网页中"), uiText("仅保留文档结构和内容"),
							uiText("样式保存在独立的 CSS 文件中"), uiText("递归转换链接的 Markdown 文档并复制本地资源"),
							uiText("将当前文档排版为 PDF"), uiText("在文档开头加入标题目录"),
							uiText("保留文档字体、字号和强调样式"), uiText("仅保留纯文本段落")}[id]);
						description->setWordWrap(true);
						grid->addWidget(description, j, 1);
					}
					grid->setColumnStretch(1, 1);
					grid->setRowStretch(names.size(), 1);
				}
				connect(formats, &QListWidget::currentRowChanged, choices, &QStackedWidget::setCurrentIndex);
				formats->setCurrentRow(0);
			}

			void bindNavigation(QStackedWidget *pages, QScrollArea *scroll, QLabel *heading, QAction *saveAs)
			{
				auto saveCopy = [this, saveAs](QListWidgetItem *item)
				{
					if (!isVisible() || nav->row(item) != 5)
						return;
					back->click();
					if (!isVisible())
						saveAs->trigger();
				};
				connect(nav, &QListWidget::itemClicked, this, saveCopy);
				connect(nav, &QListWidget::itemActivated, this, saveCopy);
				connect(nav, &QListWidget::currentRowChanged, this,
						[=, this](int n)
						{
							if (n < 0 || n == 5)
								return;
							scroll->verticalScrollBar()->setValue(0);
							pages->setCurrentIndex(n == 6 ? 5 : n);
							heading->setText(n == 0	  ? QString(uiText("新建"))
											 : n == 4 ? QString(uiText("文件"))
											 : n == 3 ? QString(uiText("组件样式   ·   ")) +
															(styleLight ? uiText("浅色") : uiText("深色"))
													  : nav->item(n)->text());
						});
				nav->setCurrentRow(0);
				new QShortcut(QKeySequence(Qt::Key_Escape), this,
							  [this]
							  {
								  if (discard)
									  discard();
							  });
			}
			struct ComponentControls
			{
				QListWidget *list;
				FontChoice *family;
				QDoubleSpinBox *points;
				QLineEdit *color;
				QCheckBox *sameBody, *sameUI, *inheritSize, *bold, *italic;
				QLabel *preview;
				QPushButton *pick, *reset, *importButton, *exportButton;
			} controls{};

			void setupComponents(QWidget *components, QLabel *heading, double spacing, bool indent)
			{
				auto row = new QHBoxLayout(components);
				row->setSpacing(16);
				auto list = new QListWidget;
				list->setObjectName("components");
				list->setVerticalScrollBar(new EditorScrollBar(list));
				list->setFixedWidth(145);
				new NavigationDelegate(list, styleLight, false);
				for (auto spec : specs)
					list->addItem(uiText(spec.title));
				auto componentNav = new QVBoxLayout;
				componentNav->setSpacing(0);
				row->addLayout(componentNav);
				componentNav->addWidget(list, 1);
				auto separator = new QFrame;
				separator->setObjectName("settingsRule");
				separator->setFixedHeight(1);
				componentNav->addSpacing(9);
				componentNav->addWidget(separator);
				componentNav->addSpacing(9);
				auto panel = new QVBoxLayout;
				auto divider = new QVBoxLayout;
				auto rule = new QFrame;
				rule->setFixedWidth(1);
				rule->setObjectName("settingsRule");
				divider->setContentsMargins(0, 12, 0, 12);
				divider->addWidget(rule);
				row->addLayout(divider);
				row->addLayout(panel, 1);
				auto form = new QFormLayout;
				panel->addLayout(form);
				addFontControls(form);
				addParagraphControls(form, spacing, indent);
				auto preview = new QLabel;
				preview->setProperty("ownTypeface", true);
				preview->setAlignment(Qt::AlignCenter);
				preview->setMinimumHeight(108);
				panel->addWidget(preview);
				panel->addStretch();
				auto command = [&](QString label)
				{
					auto b = new NavigationButton(label, styleLight, false, true);
					b->setFixedWidth(list->width());
					componentNav->addWidget(b);
					return b;
				};
				auto reset = command(uiText("恢复此项默认值"));
				reset->setObjectName("resetStyle");
				auto in = command(uiText("导入样式…"));
				auto out = command(uiText("导出样式…"));
				controls.list = list;
				controls.preview = preview;
				controls.reset = reset;
				controls.importButton = in;
				controls.exportButton = out;
				bindFontControls();
				bindStyleCommands(heading);
				list->setCurrentRow(0);
			}

			void addFontControls(QFormLayout *form)
			{
				auto family = new FontChoice;

				auto fontTitle = new QLabel(uiText("字体"));
				fontTitle->setStyleSheet("font-size:17px;font-weight:600;");
				form->addRow(fontTitle);
				family->setObjectName("family");
				family->setMinimumContentsLength(8);
				family->setMinimumWidth(105);
				auto sameBody = new Switch(uiText("同正文")), sameUI = new Switch(uiText("同界面"));
				sameBody->setObjectName("sameBody");
				sameUI->setObjectName("sameUI");
				auto familyRow = new QHBoxLayout;
				familyRow->setSpacing(6);
				familyRow->addWidget(family, 1);
				familyRow->addWidget(sameBody);
				familyRow->addWidget(sameUI);
				form->addRow(uiText("字体"), familyRow);
				auto sizes = new QHBoxLayout;
				auto points = new QDoubleSpinBox;
				points->setRange(5, 144);
				points->setSingleStep(.5);
				points->setSuffix(" pt");
				points->setObjectName("fontPoints");
				auto inheritSize = new Switch(uiText("同正文"));
				sizes->addWidget(points, 1);
				sizes->addWidget(inheritSize);
				form->addRow(uiText("字号"), sizes);
				auto colors = new QHBoxLayout;
				auto color = new QLineEdit;
				color->setObjectName("hex");
				color->setValidator(new QRegularExpressionValidator(QRegularExpression("#[0-9a-fA-F]{6}"), color));
				auto pick = new QPushButton(uiText("选择颜色…"));
				colors->addWidget(color, 1);
				colors->addWidget(pick);
				form->addRow(uiText("文字颜色"), colors);
				auto flags = new QHBoxLayout;
				auto bold = new Switch(uiText("粗体"));
				bold->setObjectName("bold");
				auto italic = new Switch(uiText("斜体"));
				italic->setObjectName("italic");
				flags->addWidget(bold);
				flags->addWidget(italic);
				flags->addStretch();
				form->addRow(uiText("字形"), flags);
				controls.family = family;
				controls.points = points;
				controls.color = color;
				controls.sameBody = sameBody;
				controls.sameUI = sameUI;
				controls.inheritSize = inheritSize;
				controls.bold = bold;
				controls.italic = italic;
				controls.pick = pick;
			}

			void addParagraphControls(QFormLayout *form, double spacing, bool indent)
			{
				auto paraRule = new QFrame;
				paraRule->setFixedHeight(1);
				paraRule->setStyleSheet("background:rgba(130,130,130,70);");
				form->addRow(paraRule);
				auto paraTitle = new QLabel(uiText("段落"));
				paraTitle->setStyleSheet("font-size:17px;font-weight:600;");
				form->addRow(paraTitle);
				lineSpacing = new QDoubleSpinBox;
				lineSpacing->setObjectName("lineSpacing");
				lineSpacing->setRange(1.0, 3.0);
				lineSpacing->setSingleStep(0.05);
				lineSpacing->setDecimals(2);
				lineSpacing->setSuffix(uiText(" 倍"));
				lineSpacing->setValue(spacing);
				form->addRow(uiText("行间距(通用)"), lineSpacing);
				firstIndent = new Switch(uiText("两格(通用)"));
				firstIndent->setObjectName("firstIndent");
				firstIndent->setChecked(indent);
				form->addRow(uiText("首行缩进"), firstIndent);
			}

			void refreshComponent()
			{
				int i = controls.list->currentRow();
				if (i < 0)
					return;
				loading = true;
				auto spec = specs[i];
				auto body = styles.value(Body);
				auto s = styles.value(i);
				auto resolved = resolve(styles, uiFont->currentFont().family());
				int mode = fontSource(s, i);
				controls.inheritSize->setVisible(i != Body);
				controls.inheritSize->setChecked(i != Body && (s.points == 0 || (s.points < 0 && i > H6)));
				controls.points->setEnabled(!controls.inheritSize->isChecked());
				controls.points->setValue(pointSize(styles, i));
				auto font = QFont(resolved.value(i).family, 12);
				controls.sameBody->setEnabled(i != Body);
				controls.sameBody->setChecked(mode == 1);
				controls.sameUI->setChecked(mode == 2);
				controls.family->setEnabled(mode == 0);
				if (spec.bold)
					font.setBold(true);
				if (spec.italic)
					font.setItalic(true);
				font = resolved.value(i).font(font);
				auto ink = s.color;
				if (!ink.isValid())
					ink = spec.color ? theme::ink(QColor(spec.color), styleLight) : body.color;
				if (!ink.isValid())
					ink = theme::ink(Qt::white, styleLight);
				controls.family->setCurrentFont(font);
				controls.bold->setChecked(font.bold());
				controls.italic->setChecked(font.italic());
				controls.color->setText(ink.name());
				controls.preview->setText(i == Code ? "int main() { return 0; }" : uiText("山茶花开  Camellia 123"));
				controls.pick->setToolTip(i == Code ? uiText("自定义代码块颜色会关闭语法配色；恢复默认可重新启用。")
													: uiText("选择文字颜色"));
				loading = false;
				updateComponentPreview();
			}

			void updateComponentPreview()
			{
				if (loading)
					return;
				bool valid = controls.color->hasAcceptableInput();
				controls.color->setToolTip(valid ? QString() : QString(uiText("请输入 #RRGGBB 格式的颜色")));
				if (!valid)
					return;
				auto f = QFont(
					resolve(styles, uiFont->currentFont().family()).value(controls.list->currentRow()).family, 15);
				f.setPointSize(15);
				f.setBold(controls.bold->isChecked());
				f.setItalic(controls.italic->isChecked());
				f.setPointSizeF(qMin(40., pointSize(styles, controls.list->currentRow())));
				controls.preview->setFont(f);
				controls.preview->setStyleSheet(QString("color:%1;background:%2;border-radius:6px;")
													.arg(controls.color->text(), styleLight ? "#ffffff" : "#000000"));
			}

			void bindFontControls()
			{
				QObject::connect(controls.list, &QListWidget::currentRowChanged, this,
								 [=, this]
								 {
									 refreshComponent();
								 });
				connect(controls.points, &QDoubleSpinBox::valueChanged, this,
						[=, this](double value)
						{
							if (!loading)
							{
								styles[controls.list->currentRow()].points = value;
								updateComponentPreview();
							}
						});
				connect(controls.inheritSize, &QAbstractButton::toggled, this,
						[=, this](bool on)
						{
							if (!loading)
							{
								styles[controls.list->currentRow()].points = on ? 0 : controls.points->value();
								refreshComponent();
							}
						});
				QObject::connect(controls.family, &QFontComboBox::currentFontChanged, this,
								 [=, this](const QFont &f)
								 {
									 if (!loading && controls.family->isEnabled())
									 {
										 auto &s = styles[controls.list->currentRow()];
										 s.family = f.family();
										 s.fontSource = 0;
										 updateComponentPreview();
									 }
								 });
				auto bindFlag = [this](QCheckBox *box, auto member)
				{
					connect(box, &QCheckBox::toggled, this,
							[this, member](bool value)
							{
								if (loading)
									return;
								styles[controls.list->currentRow()].*member = value;
								updateComponentPreview();
							});
				};
				bindFlag(controls.bold, &Style::bold);
				bindFlag(controls.italic, &Style::italic);
				QObject::connect(controls.color, &QLineEdit::textChanged, this,
								 [=, this]
								 {
									 if (loading)
										 return;
									 if (controls.color->hasAcceptableInput())
										 styles[controls.list->currentRow()].color = QColor(controls.color->text());
									 updateComponentPreview();
								 });
				auto inherit = [=, this](int mode, bool on)
				{
					if (loading || controls.list->currentRow() < 0)
						return;
					auto &s = styles[controls.list->currentRow()];
					if (on)
					{
						s.fontSource = mode;
					}
					else if (fontSource(s, controls.list->currentRow()) == mode)
					{
						s.fontSource = 0;
						s.family = controls.family->currentFont().family();
					}
					refreshComponent();
				};
				connect(controls.sameBody, &QCheckBox::toggled, this,
						[inherit](bool v)
						{
							inherit(1, v);
						});
				connect(controls.sameUI, &QCheckBox::toggled, this,
						[inherit](bool v)
						{
							inherit(2, v);
						});
				connect(uiFont, &QFontComboBox::currentFontChanged, this, &Preferences::refreshComponent);
				connect(controls.pick, &QPushButton::clicked, this,
						[=, this]
						{
							auto value = chooseColorDialog(this, QColor(controls.color->text()), uiText("文字颜色"));
							if (value.isValid())
								controls.color->setText(value.name());
						});
			}

			void bindStyleCommands(QLabel *heading)
			{
				QObject::connect(controls.reset, &QPushButton::clicked, this,
								 [=, this]
								 {
									 lineSpacing->setValue(1);
									 firstIndent->setChecked(false);
									 styles.remove(controls.list->currentRow());
									 refreshComponent();
								 });
				connect(controls.exportButton, &QPushButton::clicked, this,
						[this]
						{
							auto file = QFileDialog::getSaveFileName(this, uiText("导出组件样式"), "styles.json",
																	 "JSON (*.json)");
							if (!file.isEmpty() && !exportStyles(file, styles))
								QMessageBox::warning(this, uiText("组件样式"), uiText("导出失败。"));
						});
				connect(controls.importButton, &QPushButton::clicked, this,
						[=, this]
						{
							auto file = QFileDialog::getOpenFileName(this, uiText("导入组件样式"), {}, "JSON (*.json)");
							if (file.isEmpty())
								return;
							if (!importStyles(file, styles))
								QMessageBox::warning(this, uiText("组件样式"), uiText("无法读取组件样式。"));
							else
							{
								refreshComponent();
							}
						});
				connect(mode, &QCheckBox::toggled, this,
						[=, this](bool dark)
						{
							if (styleLight == !dark)
								return;
							styles.swap(alternate);
							styleLight = !dark;
							if (nav->currentRow() == 3)
								heading->setText(QString(uiText("组件样式   ·   ")) +
												 (styleLight ? uiText("浅色") : uiText("深色")));
							refreshComponent();
						});
			}
		};
	} // namespace appearance
}
