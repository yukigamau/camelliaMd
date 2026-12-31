// Included only by the HarmonyOS host test build. Mobile has translation-unit scope.
extern bool testThemeFont();
extern bool drewHan(uint);

namespace {
bool fail(int line) {
    qWarning("Mobile regression at line %d", line);
    return false;
}

bool Mobile::test(const QString &folder) {
    return testSettings() && testRecovery(folder) && testDocument(folder) && testTouch();
}

bool Mobile::testSettings() {
    if (font().family() != ui::deviceFont().family() || edit->font().family() != font().family()) return fail(__LINE__);
    {
        const auto fullSize = size();
        resize(fullSize.width(), fullSize.height() / 2);
        edit->setFocus();
        fitKeyboard(QRectF(0, height() - 100, width(), 100));
        findChild<QPushButton *>("settings")->click();
        if (edit->hasFocus()) return fail(__LINE__);
        QDeadlineTimer timeout(1500);
        while (screens->currentWidget() == editorPage && !timeout.hasExpired()) QApplication::processEvents();
        auto page = dynamic_cast<harmony::Settings *>(screens->currentWidget());
        if (!page || page->isWindow() || editorPage->isVisible()) return fail(__LINE__);
        auto privacy = page->findChild<QPushButton *>("privacyPolicy");
        auto policy = page->findChild<QLabel *>("privacyText");
        if (!privacy || !policy || !policy->isHidden()) return fail(__LINE__);
        privacy->click();
        if (policy->isHidden() || !policy->text().contains("Markdown")) return fail(__LINE__);
        privacy->click();
        if (!policy->isHidden()) return fail(__LINE__);
        for (const auto &target : {fullSize, QSize(390, 920), QSize(850, 430), fullSize}) {
            resize(target);
            QApplication::processEvents();
            if (page->geometry() != rect() || page->visibleRegion().boundingRect() != rect())
                return fail(__LINE__);
        }
        page->goBack();
        if (!editorPage->isVisible() || editorPage->geometry() != rect() || screens->count() != 1)
            return fail(__LINE__);
    }
    if (harmony::phone()) {
        QSettings prefs(ini, QSettings::IniFormat);
        prefs.setValue("view/font", "LegacyFont");
        prefs.sync();
        appearance::Styles old;
        old[appearance::Body].family = "LegacyFont";
        old[appearance::Body].fontSource = 0;
        old[appearance::Body].points = 15;
        if (!appearance::save(ini, harmony::lightMode(prefs), old)) return fail(__LINE__);
        applySettings();
        const auto body = edit->componentStyles().value(appearance::Body);
        if (!body.family.isEmpty() || body.points != 15 || font().family() != ui::deviceFont().family()) return fail(__LINE__);
    }
    const bool hasFonts = !QFontDatabase::families().isEmpty();
    for (int stage = 0; stage < 3; ++stage) {
        harmony::Settings dialog(this, ini, [this] { applySettings(); });
        dialog.show();
        QApplication::processEvents();
        auto device = dialog.findChild<QComboBox *>("deviceFont");
        auto theme = dialog.findChild<QComboBox *>("theme");
        if (!theme || bool(device) == harmony::phone() || (device && (stage == 2 && hasFonts) != (device->currentIndex() > 0))) return fail(__LINE__);
        if (!stage) {
            auto tabs = dialog.findChild<QTabBar *>();
            if (!tabs || tabs->drawBase() || !dialog.grab().save("settings.png")) return fail(__LINE__);
            for (int t = 1; t <= 2; ++t) {
                tabs->setCurrentIndex(t);
                QApplication::processEvents();
                if (t == 1) {
                    auto slider = dialog.findChild<QSlider *>("brightnessSlider");
                    auto field = dialog.findChild<QSpinBox *>("brightness");
                    auto pick = dialog.findChild<QPushButton *>("pickBackground");
                    if (!slider || !field || !pick || pick->autoDefault() || pick->isDefault()) return fail(__LINE__);
                    const QPoint at(slider->width() * 3 / 4, slider->height() / 2);
                    for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
                        QMouseEvent click(type, at, slider->mapToGlobal(at), Qt::LeftButton,
                                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(slider, &click);
                    }
                    if (field->value() < 35 || field->value() > 70) return fail(__LINE__);
                    slider->setValue(-42);
                    if (field->value() != -42) return fail(__LINE__);
                    field->setFocus();
                    field->findChild<QLineEdit *>()->setText("37");
                    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                    QApplication::sendEvent(field, &enter);
                    if (slider->value() != 37 || field->hasFocus() || !dialog.isVisible()
                        || QSettings(ini, QSettings::IniFormat).value("view/brightness").toInt() != 37)
                        return fail(__LINE__);
                    slider->setValue(0);
                }
                if (!dialog.grab().save(t == 1 ? "background.png" : "styles.png")) return fail(__LINE__);
            }
            auto roles = dialog.findChild<QComboBox *>("componentRole");
            if (!roles) return fail(__LINE__);
            roles->showPopup();
            QApplication::processEvents();
            auto list = roles->view();
            auto viewport = list->viewport();
            auto scroll = list->verticalScrollBar();
            scroll->setValue(0);
            auto sendDrag = [&](QEvent::Type type, int y) {
                QPoint pos(32, y);
                QMouseEvent event(type, pos, viewport->mapToGlobal(pos),
                    type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                    type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(viewport, &event);
            };
            sendDrag(QEvent::MouseButtonPress, 148);
            sendDrag(QEvent::MouseMove, 89);
            if (scroll->value() != 59) return fail(__LINE__);
            sendDrag(QEvent::MouseMove, 113);
            if (scroll->value() != 35 || !list->grab().save("role-scroll.png")) return fail(__LINE__);
            sendDrag(QEvent::MouseButtonRelease, 113);
            if (!list->isVisible() || roles->currentIndex() != 0) return fail(__LINE__);
            roles->hidePopup();
            roles->showPopup();
            QApplication::processEvents();
            scroll->setValue(0);
            sendDrag(QEvent::MouseButtonPress, 70);
            sendDrag(QEvent::MouseButtonRelease, 70);
            if (roles->currentIndex() != 1 || list->isVisible()) return fail(__LINE__);
            roles->setCurrentIndex(0);
            auto group = dialog.findChild<QButtonGroup *>("componentScheme");
            auto points = dialog.findChild<QSpinBox *>("componentSize");
            if (!group || !points) return fail(__LINE__);
            if (!group->button(2)) return fail(__LINE__);
            group->button(2)->click();
            if (theme->currentIndex() != 0) return fail(__LINE__);
            const int original = int(edit->isLight());
            group->button(original)->click();
            const int previous = points->value();
            points->setValue(29);
            auto sample = dialog.findChild<QLabel *>("stylePreview");
            if (!sample || sample->font().pointSize() != 29 || sample->width() > dialog.width()) {
                if (sample) qWarning() << sample->font() << sample->size() << dialog.rect() << sample->styleSheet();
                return fail(__LINE__);
            }
            group->button(1 - original)->click();
            if (theme->currentIndex() != (original ? 2 : 1) || edit->isLight() == bool(original)
                || preview->isLight() == bool(original)
                || harmony::lightMode(QSettings(ini, QSettings::IniFormat)) == bool(original))
                return fail(__LINE__);
            const int other = points->value();
            points->setValue(31);
            group->button(original)->click();
            if (points->value() != 29 || edit->isLight() != bool(original)) return fail(__LINE__);
            points->setValue(previous);
            group->button(1 - original)->click();
            if (points->value() != 31) return fail(__LINE__);
            points->setValue(other);
            group->button(original)->click();
        }
        if (device && stage == 1 && device->count() > 1) device->setCurrentIndex(1);
        else if (device) device->setCurrentIndex(0);
        theme->setCurrentIndex(stage == 1 ? 1 : 2);
        if (dialog.findChild<QDialogButtonBox *>() || edit->isLight() != (stage == 1)
            || preview->isLight() != (stage == 1)
            || (dialog.palette().window().color().lightness() > 128) != (stage == 1)) return fail(__LINE__);
        if (stage == 1) {
            if (!dialog.grab().save("settings-light.png")) return fail(__LINE__);
            theme->showPopup();
            QApplication::processEvents();
            auto view = theme->view();
            if (view->visualRect(view->model()->index(0, 0)).height() < 48
                || !view->grab().save("settings-menu-light.png")) return fail(__LINE__);
            theme->hidePopup();
            auto menu = findChild<QMenu *>("filesMenu");
            if (!menu || !menu->grab().save("mobile-menu-light.png") || !grab().save("mobile-light.png"))
                return fail(__LINE__);
            for (int index : {2, 0, 1}) {
                theme->setCurrentIndex(index);
                const bool white = harmony::lightMode(QSettings(ini, QSettings::IniFormat));
                if (dialog.findChild<QButtonGroup *>("componentScheme")->checkedId() != (index == 0 ? 2 : int(white))
                    || edit->isLight() != white || preview->isLight() != white
                    || (palette().window().color().lightness() >= 128) != white
                    || (edit->palette().base().color().lightness() >= 128) != white
                    || (theme->palette().text().color().lightness() < 128) != white
                    || (view->palette().base().color().lightness() >= 128) != white
                    || (menu->palette().window().color().lightness() >= 128) != white)
                    return fail(__LINE__);
            }
            QEventLoop wait;
            QTimer::singleShot(350, &wait, &QEventLoop::quit);
            wait.exec();
            if (!dialog.isVisible() || !QSettings(ini, QSettings::IniFormat).value("view/light").toBool())
                return fail(__LINE__);
        }
        dialog.goBack();
        if (dialog.isVisible()) return fail(__LINE__);
        applySettings();
        if (edit->isLight() != (stage == 1) || QSettings(ini, QSettings::IniFormat).contains("view/font") != (stage == 1 && hasFonts && device)) return fail(__LINE__);
        if ((!device || !device->currentIndex()) && edit->font().family() != ui::deviceFont().family()) return fail(__LINE__);
    }
    {
        QSettings prefs(ini, QSettings::IniFormat);
        prefs.setValue("view/image", ":/resource/camellia.png");
        prefs.setValue("view/blur3", true);
        prefs.sync();
        applySettings();
        grab();
        if (backdrop.frost.isNull() || edit->backdrop != &backdrop ||
            backdrop.plain.size() != size() * devicePixelRatioF() ||
            backdrop.frost.devicePixelRatio() != devicePixelRatioF()) return fail(__LINE__);
        const auto originalSize = size();
        const auto plain = backdrop.plain.cacheKey(), frost = backdrop.frost.cacheKey();
        for (int delta : {60, 180, 90, 0}) {
            resize(originalSize.width(), originalSize.height() - delta);
            grab();
            if (backdrop.plain.cacheKey() != plain || backdrop.frost.cacheKey() != frost)
                return fail(__LINE__);
        }
        resize(originalSize.transposed());
        grab();
        if (backdrop.plain.size() != size() * devicePixelRatioF()) return fail(__LINE__);
        resize(originalSize);
        prefs.remove("view/image");
        prefs.sync();
        applySettings();
    }
    return true;
}

bool Mobile::testRecovery(const QString &folder) {
    {
        auto base = folder + "/session";
        Mobile session(base);
        session.show();
        session.edit->insertPlainText("未保存的内容");
        session.outline();
        session.viewTabs->setCurrentIndex(1);
        if (!session.close() || !QFileInfo::exists(session.draft)) return fail(__LINE__);
        Mobile resumed(base);
        resumed.show();
        resumed.outline();
        resumed.viewTabs->setCurrentIndex(1);
        auto list = resumed.sidebar->files;
        if (resumed.source() != "未保存的内容" || !resumed.path.isEmpty() || !list->isVisible() ||
            !resumed.folderCaption->text().contains(uiText("未保存")) || list->count()) return fail(__LINE__);
        if (!resumed.library().mkpath("子目录")) return fail(__LINE__);
        resumed.browseFiles(true);
        if (list->count() != 1 || list->item(0)->text() != "子目录") return fail(__LINE__);
        list->itemActivated(list->item(0));
        if (list->count() != 1 || list->item(0)->text() != "..") return fail(__LINE__);
        list->itemActivated(list->item(0));
        if (list->count() != 1 || list->item(0)->text() != "子目录") return fail(__LINE__);
        if (!resumed.save(resumed.library().filePath("笔记.md")) || list->count() != 2 ||
            resumed.folderCaption->text().contains(uiText("未保存"))) return fail(__LINE__);
        if (!resumed.grab().save("phone-files.png")) return fail(__LINE__);
        if (!resumed.save(folder + "/external.md") || resumed.currentFolder->isHidden()) return fail(__LINE__);
        resumed.browseFiles(true);
        if (list->count() != 2) return fail(__LINE__);
        resumed.currentFolder->click();
        if (!list->findItems("..", Qt::MatchExactly).isEmpty() ||
            list->findItems("external.md", Qt::MatchExactly).isEmpty()) return fail(__LINE__);
    }
    return true;
}

bool Mobile::testDocument(const QString &folder) {
    auto file = folder + "/文档.md";
    QByteArray text = "\xef\xbb\xbf# 茶花\r\n\r\n**hello**\r\n";
    if (!write(file, text) || !load(file)) return fail(__LINE__);
    edit->moveCursor(QTextCursor::End);
    edit->insertPlainText("追加");
    backup();
    Mobile other(folder);
    if (!other.edit->document()->isModified() || other.source() != source()) return fail(__LINE__);
    if (!save(path) || QFile::exists(draft)) return fail(__LINE__);
    QFile check(file);
    if (!check.open(QIODevice::ReadOnly) || check.readAll() != text + "追加") return fail(__LINE__);
    edit->selectAll();
    wrap("**");
    edit->undo();
    if (!source().endsWith("追加")) return fail(__LINE__);
    if (!grab().save("mobile-edit.png")) return fail(__LINE__);
    auto menu = findChild<QMenu *>("filesMenu");
    if (!menu || !menu->grab().save("mobile-menu.png")) return fail(__LINE__);
    edit->setFocus();
    auto oldText = source();
    edit->setPlainText(QString("line\n").repeated(80));
    edit->moveCursor(QTextCursor::End);
    fitKeyboard(QRectF(0, height() - 260, width(), 260));
    if (tools->geometry().bottom() >= height() - 260 ||
        !edit->viewport()->rect().contains(edit->cursorRect().center())) {
        qWarning() << tools->geometry() << height() << edit->viewport()->rect() << edit->cursorRect();
        return fail(__LINE__);
    }
    fitKeyboard(QRectF(0, height(), width(), 260));
    if (editorPage->layout()->contentsMargins().bottom() != 8) return fail(__LINE__);
    edit->setPlainText(oldText);
    auto readAction = findChild<QAction *>("readingMode");
    const auto beforeSwitch = source();
    const auto cursorBefore = edit->textCursor().position();
    if (!readAction || mode->text() != uiText("预览")) return fail(__LINE__);
    mode->click();
    if (!edit->sourceMode() || mode->text() != uiText("源码") || edit->rendered(0)) return fail(__LINE__);
    auto heading = edit->document()->begin();
    const auto styles = edit->componentStyles();
    const auto points = edit->document()->defaultFont().pointSizeF() *
        appearance::pointSize(styles, appearance::H1) / appearance::pointSize(styles, appearance::Body);
    for (int i : {0, 2}) {
        QTextCharFormat format;
        for (const auto &run : heading.layout()->formats())
            if (run.start <= i && i < run.start + run.length) format = run.format;
        if (!qFuzzyCompare(format.fontPointSize(), points) || format.foreground().color() != QColor("#66ccff"))
            return fail(__LINE__);
    }
    mode->click();
    if (mode->text() != uiText("预览") || edit->sourceMode() || !edit->isVisible() || source() != beforeSwitch ||
        edit->textCursor().position() != cursorBefore) return fail(__LINE__);
    readAction->trigger();
    if (!preview->isReadOnly() || !preview->rendered(0) || preview->previewText(2) != "hello") return fail(__LINE__);
    if (!grab().save("mobile-preview.png")) return fail(__LINE__);
    resize(940, 600);
    QApplication::processEvents();
    if (!edit->isVisible() || !preview->isVisible() || !tools->itemAt(0)->widget()->isEnabled()) return fail(__LINE__);
    readAction->trigger();
    edit->moveCursor(QTextCursor::End);
    edit->project();
    auto tree = sidebar->findChild<QTreeWidget *>("headings");
    if (!sidebar->isVisible() || tree->topLevelItemCount() != 1 || !edit->rendered(0)) return fail(__LINE__);
    QApplication::processEvents();
    if (edit->width() < width() - sidebar->width() - 50 || !grab().save("tablet.png")) return fail(__LINE__);
    edit->insertPlainText("!");
    readAction->trigger();
    if (!preview->toPlainText().endsWith("!")) return fail(__LINE__);
    readAction->trigger();
    int pos = edit->textCursor().position();
    resize(360, 680);
    QApplication::processEvents();
    if (sidebar->isVisible() || edit->textCursor().position() != pos) return fail(__LINE__);
    outline();
    if (!sidebar->isVisible() || edit->isVisible()) return fail(__LINE__);
    outline();
    edit->undo();
    if (!source().endsWith("追加")) return fail(__LINE__);
    if (!library().mkpath(".") || !save(library().filePath("内置.md"))) return fail(__LINE__);
    if (!load(library().filePath("内置.md")) || !source().endsWith("追加")) return fail(__LINE__);
    auto expected = source();
    for (auto codec : {cam::Encoding::LE, cam::Encoding::BE, cam::Encoding::GB18030, cam::Encoding::Utf8}) {
        auto name = folder + "/codec.md";
        if (!save(name, codec) || !load(name, codec) || source() != expected) return fail(__LINE__);
    }
    Reading visits;
    if (!visits.load(ini + ".history.json") || !visits.entries.contains(Reading::key(file))) return fail(__LINE__);
    for (int kind : {0, 4, 6}) {
        auto dest = folder + "/export" + QString::number(kind);
        if (!exportMarkdown(dest, kind, path, source(), edit->componentStyles()) || QFileInfo(dest).size() == 0)
            return fail(__LINE__);
    }
    auto encoding = findChild<QMenu *>("encodingMenu");
    if (!encoding || !encoding->grab().save("encoding-menu.png")) return fail(__LINE__);
    for (auto action : encoding->actions())
        if (encoding->actionGeometry(action).width() < encoding->fontMetrics().horizontalAdvance(action->text()) + 35)
            return fail(__LINE__);
    replace({}, "# 第一章\n\n## 小节\n\n~~~\n# 代码\n~~~");
    edit->moveCursor(QTextCursor::End);
    edit->insertPlainText("\n\n# 第二章");
    outline();
    if (tree->topLevelItemCount() != 2 || tree->topLevelItem(0)->childCount() != 1 ||
        tree->topLevelItem(1)->text(0) != "第二章") return fail(__LINE__);
    QApplication::processEvents();
    if (!grab().save("mobile-outline.png")) return fail(__LINE__);
    viewTabs->setCurrentIndex(1);
    outline();
    replace({}, "新文档\n======");
    edit->setSourceMode(true);
    outline();
    if (viewTabs->currentIndex() != 0 || tree->topLevelItemCount() != 1 ||
        tree->topLevelItem(0)->text(0) != "新文档") return fail(__LINE__);
    outline();
    edit->setSourceMode(false);
    replace({}, "正文");
    outline();
    if (tree->topLevelItemCount() || !sidebar->findChild<QLabel *>("emptyOutline")->isVisible()) return fail(__LINE__);
    outline();
    const auto sample = QString::fromUtf8("$$\nx^2 + y^2\n$$\n\n~~~mermaid\nflowchart LR\n A --> B\n~~~\n\nend");
    replace({}, sample.toUtf8());
    edit->moveCursor(QTextCursor::End);
    edit->project();
    readAction->trigger();
    auto waitForFigures = [](Editor *pane) {
        QDeadlineTimer limit(9000);
        while (!limit.hasExpired()) {
            QApplication::processEvents();
            if (pane->idle() && pane->rendered(0) && pane->rendered(4)) return true;
            QThread::msleep(10);
        }
        return false;
    };
    if (!waitForFigures(preview) || !grab().save("phone-figures.png")) return fail(__LINE__);
    resize(940, 660);
    QApplication::processEvents();
    edit->setZoom(120);
    if (!waitForFigures(edit) || preview->zoomPercent() != 120 || source() != sample) return fail(__LINE__);
    if (!grab().save("tablet-figures.png")) return fail(__LINE__);
    auto page = folder + "/figures.html";
    if (!exportMarkdown(page, 0, path, source(), edit->componentStyles())) return fail(__LINE__);
    QFile pageFile(page);
    if (!pageFile.open(QIODevice::ReadOnly) || !pageFile.readAll().contains("data:image/svg+xml;base64,")) return fail(__LINE__);
    readAction->trigger();
    return true;
}

bool Mobile::testTouch() {
    {
        Editor pane;
        new harmony::EditorTouch(&pane);
        pane.resize(340, 330);
        pane.setSourceMode(true);
        pane.setPlainText(QString("alpha beta gamma\n").repeated(80));
        pane.show();
        QApplication::processEvents();
        auto view = pane.viewport();
        auto send = [view](QEvent::Type type, QPoint pos) {
            QMouseEvent mouse(type, pos, pos, view->mapToGlobal(pos),
                type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,
                Qt::NoModifier, Qt::MouseEventSynthesizedByQt);
            QApplication::sendEvent(view, &mouse);
        };
        auto wait = [](int ms) {
            QEventLoop loop;
            QTimer::singleShot(ms, &loop, &QEventLoop::quit);
            loop.exec();
        };
        send(QEvent::MouseButtonPress, {85, 245});
        wait(30);
        send(QEvent::MouseMove, {85, 185});
        wait(30);
        send(QEvent::MouseMove, {85, 60});
        wait(60);
        send(QEvent::MouseButtonRelease, {85, 60});
        if (pane.textCursor().hasSelection() || !pane.verticalScrollBar()->value()) return fail(__LINE__);
        send(QEvent::MouseButtonPress, {60, 85});
        send(QEvent::MouseButtonRelease, {60, 85});
        pane.setPlainText("[alpha][ref] beta\n\n[ref]: #target\n\n# target");
        pane.project();
        QApplication::processEvents();
        auto cursor = pane.textCursor();
        cursor.setPosition(3);
        const auto at = pane.cursorRect(cursor).center();
        send(QEvent::MouseButtonPress, at);
        wait(560);
        if (pane.textCursor().selectedText() != "alpha") return fail(__LINE__);
        cursor.setPosition(11);
        auto end = pane.cursorRect(cursor).center();
        send(QEvent::MouseMove, end);
        if (pane.textCursor().selectedText().size() <= 5) return fail(__LINE__);
        send(QEvent::MouseButtonRelease, end);
        bool actions = false;
        QTimer::singleShot(100, &pane, [&] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu) return;
            actions = menu->findChild<QAction *>("openLink") && menu->findChild<QAction *>("goToDefinition");
            for (auto a : menu->actions())
                if (a->isVisible() && (a->isSeparator() || a->text().contains('\t') || a->text().contains('&')))
                    actions = false;
            menu->close();
        });
        wait(180);
        if (!actions) return fail(__LINE__);
    }
    if (!load(":/prompt/markdown_tutorial.md") || !path.isEmpty()) return fail(__LINE__);
    return !source().isEmpty();
}

int testDesktop(QApplication &app, Window &window, const QString &dir, const QString &ini) {
    window.resize(1080, 720);
    window.show();
    app.processEvents();
    auto edit = window.edit;
    if (edit->font().family() != ui::deviceFont().family()) return 7;
    window.findChild<QAction *>("settings")->trigger();
    auto follow = window.findChild<QCheckBox *>("deviceFont");
    if (!follow || !follow->isChecked()) return 8;
    window.findChild<QAbstractButton *>("back")->click();
    if (QSettings(ini, QSettings::IniFormat).contains("view/font")) return 9;
    auto settle = [&](auto ready) {
        QDeadlineTimer deadline(7000);
        while (!deadline.hasExpired()) {
            app.processEvents();
            if (ready()) return true;
            QThread::msleep(10);
        }
        return false;
    };
    const QString graph = "graph LR\nA[输入] --> B[输出]";
    const QString math = R"(\frac{a}{b} + \sqrt{x^2})";
    edit->setPlainText("$$\n" + math + "\n$$\n\n~~~mermaid\n" + graph + "\n~~~\n\nend");
    edit->moveCursor(QTextCursor::End);
    edit->project();
    if (!settle([&] { return edit->idle() && edit->rendered(0) && edit->rendered(4); })) return 13;
    for (bool light : {true, false}) {
        for (bool diagram : {true, false}) {
            const auto input = diagram ? graph : math;
            auto png = harmony::renderBytes(input, diagram, light, false);
            auto svg = harmony::renderBytes(input, diagram, light, true);
            if (QImage::fromData(png).isNull() || !svg.contains("<svg")) return diagram ? 11 : 10;
        }
    }
    if (!harmony::render("\\frac{", false, true).isNull() ||
        !harmony::render("bad", true, true).isNull()) return 12;
    if (!window.grab().save("desktop-render.png") || !window.exportHtml(dir + "/render.html")) return 14;
    QFile html(dir + "/render.html");
    if (!html.open(QIODevice::ReadOnly) || !html.readAll().contains("data:image/svg+xml;base64,")) return 15;
    edit->setPlainText("<script>\ndocument.write('<b>Camellia42</b>');\n</script>\nend");
    edit->moveCursor(QTextCursor::End);
    edit->project();
    auto button = edit->findChild<QToolButton *>("scriptPreview");
    if (!button || edit->rendered(0)) return 16;
    button->click();
    if (!settle([&] { return edit->previewText(0).contains("Camellia42"); })) return 17;
    edit->clear();
    edit->insertPlainText("# 茶花\n\n**hello**\n\nend");
    edit->project();
    if (!edit->rendered(0)) return 2;
    auto file = dir + "/桌面.md";
    auto before = window.source();
    if (!window.save(file)) return 3;
    edit->clear();
    if (!window.load(file) || window.source() != before) return 4;
    edit->setSourceMode(true);
    edit->project();
    if (edit->rendered(0)) return 5;
    edit->setSourceMode(false);
    edit->moveCursor(QTextCursor::End);
    edit->project();
    return edit->rendered(0) && window.grab().save("desktop.png") ? 0 : 6;
}

int testFonts(QApplication &app, const QString &dir) {
    if (!testThemeFont()) return 1;
    Mobile phone(dir, true);
    phone.resize(550, 1280);
    phone.show();
    auto editor = phone.findChildren<QPlainTextEdit *>();
    for (auto pane : editor) {
        if (pane->property("readingPane").toBool()) continue;
        pane->setPlainText("# 象 **鹿**\n## 虎\n### 狮\n#### 狼\n##### 豹\n###### 马\n\n蔓 ***鹰*** **鹤** *雁* ~~鲸~~ [鲤](#x) `燕`\n\n"
                           "> 狐\n\n- 猫\n\n~~~cpp\n// 蝶\n~~~\n\n| 鳄 |\n|---|\n| 蛙 |\n\n");
        pane->moveCursor(QTextCursor::End);
    }
    app.processEvents();
    phone.grab();
    harmony::Settings settings(&phone, dir + "/camelliaMd.ini");
    settings.show();
    app.processEvents();
    settings.grab();
    qInfo() << "Native Han heading, body, toolbar, settings" << drewHan(U'象')
            << drewHan(U'蔓') << drewHan(U'设') << drewHan(U'常');
    for (auto ch : QStringLiteral("象鹿虎狮狼豹马蔓鹰鹤雁鲸鲤燕狐猫蝶鳄蛙设常")) {
        if (!drewHan(ch.unicode())) {
            qWarning() << "Missing theme glyph" << ch;
            return 2;
        }
    }
    return 0;
}

} // namespace
