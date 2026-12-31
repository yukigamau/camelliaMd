module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>

module cam.ui;

void Window::showPreferences(int section)
{
	auto stack = static_cast<QStackedWidget *>(centralWidget());
	auto body = stack->widget(0);
	auto bar = commands.bar;
	const auto ini = settingsPath;
	const auto oldFamily = font().family();
	if (stack->currentWidget() != body)
		return;
	if (QFileInfo::exists(historyFile))
		history.load(historyFile);
	endPicker();
	welcome->hide();
	int savedY = edit->pixelPosition();
	auto savedPath = path;
	auto original = commands.light->isChecked();
	auto page =
		new appearance::Preferences(appearance::load(ini, original), original, font(), commands.marks->isChecked(),
									commands.saveAs, background, history, autoResume, edit->lineSpacing,
									edit->firstIndent, path.isEmpty() ? QString() : QFileInfo(path).absolutePath());
	regions[0] = page;
	configurePreferences(page, original);
	bindPreview(page);
	stack->addWidget(page);
	page->nav->setCurrentRow(section);
	stack->setCurrentWidget(page);
	bar->hide();
	statusBar()->hide();
	ui::refresh(page, font());
	page->nav->setFocus();
	auto closePage = [=, this]
	{
		regions[0] = nullptr;
		caption->setStyleSheet({});
		caption->preferences(false);
		update();
		stack->setCurrentWidget(body);
		stack->removeWidget(page);
		page->setParent(nullptr);
		page->deleteLater();
		bar->show();
		statusBar()->show();
		edit->setFocus();
		QTimer::singleShot(0, edit,
						   [this, savedY, savedPath]
						   {
							   if (path == savedPath)
								   edit->restorePosition(savedY);
						   });
	};
	bindPreferenceFiles(page);
	page->discard = [this, original, oldFamily, closePage]
	{
		ui::applyFont(this, oldFamily);
		QSettings prefs(settingsPath, QSettings::IniFormat);
		bool restore = theme::followsSystem(prefs) ? theme::systemLight() : original;
		(restore ? commands.light : commands.dark)->setChecked(true);
		closePage();
		applyTheme(restore);
	};
	connect(page->back, &QPushButton::clicked, page,
			[this, page, closePage]
			{
				savePreferences(page, closePage);
			});
}

void Window::configurePreferences(appearance::Preferences *page, bool original)
{
	const auto &ini = settingsPath;
#ifdef CAM_HARMONY_UI
	auto followFont = page->findChild<QCheckBox *>("deviceFont");
	auto storedFont = QSettings(ini, QSettings::IniFormat).value("view/font").toString();
	followFont->setChecked(storedFont.isEmpty() || !QFontDatabase::hasFamily(storedFont));
	page->uiFont->setDisabled(followFont->isChecked());
	connect(followFont, &QCheckBox::toggled, page,
			[page](bool on)
			{
				page->uiFont->setDisabled(on);
				if (on)
					page->uiFont->setCurrentFont(ui::deviceFont());
			});
#endif
	connect(page->nav, &QListWidget::currentRowChanged, page,
			[this, page](int index)
			{
				if (index == 4)
					populateInformation(page->information);
			});
	page->alternate = appearance::load(ini, !original);
	page->follow->setChecked(theme::followsSystem(QSettings(ini, QSettings::IniFormat)));
	page->mode->setEnabled(!page->follow->isChecked());
	page->setProperty("manualDark", !QSettings(ini, QSettings::IniFormat).value("view/manualLight", original).toBool());
	auto syncTheme = [page]
	{
		bool follow = page->follow->isChecked();
		page->mode->setEnabled(!follow);
		if (follow)
		{
			page->mode->setChecked(!theme::systemLight());
		}
		else
			page->mode->setChecked(page->property("manualDark").toBool());
	};
	connect(page->follow, &QCheckBox::toggled, page,
			[page, syncTheme](bool follow)
			{
				if (follow)
					page->setProperty("manualDark", page->mode->isChecked());
				syncTheme();
			});
	connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, page, syncTheme);
	connect(page->uiFont, &QFontComboBox::currentFontChanged, page,
			[this, page](const QFont &selected)
			{
				if (regions[0] == page && QFontDatabase::hasFamily(selected.family()))
					ui::applyFont(this, selected.family());
			});
	caption->preferences(true);
	page->doubleBreak->setChecked(edit->doubleBreak);
	page->sameImageFolder->setChecked(edit->imageInSameFolder);
	page->imageFolder->setText(edit->imageFolder);
	page->imageFolder->setEnabled(!edit->imageInSameFolder);
	page->language->setCurrentIndex(page->language->findData(
		locale_ui::choose(QSettings(settingsPath, QSettings::IniFormat).value("view/language").toString())));
	page->automatic->setChecked(caption->automatic->isChecked());
	page->minutes->setValue(autosave.interval() / 60000);
	page->minutes->setEnabled(page->automatic->isChecked());
}

void Window::bindPreferenceFiles(appearance::Preferences *page)
{
	auto stack = static_cast<QStackedWidget *>(centralWidget());
	auto body = stack->widget(0);
	auto blank = commands.blank;
	auto sample = commands.sample;
	for (auto btn : page->findChildren<QPushButton *>())
	{
		if (!btn->property("exportMode").isValid())
			continue;
		connect(btn, &QPushButton::clicked, page,
				[this, btn]
				{
					int mode = btn->property("exportMode").toInt();
					QString ext = mode < 4 ? "html" : mode < 6 ? "pdf" : "docx";
					QString stem = path.isEmpty()
									   ? uiText("未命名")
									   : QFileInfo(path).absolutePath() + "/" + QFileInfo(path).completeBaseName();
					auto dest =
						mode == 3 ? QFileDialog::getExistingDirectory(this, uiText("选择打包位置"),
																	  QFileInfo(stem).absolutePath())
								  : QFileDialog::getSaveFileName(this, uiText("导出 ") + ext.toUpper(),
																 stem + "." + ext, ext.toUpper() + " (*." + ext + ")");
					if (dest.isEmpty())
						return;
					if (mode == 3)
						dest += "/" + QFileInfo(stem).fileName() + "-export";
					if (mode == 2)
					{
						auto css = QFileInfo(dest).dir().filePath(QFileInfo(dest).completeBaseName() + ".css");
						if (QFileInfo::exists(css) &&
							QMessageBox::question(this, uiText("导出"), uiText("覆盖已有样式表？\n") + css) !=
								QMessageBox::Yes)
							return;
					}
					if (!exportDocument(dest, mode))
						QMessageBox::warning(
							this, uiText("导出失败"),
							uiText("请检查文件路径、引用的资源和写入权限。打包时请确保目标子目录不存在。"));
					else
						QMessageBox::information(this, uiText("导出完成"), QDir::toNativeSeparators(dest));
				});
	}
	page->openRecent = [=, this](QString file, bool readOnly)
	{
		page->back->click();
		if (stack->currentWidget() == body)
		{
			auto target = hasDocument() ? newWindow() : this;
			if (target->load(file))
			{
				target->readOnlyView = readOnly;
				target->updateAccess();
				target->status();
			}
			else if (target != this)
				target->close();
		}
	};
	auto launch = [=](QAction *action)
	{
		page->back->click();
		if (stack->currentWidget() == body)
			action->trigger();
	};
	connect(page->blank, &QToolButton::clicked, page,
			[=]
			{
				launch(blank);
			});
	connect(page->sample, &QToolButton::clicked, page,
			[=]
			{
				launch(sample);
			});
	connect(page->browse, &QToolButton::clicked, page,
			[this, page]
			{
				auto file = QFileDialog::getOpenFileName(
					this, uiText("打开 Markdown"), path,
					uiText("Markdown (*.md *.markdown *.mdown *.mkd *.txt);;所有文件 (*)"));
				if (!file.isEmpty())
					page->openRecent(file, false);
			});
}

void Window::bindPreview(appearance::Preferences *page)
{
	auto preview = [this, page]
	{
		previewAppearance(page);
	};
	page->cropChanged = preview;
	connect(page->mode, &QCheckBox::toggled, page,
			[page, preview]
			{
				page->setProperty("changedTheme", true);
				if (!page->imagePath->text().isEmpty())
					page->brightness->setValue(page->mode->isChecked() ? -50 : 50);
				preview();
			});
	connect(page->accent, &QLineEdit::textChanged, page, preview);
	preview();
	connect(page->imageEnabled, &QCheckBox::toggled, page, preview);
	connect(page->imagePath, &QLineEdit::textChanged, page,
			[page, preview](const QString &value)
			{
				if (!value.isEmpty() && qAbs(page->brightness->value()) == 50)
					page->brightness->setValue(page->mode->isChecked() ? -50 : 50);
				preview();
			});
	connect(page->brightness, &QSlider::valueChanged, page, preview);
	for (auto box : page->blur)
		connect(box, &QCheckBox::toggled, page, preview);
}

void Window::previewAppearance(appearance::Preferences *page)
{
	bool original = !page->mode->isChecked();
	bool wasEmpty = background.image.isNull();
	if (regions[0] != page)
		return;
	if (background.file != page->imagePath->text() || background.enabled != page->imageEnabled->isChecked())
	{
		background.enabled = page->imageEnabled->isChecked();
		background.file = page->imagePath->text();
		background.readImage();
		if (background.enabled && !background.file.isEmpty() && background.image.isNull())
		{
			QMessageBox::warning(page, uiText("背景图片"), uiText("图片解码失败，请重新选择。"));
			page->imagePath->clear();
			return;
		}
	}
	if (background.crop != page->crop)
	{
		background.crop = page->crop;
		background.invalidateCache();
	}
	if (background.brightness != page->brightness->value())
	{
		background.brightness = page->brightness->value();
		background.invalidateCache();
	}
	for (int i = 0; i < 4; ++i)
		background.glass[i] = page->blur[i]->isChecked();
	QColor accent(page->accent->text());
	if (!accent.isValid())
		accent = theme::rose;
	if (original != background.light || wasEmpty != background.image.isNull() ||
		property("accent").toString() != accent.name())
	{
		background.accent = page->accent->text();
		background.invalidateCache();
		applyTheme(original, false);
	}
	update();
	page->update();
}

void Window::savePreferences(appearance::Preferences *page, const std::function<void()> &closePage)
{
	const auto &ini = settingsPath;
	auto marks = commands.marks;
	bool next = !page->mode->isChecked();
	auto face = ui::font(page->uiFont->currentFont().family()).family();
	QSettings prefs(ini, QSettings::IniFormat);
	auto folder = page->imageFolder->text().trimmed();
	if (!page->sameImageFolder->isChecked() &&
		(!page->imageFolder->hasAcceptableInput() || folder == "." || folder == ".." || folder.endsWith('.')))
	{
		QMessageBox::warning(page, uiText("图片文件夹"), uiText("请输入有效的子文件夹名称。"));
		return;
	}
	if (!page->accent->hasAcceptableInput())
	{
		QMessageBox::warning(page, uiText("强调色"), uiText("请输入 #RRGGBB 格式的颜色，或留空。"));
		return;
	}
	autosave.setInterval(page->minutes->value() * 60000);
	caption->automatic->setChecked(page->automatic->isChecked());
	prefs.setValue("save/minutes", page->minutes->value());
	prefs.setValue("view/language", page->language->currentData());
	prefs.setValue("view/crop", page->crop);
#ifdef CAM_HARMONY_UI
	if (page->findChild<QCheckBox *>("deviceFont")->isChecked())
	{
		face.clear();
		prefs.remove("view/font");
	}
	else
#endif
		prefs.setValue("view/font", face);
	prefs.setValue("view/followSystem", page->follow->isChecked());
	prefs.setValue("view/light", next);
	prefs.setValue("view/manualLight", page->follow->isChecked() ? !page->property("manualDark").toBool() : next);
	prefs.setValue("view/accent", page->accent->text());
	edit->doubleBreak = page->doubleBreak->isChecked();
	prefs.setValue("view/doubleBreak", edit->doubleBreak);
	edit->setLineSpacing(page->lineSpacing->value());
	prefs.setValue("view/lineSpacing", edit->lineSpacing);
	edit->firstIndent = page->firstIndent->isChecked();
	prefs.setValue("view/firstIndent", edit->firstIndent);
	edit->project();
	edit->imageInSameFolder = page->sameImageFolder->isChecked();
	edit->imageFolder = folder;
	prefs.setValue("view/imageInSameFolder", edit->imageInSameFolder);
	prefs.setValue("view/imageFolder", edit->imageFolder);
	prefs.setValue("view/imageEnabled", page->imageEnabled->isChecked());
	prefs.setValue("view/image", page->imagePath->text());
	prefs.setValue("view/brightness", page->brightness->value());
	for (int i = 0; i < 4; ++i)
		prefs.setValue("view/blur" + QString::number(i), page->blur[i]->isChecked());
	autoResume = page->resume->isChecked();
	prefs.setValue("view/resume", autoResume);
	page->history.mergeUpdates(historyFile, history);
	history = page->history;
	bool wroteHistory = history.save(historyFile);
	prefs.sync();
	ui::applyFont(this, face);
	auto saved = appearance::save(ini, next, page->styles);
	if (page->property("changedTheme").toBool())
		saved = appearance::save(ini, !next, page->alternate) && saved;
	if (marks->isChecked() != page->breaks->isChecked())
		marks->trigger();
	(next ? commands.light : commands.dark)->setChecked(true);
	closePage();
	applyTheme(next);
	if (!wroteHistory || !saved || prefs.status() != QSettings::NoError)
		statusBar()->showMessage(uiText("无法保存设置，请检查程序目录写入权限。"), 5000);
}
