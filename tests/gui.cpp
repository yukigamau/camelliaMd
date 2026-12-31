#include <filesystem>
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>
#include <md4c.h>
#include <QtTest/QTest>
#include <iostream>

import cam.ui;
import cam.document;
import cam.markdown;

#define VERIFY(test)                                                                                                   \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(test))                                                                                                   \
		{                                                                                                              \
			std::cerr << __LINE__ << " failed: " #test "\n";                                                           \
			return 1;                                                                                                  \
		}                                                                                                              \
	} while (false)
static bool settle(Editor *ed)
{
	QTest::qWait(70);
	return QTest::qWaitFor(
		[ed]
		{
			return ed->idle();
		},
		18000);
}
int main(int argc, char **argv)
{
	QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QApplication app(argc, argv);
	installResources(app);
	app.setFont(QFont("Microsoft YaHei UI", 10));
	QTemporaryDir temp;
	VERIFY(temp.isValid());
	auto ini = temp.filePath("test.ini");
	QSettings(ini, QSettings::IniFormat).setValue("view/light", false);
	Window w(ini);
	w.resize(920, 900);
	w.show();
	Editor *e = w.edit;
	e->setFocus();
	VERIFY(QTest::qWaitForWindowExposed(&w));
	w.activateWindow();
	QTest::qWaitForWindowActive(&w);
	e->setFocus();
	VERIFY(w.source().isEmpty());
	if (app.arguments().contains("--drop030"))
	{
		const auto first = temp.filePath("文件 A.MD"), second = temp.filePath("B.txt");
		for (const auto &name : {first, second})
		{
			QFile f(name);
			VERIFY(f.open(QIODevice::WriteOnly));
			VERIFY(f.write(name == first ? "first" : "second") > 0);
		}
		auto dropFiles = [](QWidget *widget, const QStringList &files)
		{
			QMimeData data;
			QList<QUrl> urls;
			for (const auto &file : files)
				urls.append(QUrl::fromLocalFile(file));
			data.setUrls(urls);
			const auto pos = widget->rect().center();
			const auto actions = Qt::CopyAction | Qt::MoveAction;
			QDragEnterEvent enter(pos, actions, &data, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(widget, &enter);
			if (!enter.isAccepted())
				return false;
			QDragMoveEvent move(pos, actions, &data, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(widget, &move);
			QDropEvent drop(pos, actions, &data, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(widget, &drop);
			return move.isAccepted() && drop.isAccepted() && drop.dropAction() == Qt::CopyAction;
		};
		w.findChild<QAction *>("settings")->trigger();
		VERIFY(dropFiles(&w, {first}));
		VERIFY(w.source() == "first" && e->isVisible());
		e->moveCursor(QTextCursor::End);
		e->insertPlainText(" draft");
		VERIFY(dropFiles(e->viewport(), {first, second, second}));
		VERIFY(w.source() == "first draft" && e->document()->isModified());
		QList<Window *> opened;
		for (auto widget : QApplication::topLevelWidgets())
			if (auto win = dynamic_cast<Window *>(widget); win && win != &w)
				opened.append(win);
		VERIFY(opened.size() == 1 && opened.first()->source() == "second");
		opened.first()->close();
		VERIFY(QFile::exists(first) && QFile::exists(second));
		const auto picture = temp.filePath("picture.png");
		QImage image(16, 16, QImage::Format_RGB32);
		image.fill(Qt::red);
		VERIFY(image.save(picture));
		VERIFY(dropFiles(e->viewport(), {picture}));
		VERIFY(w.source().contains("picture.png") && w.source().contains("!["));
		return 0;
	}
	if (app.arguments().contains("--features210"))
    {
        VERIFY(locale_ui::choose({},QLocale("fr_FR"))=="en");
        VERIFY(locale_ui::choose({},QLocale("zh_HK"))=="zh_TW");
        VERIFY(locale_ui::choose({},QLocale("zh_CN"))=="zh_CN");
        VERIFY(locale_ui::choose("ja",QLocale("en_US"))=="ja");
        for(auto id:{"ja","zh_TW","en"}){
            locale_ui::initialize(id);
            VERIFY(QString(uiText("设置"))!="设置");
        }
        locale_ui::initialize("zh_CN");
        e->setPlainText("abc");
        QTest::keyClick(e,Qt::Key_2,Qt::ControlModifier);
        VERIFY(w.source()=="## abc");
        QTest::keyClick(e,Qt::Key_6,Qt::ControlModifier);
        VERIFY(w.source()=="###### abc");
        QKeyEvent keypad(QEvent::KeyPress, Qt::Key_1, Qt::ControlModifier | Qt::KeypadModifier, "1");
        QApplication::sendEvent(e, &keypad);
        VERIFY(w.source()=="###### abc");
        e->undo();
        VERIFY(w.source()=="## abc");
        e->setPlainText("one\n\n## two\n~~~\ncode\n~~~\nthree");
        VERIFY(settle(e));
        e->selectAll();
        QTest::keyClick(e, Qt::Key_3, Qt::ControlModifier);
        VERIFY(w.source()=="### one\n\n### two\n~~~\ncode\n~~~\n### three");
        e->undo();
        VERIFY(w.source()=="one\n\n## two\n~~~\ncode\n~~~\nthree");
        QImage image(120,80,QImage::Format_RGB32);
        image.fill(Qt::green);
        auto picture=temp.filePath("cover.png");
        VERIFY(image.save(picture));
        e->setBase(temp.path());
        e->setPlainText("[![preview](cover.png)](https://example.org/watch?v=123)\nend");
        e->moveCursor(QTextCursor::End);
        VERIFY(settle(e) && e->previewText(0).contains(QChar::ObjectReplacementCharacter));
        auto click=QPoint(e->viewport()->width()/2,48);
        VERIFY(e->linkAt(click)=="https://example.org/watch?v=123");
        e->setPlainText("<video src=\"https://example.org/movie.mp4\" poster=\"cover.png\"></video>\nend");
        e->moveCursor(QTextCursor::End);
        VERIFY(settle(e) && e->previewText(0).contains(QChar::ObjectReplacementCharacter));
        VERIFY(e->linkAt(click)=="https://example.org/movie.mp4");
        e->setPlainText(R"(<iframe src="//player.bilibili.com/player.html?bvid=BV1GPX1YpErE&amp;p=2&amp;cover=cover.png"></iframe>
end)");
        e->moveCursor(QTextCursor::End);
        VERIFY(settle(e) && e->previewText(0).contains(QChar::ObjectReplacementCharacter));
        VERIFY(e->linkAt(click)=="https://www.bilibili.com/video/BV1GPX1YpErE/?p=2");
        w.findChild<QAction *>("settings")->trigger();
        auto language=w.findChild<QComboBox *>("language");
        VERIFY(language && language->count()==4);
        for (int i=1; i<language->count(); ++i)
            VERIFY(language->itemText(i-1) < language->itemText(i));
        language->setCurrentIndex(language->findData("ja"));
        w.findChild<QListWidget *>("sections")->setCurrentRow(2);
        w.findChild<QLineEdit *>("wallpaper")->setText(picture);
        w.findChild<QLineEdit *>("accent")->setText("#e56a60");
        auto hasAccent = [](QWidget *widget) {
            auto img = widget->grab().toImage();
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (img.pixelColor(x, y) == QColor("#e56a60"))
                        return true;
            return false;
        };
        auto nav = w.findChild<QListWidget *>("sections");
        nav->setCurrentRow(1);
        QTest::qWait(50);
        VERIFY(language->isVisible() && hasAccent(language));
        VERIFY(language->parentWidget()->grab().save("language030.png"));
        language->showPopup();
        QTest::qWait(50);
        VERIFY(language->view()->isVisible() && hasAccent(language->view()->viewport()));
        VERIFY(language->view()->grab().save("languagePopup030.png"));
        language->hidePopup();
        nav->setCurrentRow(2);
        bool sliderAccent = false;
        QTimer::singleShot(50,[&](){
            if(auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){
                if(auto slider=dialog->findChild<QSlider*>("cropZoom")){
                    slider->setValue(200);
                    sliderAccent = hasAccent(slider);
                }
                dialog->accept();
            }
        });
        w.findChild<QPushButton *>("cropBackground")->click();
        VERIFY(sliderAccent);
        w.findChild<QPushButton *>("back")->click();
        QSettings saved(ini,QSettings::IniFormat);
        VERIFY(saved.value("view/language").toString()=="ja");
        auto crop=saved.value("view/crop").toRectF();
        VERIFY(crop.isValid() && crop.width()<=0.51 && crop.height()<=0.51);
        VERIFY(QImage(picture).size()==image.size());
        locale_ui::initialize(locale_ui::choose(saved.value("view/language").toString()));
        Window reopened(ini);
        reopened.findChild<QAction *>("settings")->trigger();
        VERIFY(reopened.findChild<QComboBox *>("language")->currentData().toString()=="ja");
        VERIFY(reopened.findChild<QPushButton *>("cropBackground")->text()=="切り抜き…");
        VERIFY(reopened.findChild<QLineEdit *>("wallpaper")->text()==picture);
        return 0;
    }
    if (app.arguments().contains("--markdown029"))
	{
		e->setPlainText(
			">> 嵌套\n[跳转][a]\n\n[a]: https://example.org \"标题\"\n\\*字\\*\n正文\n    hello\n\t  world\nend");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		VERIFY(e->previewText(0).trimmed() == "嵌套");
		VERIFY(e->previewText(1) == "跳转");
		VERIFY(e->previewText(4) == "*字*");
		VERIFY(e->previewText(6) == "hello\n  world");
		e->setTextCursor(QTextCursor(e->document()->findBlockByNumber(1)));
		QTest::keyClick(e, Qt::Key_F12);
		VERIFY(e->textCursor().blockNumber() == 3);
		e->setPlainText("first\n\nsecond");
		e->doubleBreak = true;
		e->setTextCursor(QTextCursor(e->document()->lastBlock()));
		VERIFY(settle(e));
		QTest::keyClick(e, Qt::Key_Backspace);
		VERIFY(w.source() == "firstsecond");
		e->undo();
		VERIFY(w.source() == "first\n\nsecond");
		e->setPlainText("~~~markdown\n> quote\n**literal**\n~~~\nend");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && !e->rendered(1) && !e->rendered(2));
		e->setPlainText("abcdefghi\n\nx\n\nabcdefghi");
		QTextCursor caret(e->document());
		caret.setPosition(5);
		e->setTextCursor(caret);
		VERIFY(settle(e));
		QTest::keyClick(e, Qt::Key_Down, Qt::KeypadModifier);
		QTest::keyClick(e, Qt::Key_Down, Qt::KeypadModifier);
		VERIFY(e->textCursor().blockNumber() == 4 && e->textCursor().positionInBlock() == 5);
		e->setPlainText("<iframe src=\"//player.bilibili.com/player.html?bvid=BV1GPX1YpErE&p=1\"></iframe>\nend");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->previewText(0).contains("BV1GPX1YpErE"));
		e->setPlainText("[](#中文标题)\n\n# 中文标题\nend");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::ControlModifier,
						  e->cursorRect(QTextCursor(e->document()->begin())).center() + QPoint(7, 0));
		VERIFY(e->textCursor().blockNumber() == 2);
		e->setPlainText("|A|B|");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(settle(e));
		auto row = e->findChild<QToolButton *>("deleteRow");
		auto col = e->findChild<QToolButton *>("deleteColumn");
		VERIFY(row && col && row->isEnabled() && col->isEnabled());
		auto original = w.source();
		row->click();
		VERIFY(settle(e) && w.source().count('\n') == original.count('\n') - 1);
		e->undo();
		VERIFY(settle(e) && w.source() == original);
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(65, 42));
		VERIFY(col->isVisible());
		col->click();
		VERIFY(settle(e) && !w.source().contains("A") && w.source().contains("B") && e->rendered(0));
		return 0;
	}
	if (app.arguments().contains("--projection"))
	{
		VERIFY(e->imageFolder == ".images");
		e->firstIndent = true;
		e->setSourceMode(true);
		e->setPlainText("文字\n> 引用");
		VERIFY(settle(e));
		VERIFY(e->cursorRect(QTextCursor(e->document()->begin())).x() >
			   e->cursorRect(QTextCursor(e->document()->lastBlock())).x() + 10);
		e->firstIndent = false;
		e->setSourceMode(false);
		e->setPlainText("![](<");
		e->moveCursor(QTextCursor::End);
		QMimeData url;
		url.setText("https://example.org/path?a=1");
		url.setHtml("<code>https://example.org/path?a=1</code>");
		e->insertFromMimeData(&url);
		VERIFY(w.source() == "![](<https://example.org/path?a=1");
		e->setPlainText("[](cn.bing.com)\nend");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->previewText(0).contains("cn.bing.com"));
		e->setPlainText("~~~py");
		e->moveCursor(QTextCursor::End);
		QTest::qWait(40);
		auto languages = e->findChild<QListWidget *>("pathChoices");
		VERIFY(languages && languages->isVisible() && languages->item(0)->text() == "python");
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "~~~python");
		e->setPlainText("test\n\n\n\n");
		e->document()->setModified(true);
		for (bool sourceMode : {false, true})
		{
			e->setSourceMode(sourceMode);
			e->setPlainText(QString("视觉换行测试").repeated(100));
			VERIFY(settle(e));
			auto layout = e->document()->begin().layout();
			VERIFY(layout->lineCount() > 2);
			auto visual = layout->lineAt(1);
			int start = visual.textStart(), end = start + visual.textLength();
			e->selectVisualLine(e->cursorRect(QTextCursor(e->document()->begin())).top() + int(visual.y() + 1));
			VERIFY(e->textCursor().selectionStart() == start && e->textCursor().selectionEnd() == end);
		}
		e->setSourceMode(false);
		auto htmlFile = temp.filePath("export.html");
		e->setPlainText("# 示例\n\n~~~mermaid\ngraph TB\nA-->B\n~~~");
		e->document()->setModified(true);
		VERIFY(w.exportHtml(htmlFile) && e->document()->isModified());
		QFile html(htmlFile);
		VERIFY(html.open(QIODevice::ReadOnly));
		auto exported = html.readAll();
		VERIFY(exported.contains("data:image/svg+xml;base64,") && exported.contains("示例"));
		for (int mode : {1, 2, 4, 5, 6, 7})
		{
			auto output = temp.filePath("mode" + QString::number(mode) +
										(mode < 3	? ".html"
										 : mode < 6 ? ".pdf"
													: ".docx"));
			VERIFY(w.exportDocument(output, mode));
			QFile input(output);
			VERIFY(input.open(QIODevice::ReadOnly));
			auto bytes = input.readAll();
			if (mode >= 4 && app.arguments().contains("--keep-exports"))
			{
				QFile copy(QFileInfo(output).fileName());
				VERIFY(copy.open(QIODevice::WriteOnly) && copy.write(bytes) == bytes.size());
			}
			if (mode < 3)
			{
				VERIFY(!bytes.contains("<style") && !bytes.contains(" style="));
				VERIFY(bytes.contains("stylesheet") == (mode == 2));
			}
			else
				VERIFY(bytes.startsWith(mode < 6 ? "%PDF" : "PK"));
		}
		auto mainFile = temp.filePath("main.md");
		e->setPlainText("[other](other.md)\n\n![photo](pic.png)");
		e->document()->setModified(true);
		VERIFY(w.save(mainFile));
		QFile linked(temp.filePath("other.md"));
		VERIFY(linked.open(QIODevice::WriteOnly));
		linked.write("[return](main.md)");
		linked.close();
		QImage assetImage(5, 5, QImage::Format_RGB32);
		assetImage.fill(Qt::red);
		VERIFY(assetImage.save(temp.filePath("pic.png")));
		VERIFY(w.exportDocument(temp.filePath("site"), 3));
		QFile page(temp.filePath("site/main.html"));
		VERIFY(page.open(QIODevice::ReadOnly) && page.readAll().contains("other.html"));
		VERIFY(QFileInfo::exists(temp.filePath("site/other.html")) && QFileInfo::exists(temp.filePath("site/pic.png")));
		VERIFY(w.load({}));
		e->setPlainText("test\n\n\n\n");
		e->document()->setModified(true);
		VERIFY(w.save(temp.filePath("tail.md")) && w.source() == "test\n\n");
		VERIFY(w.load({}));
		QMessageBox notice(QMessageBox::Information, "测试", "弹窗", QMessageBox::Ok, &w);
		notice.show();
		QTest::qWait(60);
		VERIFY(notice.property("glassImage").isValid() &&
			   notice.styleSheet().contains(w.property("accent").toString()));
		notice.close();
		e->setFocus();
		auto point = [&](int n, int column)
		{
			QTextCursor c(e->document()->findBlockByNumber(n));
			c.setPosition(c.position() + column);
			return e->cursorRect(c).center();
		};
		e->setPlainText("abc\nabc\nabc");
		VERIFY(settle(e));
		QTest::mousePress(e->viewport(), Qt::LeftButton, Qt::AltModifier, point(0, 1));
		QTest::mouseRelease(e->viewport(), Qt::LeftButton, Qt::AltModifier, point(2, 2));
		VERIFY(e->sourceMode() && e->extraSelections().size() == 3);
		QTest::keyClicks(e, "XY");
		VERIFY(w.source() == "aXYc\naXYc\naXYc");
		QTest::keyClick(e, Qt::Key_Backspace);
		VERIFY(w.source() == "aXc\naXc\naXc");
		QTest::keyClick(e, Qt::Key_Escape);
		e->undo();
		VERIFY(w.source() == "aXYc\naXYc\naXYc");
		e->setPlainText("ab\nab\nab");
		VERIFY(settle(e));
		QTest::mousePress(e->viewport(), Qt::LeftButton, Qt::AltModifier, point(0, 1));
		QTest::mouseRelease(e->viewport(), Qt::LeftButton, Qt::AltModifier, point(2, 1));
		VERIFY(e->extraSelections().isEmpty());
		QInputMethodEvent commit;
		commit.setCommitString("山茶");
		QApplication::sendEvent(e, &commit);
		VERIFY(w.source() == "a山茶b\na山茶b\na山茶b");
		QTest::keyClick(e, Qt::Key_Delete);
		VERIFY(w.source() == "a山茶\na山茶\na山茶");
		QTest::keyClick(e, Qt::Key_Escape);
		e->setPlainText("中英文\nabcdef\n123456");
		VERIFY(settle(e));
		auto endPoint = point(1, 1);
		endPoint.setX(point(0, 2).x());
		auto expected = e->cursorForPosition(endPoint).positionInBlock();
		QTest::mousePress(e->viewport(), Qt::LeftButton, Qt::AltModifier, point(0, 0));
		QTest::mouseRelease(e->viewport(), Qt::LeftButton, Qt::AltModifier, endPoint);
		VERIFY(e->extraSelections().size() == 2 && e->extraSelections()[1].cursor.selectedText().size() == expected);
		QTest::keyClick(e, Qt::Key_Escape);
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, point(0, 1));
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::AltModifier, point(2, 2));
		QTest::keyClicks(e, "zz");
		VERIFY(w.source() == "中zz英文\nabcdef\n12zz3456");
		QTest::keyClick(e, Qt::Key_Escape);
		VERIFY(!e->sourceMode());
		e->setPlainText("abc\ndef");
		VERIFY(settle(e));
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(8, point(0, 0).y()));
		VERIFY(e->textCursor().selectedText() == QString("abc") + QChar(QChar::ParagraphSeparator));
		e->setPlainText("> ");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "> > ");
		e->insertPlainText("test");
		QTest::keyClick(e, Qt::Key_Return);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "> > test\n> ");
		e->setPlainText("1. one\n2. ");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "1. one\n\t1. ");
		e->insertPlainText("child");
		QTest::keyClick(e, Qt::Key_Return);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "1. one\n\t1. child\n2. ");
		QImage photo(170, 410, QImage::Format_RGB32);
		photo.fill("#fa027b");
		VERIFY(photo.save(temp.filePath("center.png")));
		e->setBase(temp.path());
		e->setPlainText("top\n![](./center.png)\nmid\n![](./center.png)\nend\n![](./center.png)\nbottom");
		VERIFY(settle(e) && e->rendered(1));
		auto photoBar = w.findChild<QScrollBar *>("edgeScroll");
		for (int repeat = 0; repeat < 3; ++repeat)
		{
			auto center = QPoint(e->viewport()->width() / 2, point(1, 0).y() + 60);
			auto capture = e->viewport()->grab().toImage();
			VERIFY(capture.pixelColor(center * capture.devicePixelRatio()) == QColor("#fa027b"));
			QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, center);
			VERIFY(settle(e) && !e->rendered(1));
			QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, point(0, 0));
			VERIFY(settle(e) && e->rendered(1) && photoBar->maximum() > 0);
			photoBar->setValue(photoBar->maximum());
			VERIFY(settle(e) && point(6, 0).y() >= 0 && point(6, 0).y() < e->viewport()->height());
			photoBar->setValue(0);
			VERIFY(settle(e));
		}
		e->setBase({});
		QString graph = "top\n```mermaid\ngraph TD\n";
		for (int i = 0; i < 18; ++i)
			graph += QString("A%1-->A%2\n").arg(i).arg(i + 1);
		e->setPlainText(graph + "```\nbottom");
		VERIFY(settle(e) && e->rendered(1));
		auto edge = w.findChild<QScrollBar *>("edgeScroll");
		VERIFY(edge && edge->maximum() > 0);
		edge->setValue(edge->maximum() / 2);
		VERIFY(settle(e) && edge->value() > 0);
		edge->setValue(edge->maximum());
		VERIFY(settle(e) && e->cursorRect(QTextCursor(e->document()->lastBlock())).bottom() <= e->viewport()->height());
		edge->setValue(0);
		e->setPlainText("top\n```mermaid\ngraph LR\nA-->B\n" + QString("\n").repeated(25) + "```\nbottom");
		VERIFY(settle(e) && e->rendered(1) && !edge->isVisible());
		VERIFY(e->cursorRect(QTextCursor(e->document()->lastBlock())).top() < 300);
		e->setPlainText("aa\nbb");
		e->selectAll();
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "\taa\n\tbb");
		e->undo();
		VERIFY(w.source() == "aa\nbb");
		e->setPlainText("test");
		e->selectAll();
		QTest::keyClicks(e, "*");
		VERIFY(w.source() == "*test*");
		e->setPlainText("    abc");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "    abc\n\n    ");
		e->setPlainText("");
		auto view = w.findChild<QAction *>("outlineMode");
		auto toggle = w.findChild<QAction *>("showBreaks");
		VERIFY(view->isChecked() && toggle->isChecked() && e->doubleBreak);
		view->trigger();
		toggle->trigger();
		Window reopened(ini);
		VERIFY(!reopened.findChild<QAction *>("outlineMode")->isChecked());
		VERIFY(!reopened.findChild<QAction *>("showBreaks")->isChecked());
		e->setPlainText("第一段");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		e->insertPlainText("下一段");
		VERIFY(w.source() == "第一段\n\n下一段");
		QTest::keyClick(e, Qt::Key_Up);
		VERIFY(e->textCursor().blockNumber() == 0);
		QTest::keyClick(e, Qt::Key_Down);
		VERIFY(e->textCursor().blockNumber() == 2);
		e->moveCursor(QTextCursor::StartOfBlock);
		QTest::keyClick(e, Qt::Key_Left);
		VERIFY(e->textCursor().blockNumber() == 0);
		QTest::keyClick(e, Qt::Key_Right);
		VERIFY(e->textCursor().blockNumber() == 2);
		w.findChild<QAction *>("settings")->trigger();
		auto nav = w.findChild<QListWidget *>("sections");
		nav->setCurrentRow(1);
		w.findChild<QCheckBox *>("doubleBreak")->click();
		nav->setCurrentRow(2);
		QImage image(100, 100, QImage::Format_RGB32);
		image.fill("#497C95");
		auto picture = temp.filePath("paper.png");
		VERIFY(image.save(picture));
		w.findChild<QLineEdit *>("wallpaper")->setText(picture);
		w.findChild<QCheckBox *>("imageEnabled")->click();
		nav->setCurrentRow(4);
		QTest::qWait(60);
		VERIFY(w.grab().save("disabled-info-ui.png"));
		w.findChild<QPushButton *>("back")->click();
		VERIFY(!e->doubleBreak && e->backdrop->image.isNull() && e->backdrop->file == picture);
		e->setPlainText("甲");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "甲\n");
		e->insertPlainText("① 第一项");
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source().endsWith("第一项\n\n② "));
		w.findChild<QAction *>("settings")->trigger();
		w.findChild<QCheckBox *>("imageEnabled")->click();
		w.findChild<QPushButton *>("back")->click();
		VERIFY(!e->backdrop->image.isNull());
		auto raw = QString("这是一段文字，公式 $E=mc^2$ 和 \\(a^2+b^2=c^2\\) 仍然显示。");
		e->setPlainText(raw);
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->activeFormulas() == 2);
		VERIFY(w.grab().save("active-math-ui.png"));
		e->setPlainText(raw + "\n下一行");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->rendered(0));
		auto startOfSecond = e->cursorRect(QTextCursor(e->document()->firstBlock())).topLeft();
		auto x =
			e->fontMetrics().horizontalAdvance("这是一段文字，公式  和 ") + qRound(e->fontMetrics().height() * 4.6);
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier,
						  startOfSecond + QPoint(x, e->fontMetrics().height() / 2));
		VERIFY(settle(e) && e->activeFormulas() == 1 && e->textCursor().position() >= raw.indexOf("\\("));
		e->setPlainText(raw);
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));

		auto c = e->textCursor();
		c.setPosition(raw.indexOf('$'));
		e->setTextCursor(c);
		VERIFY(settle(e) && e->activeFormulas() == 1 && w.source() == raw);
		c.setPosition(raw.indexOf('$') - 1);
		e->setTextCursor(c);
		VERIFY(settle(e) && e->activeFormulas() == 2);
		e->setSourceMode(true);
		VERIFY(settle(e) && !e->activeFormulas());
		e->setSourceMode(false);
		const QString markup = "<table>\n<caption>颜色表</caption>\n<thead>\n<tr>\n<th>颜色</th>\n<th>用途</th>\n</"
							   "tr>\n</thead>\n<tbody id=\"body\">\n<tr><td "
							   "style=\"color:#F486A5\">#F486A5</td><td>山茶花</td></tr>\n</tbody>\n</table>\n\n下一段";
		e->setPlainText(markup);
		VERIFY(settle(e) && w.grab().save("markup-ui.png"));
		auto hasPink = [](const QImage &image)
		{
			int count = 0;
			for (int y = 0; y < image.height(); ++y)
				for (int x = 0; x < image.width(); ++x)
					if (image.pixelColor(x, y) == QColor("#F486A5"))
						++count;
			return count > 30;
		};
		VERIFY(hasPink(e->viewport()->grab().toImage()));
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->rendered(11) && w.source() == markup);
		VERIFY(w.grab().save("compact-ui.png"));
		VERIFY(hasPink(e->viewport()->grab().toImage()));
		return 0;
	}
	if (app.arguments().contains("--information"))
	{
		e->setPlainText("|项目|结果|");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(settle(e));
		auto cell = e->findChild<QLineEdit *>("tableCell");
		VERIFY(cell && cell->hasFocus() && e->rendered(0));
		QTest::keyClicks(cell, "A B");
		VERIFY(w.source().contains("| A B |"));
		cell->selectAll();
		QTest::keyClicks(cell, "A");
		QTest::keyClick(cell, Qt::Key_Tab);
		QTest::keyClicks(cell, "B");
		VERIFY(w.source().contains("| A | B |"));
		e->findChild<QToolButton *>("addColumn")->click();
		QTest::keyClicks(cell, "C");
		QTest::keyClick(cell, Qt::Key_Return);
		QTest::keyClicks(cell, "D");
		VERIFY(w.source().contains("C") && w.source().contains("D") && e->rendered(2));
		VERIFY(w.grab().save("table-ui.png"));
		QTest::keyClick(cell, Qt::Key_Return, Qt::ControlModifier);
		VERIFY(!cell->isVisible());
		VERIFY(settle(e));
		QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(65, 42));
		VERIFY(cell->isVisible() && cell->text() == "项目");
		QTest::keyClick(cell, Qt::Key_Escape);
		e->setPlainText("[](https://example.com) "
						"**粗体**\n<table>\n<caption>表格标题</caption>\n<thead><tr><th>列一</th></tr></"
						"thead>\n<tbody></tbody>\n</table>\n末行");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		VERIFY(e->previewText(0).contains("https://example.com") && !e->previewText(0).contains("[]("));
		VERIFY(e->previewText(1).contains("表格标题") && e->previewText(1).contains("列一"));
		e->setPlainText("<script>\nconst grid=document.getElementById('grid');\n"
						"for(let i=1;i<=50;i++){const div=document.createElement('div');"
						"let cp=i<=20?0x2460+i-1:i<=35?0x3251+i-21:0x32b1+i-36;"
						"div.innerHTML='<span>'+String.fromCodePoint(cp)+'</span><span>&amp;#'+cp+';</"
						"span>';grid.appendChild(div);}\n</script>\n结尾");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		auto js = e->findChild<QToolButton *>("scriptPreview");
		VERIFY(js && !e->rendered(0));
		js->click();
		VERIFY(QTest::qWaitFor(
			[&]
			{
				return e->rendered(0);
			},
			5000));
		VERIFY(w.grab().save("script-ui.png"));
		VERIFY(e->previewText(0).contains("㊿") && e->previewText(0).contains("&#9312;"));
		w.findChild<QToolButton *>("zoomIn")->click();
		VERIFY(e->zoomPercent() == 110);
		bool custom = false;
		QTimer::singleShot(120,
						   [&]
						   {
							   auto popup = QApplication::activePopupWidget();
							   if (!popup)
								   return;
							   auto field = popup->findChild<QSpinBox *>("customZoom");
							   if (field)
							   {
								   custom = true;
								   field->selectAll();
								   QTest::keyClicks(field, "137");
								   QTest::keyClick(field, Qt::Key_Return);
							   }
							   popup->close();
						   });
		w.findChild<QToolButton *>("zoomPercent")->click();
		VERIFY(custom && e->zoomPercent() == 137);
		e->setZoom(100);
		auto folder = temp.filePath("移动");
		VERIFY(QDir().mkpath(folder));
		auto path = temp.filePath("文档.md");
		VERIFY(QDir().mkpath(temp.filePath("assets/sub")));
		QFile resource(temp.filePath("assets/sub/image.txt"));
		VERIFY(resource.open(QIODevice::WriteOnly));
		resource.write("Image");
		resource.close();
		QFile child(temp.filePath("assets/nested.md"));
		VERIFY(child.open(QIODevice::WriteOnly));
		child.write("[asset](./sub/image.txt) [cycle](./nested.md)");
		child.close();
		e->setPlainText("# 中文\n\n[链接](./assets/nested.md)\n");
		e->document()->setModified(true);
		VERIFY(w.save(path));
		auto input = w.findChild<QLineEdit *>("search");
		input->setText("旧搜索");
		auto encoding = w.findChild<QToolButton *>("encoding");
		encoding->click();
		VERIFY(w.grab().save("encoding-ui.png"));
		QTest::keyClick(input, Qt::Key_Down);
		QTest::keyClick(input, Qt::Key_Return);
		QTest::keyClicks(input, "GBK");
		QTest::keyClick(input, Qt::Key_Return);
		VERIFY(encoding->text() == "GBK" && input->text() == "旧搜索");
		VERIFY(cam::Document::open(QFileInfo(path).filesystemFilePath(), cam::Encoding::GBK).text ==
			   w.source().toStdWString());
		QTest::qWait(50);
		encoding->click();
		auto chooser = w.findChild<QListWidget *>("encodingOptions");
		QTest::mouseClick(chooser->viewport(), Qt::LeftButton, Qt::NoModifier,
						  chooser->visualItemRect(chooser->item(0)).center());
		QTest::qWait(50);
		chooser = w.findChild<QListWidget *>("encodingOptions");
		VERIFY(chooser && chooser->isVisible() && chooser->count() > 2);
		QTest::keyClicks(input, "GBK");
		QTest::keyClick(input, Qt::Key_Return);
		VERIFY(encoding->text() == "GBK" && input->text() == "旧搜索" && w.source().contains("中文"));
		w.findChild<QAction *>("settings")->trigger();
		w.findChild<QListWidget *>("sections")->setCurrentRow(4);
		QTest::qWait(80);
		VERIFY(w.grab().save("info-ui.png"));
		w.findChild<QToolButton *>("protect")->click();
		VERIFY(e->isReadOnly());
		QTest::qWait(40);
		w.findChild<QToolButton *>("protect")->click();
		VERIFY(!e->isReadOnly());
		w.findChild<QPushButton *>("back")->click();
		auto confirm = []
		{
			QTimer::singleShot(80,
							   []
							   {
								   if (auto m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
									   m->button(QMessageBox::Ok)->click();
							   });
		};
		confirm();
		VERIFY(w.relocate(folder, true, true));
		VERIFY(QFileInfo::exists(folder + "/assets/sub/image.txt") && QFileInfo::exists(resource.fileName()) &&
			   !QFileInfo::exists(path));
		auto more = temp.filePath("移动2");
		VERIFY(QDir().mkpath(more));
		confirm();
		VERIFY(w.relocate(more, true, false));
		VERIFY(QFileInfo::exists(more + "/assets/sub/image.txt") &&
			   !QFileInfo::exists(folder + "/assets/sub/image.txt"));
		return 0;
	}
	if (app.arguments().contains("--v020"))
	{
		auto locate = [&](QString text)
		{
			auto c = e->textCursor();
			c.setPosition(w.source().indexOf(text));
			e->setTextCursor(c);
		};
		const QString linked = "[链接](https://example.org) 后面的正文";
		e->setPlainText(linked);
		locate("链接");
		VERIFY(settle(e));
		bool styled = false;
		for (auto part : e->document()->firstBlock().layout()->formats())
			if (part.start <= 1 && part.start + part.length > 1 && part.format.fontUnderline() &&
				part.format.foreground().color() != e->palette().text().color())
				styled = true;
		VERIFY(styled);
		auto words = w.findChild<QToolButton *>("wordCount");
		VERIFY(words && words->text().contains("不含标注"));
		words->click();
		VERIFY(!words->text().contains("不含标注"));
		e->setPlainText("1. 父级\n\t1. 子级\n\t1. 第二\n1. 父级２");
		locate("第二");
		e->moveCursor(QTextCursor::EndOfBlock);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "1. 父级\n\t1. 子级\n\t2. 第二\n\t3. \n2. 父级２");
		e->undo();
		VERIFY(w.source() == "1. 父级\n\t1. 子级\n\t1. 第二\n1. 父级２");
		e->setPlainText("①一\n\n②二\n\n②三");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source().endsWith("③三\n\n④"));
		e->setPlainText("");
		e->literalTab = true;
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "\t");
		e->literalTab = false;
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "\t    ");
		const QString tabs = "\t正文\t末尾\n~~~cpp\n\tint x;\n~~~";
		VERIFY(editing::convertTabs(tabs, 1) == "    正文\t末尾\n~~~cpp\n\tint x;\n~~~");
		VERIFY(editing::convertTabs(tabs, 3) == "\t正文&#9;末尾\n~~~cpp\n\tint x;\n~~~");
		VERIFY(editing::convertTabs(tabs, 4) == "\t正文\t末尾\n~~~cpp\n    int x;\n~~~");
		VERIFY(editing::convertAI(R"(文本 \(a+b\) 与 `\(literal\)`)") == "文本 $a+b$ 与 `\\(literal\\)`");
		e->setPlainText("text");
		e->moveCursor(QTextCursor::Start);
		e->insertFormula();
		VERIFY(w.source() == "$$\n\n$$\n\ntext");
		e->setPlainText("text");
		e->moveCursor(QTextCursor::End);
		e->insertFormula();
		VERIFY(w.source() == "text$$" && e->textCursor().position() == 5);
		e->setPlainText("abc\n\n123");
		e->moveCursor(QTextCursor::End);
		VERIFY(w.save(temp.filePath("shared.md")));
		auto duplicate = w.findChild<QToolButton *>("newWindow");
		VERIFY(duplicate);
		duplicate->click();
		QTest::qWait(150);
		Window *other = nullptr;
		for (auto widget : QApplication::topLevelWidgets())
			if (auto candidate = dynamic_cast<Window *>(widget); candidate && candidate != &w && candidate->isVisible())
				other = candidate;
		VERIFY(other && other->source() == w.source());
		other->edit->moveCursor(QTextCursor::End);
		other->edit->insertPlainText("测试");
		VERIFY(other->source() == w.source());
		e->moveCursor(QTextCursor::Start);
		e->insertPlainText("开头");
		VERIFY(other->source() == w.source());
		e->undo();
		VERIFY(other->source() == w.source() && w.source() == "abc\n\n123测试");
		VERIFY(other->save(temp.filePath("shared.md")) && !e->document()->isModified());
		other->edit->insertPlainText("!");
		VERIFY(e->document()->isModified() && w.source() == other->source());
		other->close();
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		VERIFY(w.isVisible() && w.save(temp.filePath("shared.md")));
		QImage tiny(40, 20, QImage::Format_RGB32);
		tiny.fill(Qt::red);
		auto img = temp.filePath("test img.png");
		VERIFY(tiny.save(img));
		e->setPlainText("");
		QMimeData mime;
		mime.setUrls({QUrl::fromLocalFile(img)});
		e->insertFromMimeData(&mime);
		VERIFY(w.source() == "![](./test%20img.png)" || w.source() == "![](test%20img.png)");
		e->insertPlainText("\n尾行");
		VERIFY(settle(e) && e->rendered(0));
		e->setPlainText("1. ![](" + editing::mdPath(img) + ")\n\n尾行");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->rendered(0));
		e->setPlainText("");
		e->imageInSameFolder = false;
		e->imageFolder = "images";
		QMimeData pixels;
		pixels.setImageData(tiny);
		QTimer::singleShot(80,
						   []
						   {
							   if (auto dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget()))
							   {
								   dialog->setTextValue("clipboard");
								   dialog->accept();
							   }
						   });
		e->insertFromMimeData(&pixels);
		VERIFY(QFileInfo::exists(temp.filePath("images/clipboard.png")) && w.source() == "![](./images/clipboard.png)");
		e->setPlainText("");
		QMimeData remote;
		remote.setUrls({QUrl("https://example.org/picture.png")});
		QTimer::singleShot(80,
						   []
						   {
							   if (auto dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
								   dialog->button(QMessageBox::No)->click();
						   });
		e->insertFromMimeData(&remote);
		VERIFY(w.source() == "![](https://example.org/picture.png)");
		e->setPlainText("1. ![](" + editing::mdPath(img) + ")\n\n尾行");
		e->moveCursor(QTextCursor::End);
		auto settings = w.findChild<QAction *>("customize");
		VERIFY(settings);
		settings->trigger();
		auto bodyFont = w.findChild<QFontComboBox *>("family");
		auto sameUI = w.findChild<QCheckBox *>("sameUI");
		auto sameBody = w.findChild<QCheckBox *>("sameBody");
		VERIFY(bodyFont && sameUI && sameBody && !sameUI->isChecked() && !sameBody->isEnabled() &&
			   bodyFont->isEnabled());
		VERIFY(bodyFont->currentFont().family() == "KaiTi");
		w.findChild<QListWidget *>("components")->setCurrentRow(1);
		VERIFY(sameBody->isChecked() && !sameUI->isChecked() && !bodyFont->isEnabled());
		sameUI->setChecked(true);
		VERIFY(!sameBody->isChecked() && !bodyFont->isEnabled());
		sameUI->setChecked(false);
		VERIFY(bodyFont->isEnabled());
		VERIFY(w.grab().save("v020-font-inheritance.png"));
		w.findChild<QPushButton *>("back")->click();
		VERIFY(e->isVisible() && w.source().startsWith("1. ![]("));
		e->setZoom(137);
		VERIFY(w.save(temp.filePath("shared.md")));
		w.close();
		Window restored(ini);
		VERIFY(restored.edit->zoomPercent() == 137);
		return 0;
	}
	if (app.arguments().contains("--start"))
	{
		auto open = w.findChild<QAction *>("openDocument");
		VERIFY(open);
		open->trigger();
		QTest::qWait(70);
		auto sections = w.findChild<QListWidget *>("sections");
		VERIFY(sections && sections->currentRow() == 0 && sections->item(0)->text() == "开始");
		VERIFY(w.findChild<QToolButton *>("browseDocument")->isVisible());
		const auto fileIcon = w.findChild<QToolButton *>("blankDocument")->icon();
		VERIFY(fileIcon.availableSizes().contains(QSize(256, 256)));
		VERIFY(w.findChild<QToolButton *>("sampleDocument")->icon().cacheKey() == app.windowIcon().cacheKey());
		// Sample the rose band above the white M, allowing for the gradient and ICO rounding.
		const auto badge = fileIcon.pixmap(QSize(256, 256), 1.0).toImage().pixelColor(85, 89);
		const QColor iconRose("#E6447C");
		VERIFY(badge.alpha() > 240 && qAbs(badge.red() - iconRose.red()) < 12 &&
			   qAbs(badge.green() - iconRose.green()) < 12 && qAbs(badge.blue() - iconRose.blue()) < 12);
		VERIFY(w.grab().save("start-ui.png"));
		w.findChild<QToolButton *>("sampleDocument")->click();
		VERIFY(e->isVisible() && !w.source().isEmpty() && settle(e));
		open->trigger();
		w.findChild<QToolButton *>("blankDocument")->click();
		VERIFY(e->isVisible() && !w.source().isEmpty());
		Window *blank = nullptr;
		for (auto widget : QApplication::topLevelWidgets())
			if (auto other = dynamic_cast<Window *>(widget); other && other != &w && other->isVisible())
				blank = other;
		VERIFY(blank && blank->source().isEmpty());
		blank->close();
		VERIFY(w.load({}));
		w.activateWindow();
		open->trigger();
		w.findChild<QListWidget *>("sections")->setCurrentRow(2);
		bool hex = false;
		QTimer::singleShot(120,
						   [&]
						   {
							   auto dialog = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
							   if (!dialog)
								   return;
							   for (auto label : dialog->findChildren<QLabel *>())
								   if (label->text().remove('&') == "Hex(H)：")
									   hex = true;
							   dialog->grab().save("hex-ui.png");
							   dialog->reject();
						   });
		w.findChild<QPushButton *>("chooseAccent")->click();
		VERIFY(hex);
		w.findChild<QPushButton *>("back")->click();
		auto enter = [&](QString line)
		{
			e->setPlainText(line);
			e->moveCursor(QTextCursor::End);
			QTest::keyClick(e, Qt::Key_Return);
			return w.source();
		};
		VERIFY(enter("|a|a|a|") == "|a|a|a|\n| --- | --- | --- |\n|  |  |  |");
		VERIFY(e->textCursor().positionInBlock() == 2);
		e->undo();
		VERIFY(w.source() == "|a|a|a|");
		VERIFY(enter("①第一项") == "①第一项\n\n②");
		VERIFY(enter("⑳ 二十") == "⑳ 二十\n\n㉑ ");
		VERIFY(enter("㉟三十五") == "㉟三十五\n\n㊱");
		VERIFY(enter("② ") == "");
		VERIFY(enter("~~~md\n①示例") == "~~~md\n①示例\n");
		QString html = "甲&#9;乙&#x9;丙 &amp; &lt; &#20013;\n"
					   "正常 <b>粗体</b> <i>斜体</i> <u>下划线</u> H<sub>2</sub>O  x<sup>2</sup><br>换行\n"
					   "<table>\n<tr><td>左</td><td>右</td></tr>\n</table>\n"
					   "①第一个\n② 第二个\n"
					   "|甲|乙|丙|\n|---|---|---|\n|一|二|三|\n"
					   "\x60<b>literal</b>&#9;\x60\n末行";
		e->setPlainText(html);
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && w.source() == html && w.grab().save("html-ui.png"));
		VERIFY(e->previewText(0) == "甲\t乙\t丙 & < 中");
		VERIFY(e->previewText(1).contains("粗体") && !e->previewText(1).contains("<b>"));
		VERIFY(e->previewText(2).contains("右") && e->rendered(5) && e->rendered(6));
		VERIFY(e->previewText(7).contains("甲") && e->previewText(10).contains("<b>literal</b>&#9;"));
		e->setPlainText("$x+$");
		QTextCursor cursor(e->document());
		cursor.setPosition(3);
		e->setTextCursor(cursor);
		QTest::keyClicks(e, "\\");
		auto list = e->findChild<QListWidget *>("pathChoices");
		VERIFY(list->isVisible() && list->verticalScrollBar()->isVisible());
		VERIFY(list->grab().save("choice-scroll-ui.png"));
		return 0;
	}
	if (app.arguments().contains("--controls"))
	{
		auto list = e->findChild<QListWidget *>("pathChoices");
		VERIFY(list);
		auto tryComplete = [&](QString sample)
		{
			int pos = sample.indexOf('|');
			sample.remove(pos, 1);
			e->setPlainText(sample);
			QTextCursor c(e->document());
			c.setPosition(pos);
			e->setTextCursor(c);
			QTest::keyClicks(e, "\\fr");
			return list->isVisible();
		};
		VERIFY(!tryComplete("正文 |"));
		VERIFY(!tryComplete("$x+|"));
		VERIFY(!tryComplete("$x$ | $x$"));
		VERIFY(!tryComplete("\x60$x+|$\x60"));
		VERIFY(!tryComplete("~~~cpp\n$x+|$\n~~~"));
		VERIFY(tryComplete("\\[ \n x+|\n\\]"));
		VERIFY(tryComplete("$$\nx+|\n$$"));
		VERIFY(tryComplete("公式 \\(x+|\\)"));
		VERIFY(tryComplete("公式 $x+|$") && list->currentItem()->text() == "\\frac");
		VERIFY(w.grab().save("latex-list-ui.png"));
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "公式 $x+\\frac$" && !list->isVisible());
		e->undo();
		VERIFY(w.source() == "公式 $x+\\fr$");
		e->setPlainText("- [x] 打开文件\n- [ ] 保存副本\n行内公式 $E=mc^2$。\n下一行");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->rendered(0) && e->rendered(1) && e->rendered(2));
		auto clickTask = [&](int n)
		{
			auto pos = e->cursorRect(QTextCursor(e->document()->findBlockByNumber(n))).center();
			pos.setX(int(e->document()->documentMargin()) + 7);
			QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
		};
		clickTask(0);
		VERIFY(w.source().startsWith("- [ ]"));
		clickTask(1);
		VERIFY(w.source().contains("- [x] 保存"));
		e->undo();
		VERIFY(w.source().contains("- [ ] 保存"));
		e->undo();
		VERIFY(w.source().startsWith("- [x]"));
		VERIFY(settle(e) && w.grab().save("task-ui.png"));
		Window fresh(temp.filePath("new.ini"));
		fresh.show();
		fresh.findChild<QAction *>("settings")->trigger();
		auto follow = fresh.findChild<QCheckBox *>("followSystem");
		auto mode = fresh.findChild<QCheckBox *>("themeChoice");
		VERIFY(follow && mode && follow->isChecked() && !mode->isEnabled());
		follow->click();
		VERIFY(mode->isEnabled());
		mode->click();
		mode->click();
		fresh.findChild<QListWidget *>("sections")->setCurrentRow(2);
		auto combo = fresh.findChild<QFontComboBox *>("uiFont");
		QTest::qWait(100);
		QTest::mouseClick(combo->lineEdit(), Qt::LeftButton);
		QTest::qWait(100);
		VERIFY(combo->completer()->popup()->isVisible());
		combo->lineEdit()->selectAll();
		QTest::keyClicks(combo->lineEdit(), "rial");
		QTest::qWait(90);
		VERIFY(combo->currentText() == "rial" && combo->completer()->completionCount() > 0);
		auto matches = combo->completer()->popup();
		auto candidate = matches->model()->index(0, 0);
		auto expected = candidate.data().toString();
		QTest::mouseClick(matches->viewport(), Qt::LeftButton, Qt::NoModifier, matches->visualRect(candidate).center());
		QTest::qWait(80);
		VERIFY(combo->currentText() == expected);
		fresh.findChild<QSpinBox *>("brightnessValue")->setFocus();
		VERIFY(fresh.grab().save("accent-ui.png"));
		return 0;
	}
	if (app.arguments().contains("--writing"))
	{
		VERIFY(w.windowIcon().availableSizes().contains(QSize(256, 256)));
		VERIFY(w.property("accent").toString() == "#f486a5");
		auto folder = temp.filePath("links");
		QDir dir(folder);
		VERIFY(QDir().mkpath(folder + "/bee"));
		for (QString name : {"a file.md", "cat.md", "bee/inner.md"})
		{
			QFile f(dir.filePath(name));
			VERIFY(f.open(QIODevice::WriteOnly));
		}
		w.resize(1100, 760);
		VERIFY(w.save(dir.filePath("doc.md")));
		e->setFocus();
		QTest::qWait(80);
		QTest::keyClicks(e, "[](");
		QTest::keyClicks(e, "./");
		auto list = e->findChild<QListWidget *>("pathChoices");
		VERIFY(list && list->isVisible() && list->count() == 4);
		VERIFY(list->item(0)->text() == "a file.md" && list->item(1)->text() == "bee/" &&
			   list->item(2)->text() == "cat.md");
		auto pos = e->textCursor().position();
		QTest::keyClick(e, Qt::Key_Down);
		VERIFY(list->currentRow() == 1 && e->textCursor().position() == pos);
		QTest::keyClick(e, Qt::Key_Up);
		VERIFY(list->currentRow() == 0 && e->textCursor().position() == pos);
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "[](./a%20file.md)" && !list->isVisible());
		e->undo();
		VERIFY(w.source() == "[](./");
		QTest::keyClicks(e, "b");
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "[](./bee/" && list->isVisible());
		QTest::keyClick(e, Qt::Key_Tab);
		VERIFY(w.source() == "[](./bee/inner.md)");
		e->setPlainText("");
		QTest::keyClicks(e, "[](https://example.org/");
		VERIFY(!list->isVisible());
		e->setPlainText("> 引用");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "> 引用\n> ");
		e->insertPlainText("继续");
		QTest::keyClick(e, Qt::Key_Return);
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "> 引用\n> 继续\n");
		e->insertPlainText("1. 一\n1. 二");
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source().endsWith("2. 二\n3. "));
		e->undo();
		VERIFY(w.source().endsWith("1. 二"));
		auto format = [&](int line, QString part)
		{
			auto b = e->document()->findBlockByNumber(line);
			int offset = b.text().indexOf(part);
			for (auto f : b.layout()->formats())
				if (f.start <= offset && offset < f.start + f.length)
					return f.format;
			return QTextCharFormat();
		};
		e->setPlainText("> 引用\n> 第二行\n1. 一\n1. 二\n~~~py\ndef square(x): return x*x\n~~~\n~~~js\nconst square = "
						"x => x*x;\n~~~\n中文 **强调** 和 *斜体*");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		VERIFY(format(5, "square").foreground().color() == QColor("#DCDCAA"));
		VERIFY(format(8, "square").foreground().color() == QColor("#DCDCAA"));
		VERIFY(format(10, "强调").font().bold() && format(10, "斜体").font().italic());
		VERIFY(w.grab().save("writing-ui.png"));
		QTest::keyClick(e, Qt::Key_Return);
		QTest::keyClicks(e, "![](./");
		VERIFY(list->isVisible());
		VERIFY(w.grab().save("paths-ui.png"));
		QTest::keyClick(e, Qt::Key_Escape);
		VERIFY(!list->isVisible());
		e->setPlainText("段落 `inline` 测试\n> 引用\n最后一行");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->rendered(0) && e->rendered(1));
		QTest::keyClick(e, Qt::Key_Return);
		e->viewport()->grab();
		VERIFY(e->rendered(0) && e->rendered(1));
		VERIFY(w.save(dir.filePath("doc.md")));
		auto view = w.findChild<QAction *>("outlineMode");
		VERIFY(view && view->text() == "视图");
		VERIFY(view->isChecked());
		auto tabs = w.findChild<QTabBar *>("viewTabs");
		VERIFY(tabs && tabs->count() == 2);
		tabs->setCurrentIndex(1);
		auto files = w.findChild<QListWidget *>("folderFiles");
		VERIFY(files && files->isVisible() && files->count() == 5 && files->item(0)->text() == "..");
		VERIFY(!files->item(1)->icon().isNull());
		VERIFY(files->item(3)->text() == "doc.md" && files->item(4)->text() == "bee");
		files->itemActivated(files->item(4));
		VERIFY(files->count() == 2 && files->item(1)->text() == "inner.md");
		files->itemActivated(files->item(0));
		VERIFY(files->count() == 5);
		files->itemActivated(files->item(1));
		VERIFY(w.source().isEmpty() && w.windowTitle().contains("a file.md"));
		VERIFY(w.load(dir.filePath("doc.md")));
		w.findChild<QAction *>("showBreaks")->trigger();
		VERIFY(settle(e) && w.grab().save("files-ui.png"));
		w.findChild<QAction *>("settings")->trigger();
		auto nav = w.findChild<QListWidget *>("sections");
		nav->setCurrentRow(3);
		QTest::qWait(80);
		auto title = w.findChild<QLabel *>("documentName");
		VERIFY(title->isVisible() && title->text().contains("已保存到这台电脑"));
		auto reset = w.findChild<QPushButton *>("resetStyle");
		VERIFY(reset->isFlat() && reset->isVisible());
		auto spacing = w.findChild<QDoubleSpinBox *>("lineSpacing");
		auto sizeControl = w.findChild<QDoubleSpinBox *>("fontPoints");
		auto indent = w.findChild<QCheckBox *>("firstIndent");
		VERIFY(spacing && sizeControl && indent);
		spacing->setValue(2);
		indent->setChecked(true);
		reset->click();
		VERIFY(spacing->value() == 1 && !indent->isChecked());

		VERIFY(w.grab().save("components-ui.png"));
		nav->setCurrentRow(2);
		auto fonts = w.findChild<QFontComboBox *>("uiFont");
		fonts->showPopup();
		QTest::qWait(90);
		auto popup = fonts->view()->window();
		VERIFY(popup->property("glassImage").isValid() && popup->grab().save("glass-ui.png"));
		fonts->hidePopup();
		nav->setCurrentRow(1);
		auto themes = w.findChild<QCheckBox *>("themeChoice");
		themes->setChecked(false);
		QTest::qWait(80);
		VERIFY(w.property("lightUI").toBool() && w.grab().save("general-ui.png"));
		nav->setCurrentRow(2);
		fonts->showPopup();
		QTest::qWait(80);
		VERIFY(popup->grab().save("glass-light-ui.png"));
		fonts->hidePopup();
		nav->setCurrentRow(1);
		themes->setChecked(true);
		QTest::qWait(80);
		VERIFY(!w.property("lightUI").toBool() && w.grab().save("restored-ui.png"));
		QColorDialog dialog(&w);
		dialog.setOption(QColorDialog::DontUseNativeDialog);
		dialog.setWindowTitle("强调色");
		dialog.show();
		QTest::qWait(100);
		QString labels;
		for (auto l : dialog.findChildren<QLabel *>())
			labels += l->text();
		for (auto b : dialog.findChildren<QPushButton *>())
			labels += b->text();
		VERIFY(dialog.grab().save("colors-ui.png"));
		VERIFY(!labels.contains("Basic colors", Qt::CaseInsensitive) && labels.contains("确定") &&
			   labels.contains("取消"));
		dialog.close();
		return 0;
	}
	if (app.arguments().contains("--fontmath"))
	{
		auto settings = w.findChild<QAction *>("settings");
		auto page = [&](int n)
		{
			settings->trigger();
			w.findChild<QListWidget *>("sections")->setCurrentRow(n);
			QTest::qWait(80);
		};
		w.resize(1150, 780);
		page(2);
		auto choice = w.findChild<QFontComboBox *>("uiFont");
		auto nav = w.findChild<QListWidget *>("sections");
		auto back = w.findChild<QPushButton *>("back");
		auto family = QFontDatabase::hasFamily("Consolas") ? QString("Consolas") : QString("Arial");
		choice->setCurrentFont(QFont(family));
		QTest::qWait(100);
		VERIFY(w.grab().save("typeface-ui.png"));
		for (auto control : w.findChild<QWidget *>("preferences")->findChildren<QWidget *>())
		{
			if (!control->isVisible() || control->isWindow())
				continue;
			if (!qobject_cast<QLabel *>(control) && !qobject_cast<QAbstractButton *>(control) &&
				!qobject_cast<QLineEdit *>(control) && control != nav && control != choice)
				continue;
			if (control->font().family() != family)
				std::cerr << control->metaObject()->className() << " " << control->objectName().toStdString() << " "
						  << control->font().family().toStdString() << "\n";
			VERIFY(control->font().family() == family);
		}
		VERIFY(e->font().family() != family);
		VERIFY(!w.findChild<QDialogButtonBox *>());
		nav->setCurrentRow(4);
		auto scripts = w.findChild<QLabel *>("scriptLanguages");
		VERIFY(scripts && w.findChild<QLabel *>("scriptPreviewInfo")->text().contains("JavaScript") &&
			   scripts->text().contains("PowerShell"));
		auto about = w.findChild<QLabel *>("aboutText");
		VERIFY(about && about->openExternalLinks() && about->text().contains("本程序为【山茶花】系列作品"));
		VERIFY(about->text().contains("https://github.com/yukigamau/camelliaMd") &&
			   about->text().contains(QUrl::fromLocalFile(app.applicationDirPath() + "/licenses")
										  .toString(QUrl::FullyEncoded)
										  .toHtmlEscaped()));
		VERIFY(w.grab().save("about-ui.png"));
		// Intercept link activation in the test instead of launching external applications.
		about->setOpenExternalLinks(false);
		QStringList activated;
		QObject::connect(about, &QLabel::linkActivated, about,
						 [&](QString url)
						 {
							 activated << url;
						 });
		auto links = about->grab().toImage();
		auto scale = links.devicePixelRatio();
		for (int y = 0; y < links.height() && activated.size() < 2; ++y)
		{
			for (int x = 0; x < links.width(); ++x)
			{
				if (links.pixelColor(x, y) != QColor("#66ccff"))
					continue;
				auto point = QPoint(qRound(x / scale), qRound(y / scale));
				QTest::mouseClick(about, Qt::LeftButton, Qt::NoModifier, point);
				activated.removeDuplicates();
				break;
			}
		}
		VERIFY(activated.size() == 2);
		VERIFY(QUrl(activated[0]).toLocalFile() == app.applicationDirPath() + "/licenses");
		VERIFY(activated[1] == "https://github.com/yukigamau/camelliaMd");
		about->setOpenExternalLinks(true);
		back->click();
		VERIFY(w.findChild<QLineEdit *>("search")->font().family() == family);
		VERIFY(w.findChild<QCheckBox *>("automatic")->font().family() == family);
		VERIFY(w.statusBar()->findChild<QLabel *>()->font().family() == family);
		page(2);
		VERIFY(w.findChild<QListWidget *>("sections")->font().family() == family);
		w.findChild<QPushButton *>("back")->click();
		auto missing = temp.filePath("missing.ini");
		QSettings(missing, QSettings::IniFormat).setValue("view/font", "ImpossibleFont_Test__123");
		{
			Window fallback(missing);
			VERIFY(fallback.font().family() == ui::defaultFamily());
		}
		ui::applyFont(&w, family);
		const auto raw = QString::fromUtf8(R"MD(# 公式示例

中文 **加粗** 与 \(a^2+b^2=c^2\)，还有 \(\frac{1}{2}\)。

\[
\int_0^1 x^2\,dx = \frac{1}{3}
\]

\[E=mc^2\]

\[x^2+
y^2\]

行内代码：`\(not_math\)`
~~~python
\[literal\]
~~~
原有公式 $x+y$。
\\(escaped\\)
未结束 \(x
光标)MD");
		auto file = temp.filePath("公式.md");
		e->insertPlainText(raw);
		VERIFY(w.save(file) && settle(e));
		std::cerr << "math images " << e->renderedImages() << " errors " << e->errors() << "\n";
		VERIFY(w.grab().save("formulas-ui.png"));
		VERIFY(e->rendered(2) && e->rendered(4) && e->rendered(5) && e->rendered(6) && e->rendered(8));
		VERIFY(e->rendered(10) && e->rendered(11) && e->rendered(17) && e->renderedImages() == 6);
		VERIFY(!e->rendered(15) && !e->errors());
		VERIFY(e->previewText(18) == R"(\(escaped\))" && e->previewText(19) == "未结束 (x");
		VERIFY(texmarks::normalize(R"(\\(escaped\\))") == R"(\\(escaped\\))");
		VERIFY(texmarks::normalize(R"(`\(x\)`)") == R"(`\(x\)`)");
		auto pos = raw.indexOf("int_0");
		auto c = e->textCursor();
		c.setPosition(pos);
		e->setTextCursor(c);
		VERIFY(settle(e) && !e->rendered(5) && e->rendered(8));
		QTest::keyClick(e, Qt::Key_Return, Qt::ShiftModifier);
		VERIFY(w.source().at(pos) == '\n');
		e->undo();
		VERIFY(w.source() == raw);
		e->setSourceMode(true);
		VERIFY(settle(e) && !e->rendered(2) && w.source() == raw);
		e->setSourceMode(false);
		VERIFY(w.save(file) && cam::Document::open(QFileInfo(file).filesystemFilePath()).text == raw.toStdWString());
		return 0;
	}
	if (app.arguments().contains("--caption"))
	{
		auto timer = w.findChild<QTimer *>("saveTimer");
		auto automatic = w.findChild<QCheckBox *>("automatic");
		auto search = w.findChild<QLineEdit *>("search");
		auto title = w.findChild<QLabel *>("documentName");
		auto close = w.findChild<QToolButton *>("closeWindow");
		auto maximize = w.findChild<QToolButton *>("maximize");
		VERIFY(timer && automatic && search && title && close && maximize);
		VERIFY(timer->isActive() && timer->interval() == 600000 && automatic->isChecked());
		QTest::mouseClick(maximize, Qt::LeftButton);
		VERIFY(QTest::qWaitFor(
			[&]
			{
				return w.isMaximized();
			}));
		QTest::qWait(150);
		auto corner = w.screen()->availableGeometry().topRight();
		QEnterEvent enter(QPointF(2, 2), QPointF(2, 2), QPointF(corner));
		QApplication::sendEvent(close, &enter);
		VERIFY(close->grab().toImage().pixelColor(4, 4) == QColor("#c42b1c"));
		QEvent leave(QEvent::Leave);
		QApplication::sendEvent(close, &leave);
		VERIFY(w.childAt(w.mapFromGlobal(corner)) == close);
		VERIFY(w.childAt(w.width() - 1, 0) == close);
		auto file = temp.filePath("山茶花.md");
		QString raw = "# 🌺 测试**粗体**与[链接](https://example.org)\n\n再试粗体与链接\n\n<u>下划线</u>测试\n";
		e->insertPlainText(raw);
		timer->setInterval(80);
		QTest::qWait(140);
		VERIFY(e->document()->isModified() && w.source() == raw);
		VERIFY(w.save(file) && settle(e));
		VERIFY(title->text().contains("山茶花.md") && title->text().contains("已保存到这台电脑"));
		QTest::keyClick(e, Qt::Key_F, Qt::ControlModifier);
		VERIFY(search->hasFocus());
		search->setText("试粗体与链接");
		QTest::keyClick(search, Qt::Key_Return);
		VERIFY(e->textCursor().selectedText() == "试**粗体**与[链接");
		QTest::keyClick(search, Qt::Key_Return);
		VERIFY(e->textCursor().selectedText() == "试粗体与链接");
		QTest::keyClick(search, Qt::Key_Return, Qt::ShiftModifier);
		VERIFY(e->textCursor().blockNumber() == 0);
		VERIFY(w.grab().save("caption-ui.png"));
		search->setText("下划线测试");
		QTest::keyClick(search, Qt::Key_Return);
		VERIFY(e->textCursor().selectedText() == "下划线</u>测试");
		auto skip = w.findChild<QAction *>("ignoreMarkdown");
		VERIFY(skip && skip->isChecked());
		skip->trigger();
		search->setText("example.org");
		QTest::keyClick(search, Qt::Key_Return);
		VERIFY(e->textCursor().selectedText() == "example.org" && w.source() == raw && !e->document()->isModified());
		QTest::keyClick(search, Qt::Key_Escape);
		VERIFY(e->hasFocus());
		e->moveCursor(QTextCursor::End);
		e->insertPlainText("写入");
		VERIFY(QTest::qWaitFor(
			[&]
			{
				return !e->document()->isModified();
			},
			2000));
		VERIFY(cam::Document::open(QFileInfo(file).filesystemFilePath()).text == w.source().toStdWString());
		QTest::mouseClick(automatic, Qt::LeftButton);
		VERIFY(!timer->isActive());
		e->insertPlainText("暂停");
		QTest::qWait(160);
		VERIFY(e->document()->isModified());
		QTest::keyClick(e, Qt::Key_S, Qt::ControlModifier);
		VERIFY(!e->document()->isModified());
		QFile disk(file);
		VERIFY(disk.open(QIODevice::WriteOnly));
		disk.write("external");
		disk.close();
		e->insertPlainText("冲突");
		automatic->click();
		QTest::qWait(200);
		VERIFY(cam::Document::open(QFileInfo(file).filesystemFilePath()).text == L"external" &&
			   e->document()->isModified());
		e->undo();
		VERIFY(!e->document()->isModified());
		VERIFY(w.load({}));
		auto settings = w.findChild<QAction *>("settings");
		settings->trigger();
		w.findChild<QSpinBox *>("saveInterval")->setValue(3);
		w.findChild<QListWidget *>("sections")->setCurrentRow(2);
		QImage img(600, 400, QImage::Format_RGB32);
		for (int y = 0; y < 400; ++y)
			for (int x = 0; x < 600; ++x)
				img.setPixelColor(x, y, QColor::fromHsv((x / 70 * 38 + y / 60 * 33) % 360, 185, 180));
		auto picture = temp.filePath("测试.png");
		VERIFY(img.save(picture));
		auto field = w.findChild<QLineEdit *>("wallpaper");
		auto sample = [&]
		{
			QTest::qWait(100);
			return w.grab().toImage().pixelColor(90, 10);
		};
		auto base = sample();
		field->setText(picture);
		auto frosted = sample();
		VERIFY(frosted != base && w.grab().save("acrylic-ui.png"));
		w.findChild<QCheckBox *>("blur0")->click();
		VERIFY(sample() != frosted);
		field->clear();
		VERIFY(sample() == base);
		field->setText(picture);
		w.findChild<QPushButton *>("back")->click();
		VERIFY(timer->interval() == 180000);
		VERIFY(settle(e));
		auto snapshot = w.grab().toImage();
		VERIFY(snapshot.pixelColor(snapshot.width() / 2, snapshot.height() - 8) != QColor("#141414"));
		settings->trigger();
		w.findChild<QLineEdit *>("wallpaper")->clear();
		QTest::keyClick(&w, Qt::Key_Escape);
		VERIFY(!e->backdrop->image.isNull());
		Window check(ini);
		VERIFY(check.findChild<QTimer *>("saveTimer")->interval() == 180000);
		QTest::mouseClick(close, Qt::LeftButton, Qt::NoModifier, close->rect().topRight());
		VERIFY(!w.isVisible());
		return 0;
	}
	if (app.arguments().contains("--preferences"))
	{
		auto settings = w.findChild<QAction *>("settings");
		auto page = [&](int n)
		{
			settings->trigger();
			w.findChild<QListWidget *>("sections")->setCurrentRow(n);
			QTest::qWait(70);
		};
		auto back = [&]
		{
			w.findChild<QPushButton *>("back")->click();
			QTest::qWait(100);
		};
		auto picture = temp.filePath("背景.png");
		QImage img(120, 80, QImage::Format_RGB32);
		img.fill(QColor("#528e98"));
		VERIFY(img.save(picture));
		w.showMaximized();
		page(2);
		auto choice = w.findChild<QFontComboBox *>("uiFont");
		VERIFY(choice->isEditable());
		choice->lineEdit()->selectAll();
		QTest::keyClicks(choice->lineEdit(), "rial");
		QTest::qWait(80);
		VERIFY(choice->completer()->completionCount() > 0);
		choice->completer()->popup()->hide();
		choice->setCurrentFont(QFont("Arial"));
		choice->showPopup();
		QTest::qWait(60);
		auto view = choice->view();
		VERIFY(view->window()->width() == choice->width() && choice->width() < w.width());
		auto index = choice->model()->index(choice->findText("Consolas"), 0);
		view->scrollTo(index);
		QTest::qWait(40);
		QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, view->visualRect(index).center());
		QTest::qWait(60);
		VERIFY(choice->currentFont().family() == "Consolas");
		auto slider = w.findChild<QSlider *>("brightness");
		auto spin = w.findChild<QSpinBox *>("brightnessValue");
		spin->setValue(-51);
		QTest::keyClick(slider, Qt::Key_Right);
		VERIFY(spin->value() == -50 && slider->value() == -50);
		slider->setValue(0);
		w.findChild<QLineEdit *>("wallpaper")->setText(picture);
		VERIFY(slider->value() == 0);
		w.findChild<QLineEdit *>("accent")->setText("#e56a60");
		w.findChild<QListWidget *>("sections")->setCurrentRow(3);
		w.findChild<QCheckBox *>("sameUI")->setChecked(false);
		w.findChild<QFontComboBox *>("family")->setCurrentFont(QFont("Arial"));
		back();
		VERIFY(w.font().family() == "Consolas" && e->font().family() == "Arial");
		VERIFY(settle(e));
		auto marks = w.findChild<QToolButton *>("marksButton");
		VERIFY(marks);
		QEnterEvent enter(QPointF(1, 1), QPointF(1, 1), QPointF(1, 1));
		QApplication::sendEvent(marks, &enter);
		auto icon = marks->icon().pixmap(72, 72).toImage();
		bool tinted = false;
		for (int y = 0; y < icon.height(); ++y)
			for (int x = 0; x < icon.width(); ++x)
				tinted |= icon.pixelColor(x, y) == QColor("#e56a60");
		VERIFY(tinted);
		QEvent leave(QEvent::Leave);
		QApplication::sendEvent(marks, &leave);
		auto bg = w.grab().toImage();
		bg.save("background-ui.png");
		VERIFY(bg.pixelColor(bg.width() / 2, bg.height() / 2) == QColor("#528e98"));
		page(2);
		VERIFY(w.grab().save("wallpaper-ui.png"));
		auto sections = w.findChild<QListWidget *>("sections");
		sections->setCurrentRow(0);
		QTest::qWait(70);
		VERIFY(w.grab().save("header-ui.png"));
		auto oldSize = w.size();
		w.resize(960, 610);
		sections->setCurrentRow(3);
		QTest::qWait(70);
		VERIFY(w.findChild<QListWidget *>("components")->verticalScrollBar()->isVisible());
		VERIFY(w.grab().save("scroll-ui.png"));
		w.resize(oldSize);
		sections->setCurrentRow(2);
		w.findChild<QLineEdit *>("wallpaper")->clear();
		w.findChild<QCheckBox *>("themeChoice")->setChecked(false);
		back();
		VERIFY(e->palette().base().color() == Qt::white);
		auto styleFile = temp.filePath("styles.json");
		auto styles = appearance::load(ini, false);
		VERIFY(styles.value(0).family == "Arial" && appearance::exportStyles(styleFile, styles));
		styles.clear();
		VERIFY(appearance::importStyles(styleFile, styles) && styles.value(0).family == "Arial");
		Window check(ini);
		check.show();
		VERIFY(QTest::qWaitForWindowExposed(&check));
		VERIFY(check.font().family() == "Consolas" && check.edit->palette().base().color() == Qt::white);
		check.close();
		w.showNormal();
		w.resize(990, 640);
		QString lines;
		for (int i = 0; i < 180; ++i)
			lines += QString("Markdown 段落 %1\n").arg(i);
		auto a = temp.filePath("文档.md");
		auto b = temp.filePath("第二份.md");
		e->setPlainText(lines);
		e->document()->setModified(true);
		VERIFY(w.save(a) && settle(e));
		auto resumeCursor = QTextCursor(e->document()->findBlockByNumber(68));
		resumeCursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, 3);
		e->setTextCursor(resumeCursor);
		e->verticalScrollBar()->setValue(65);
		VERIFY(settle(e));
		int editorY = e->y();
		auto edge = w.findChild<QScrollBar *>("edgeScroll");
		VERIFY(edge->isVisible() && edge->geometry().right() == w.centralWidget()->width() - 1);
		int previous = e->topBlock().blockNumber();
		VERIFY(previous > 0 && w.load({}) && w.load(a) && settle(e));
		auto hint = w.findChild<QPushButton *>("welcome");
		VERIFY(hint->isVisible() && e->topBlock().blockNumber() == 0 && e->y() == editorY);
		VERIFY(w.grab().save("resume-ui.png"));
		hint->click();
		VERIFY(settle(e) && e->topBlock().blockNumber() == previous);
		VERIFY(e->textCursor().blockNumber() == 68 && e->textCursor().positionInBlock() == 3);
		VERIFY(w.save(b) && w.load({}));
		page(0);
		auto tree = w.findChild<QTreeWidget *>("recentFiles");
		VERIFY(tree->topLevelItemCount() == 2);
		QTest::mouseClick(
			tree->viewport(), Qt::LeftButton, Qt::NoModifier,
			QPoint(tree->columnViewportPosition(1) + 10, tree->visualItemRect(tree->topLevelItem(0)).center().y()));
		VERIFY(tree->topLevelItem(0)->text(1) == "★");
		auto itemRect = tree->visualItemRect(tree->topLevelItem(1));
		auto pos = itemRect.center();
		auto target = tree->viewport();
		auto before = target->grab(itemRect).toImage();
		QMouseEvent hover(QEvent::MouseMove, pos, target->mapToGlobal(pos), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
		QApplication::sendEvent(target, &hover);
		VERIFY(target->grab(itemRect).toImage() != before);
		QTest::qWait(70);
		VERIFY(w.grab().save("history-ui.png"));
		w.findChild<QCheckBox *>("resume")->setChecked(true);
		back();
		Reading visits;
		VERIFY(visits.load(ini + ".history.json") && visits.entries.size() == 2);
		VERIFY(visits.save(temp.filePath("history.json")));
		Reading copy;
		VERIFY(copy.load(temp.filePath("history.json"), true) && copy.entries[Reading::key(a)].block == previous);
		Window reopened(ini);
		VERIFY(reopened.load(a));
		reopened.show();
		VERIFY(settle(reopened.edit) && reopened.edit->topBlock().blockNumber() == previous);
		return 0;
	}
	if (app.arguments().contains("--breaks"))
	{
		w.resize(840, 480);
		auto toggle = w.findChild<QAction *>("showBreaks");
		VERIFY(toggle && toggle->isCheckable() && toggle->isChecked());
		toggle->trigger();
		e->setPlainText("~~~cpp\nint x;\nint y;\n~~~\n");
		e->setTextCursor(QTextCursor(e->document()->findBlockByNumber(1)));
		QTest::keyClick(e, Qt::Key_A, Qt::ControlModifier);
		VERIFY(e->textCursor().selection().toPlainText() == "int x;\nint y;");
		e->setPlainText("body `code` end");
		auto codeCursor = e->textCursor();
		codeCursor.setPosition(7);
		e->setTextCursor(codeCursor);
		QTest::keyClick(e, Qt::Key_A, Qt::ControlModifier);
		VERIFY(e->textCursor().selectedText() == "code");
		e->setPlainText("第一行");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return, Qt::ShiftModifier);
		VERIFY(w.source() == "第一行\n    ");
		e->undo();
		VERIFY(w.source() == "第一行");
		e->redo();
		e->insertPlainText("第二行");
		QTest::keyClick(e, Qt::Key_Return);
		VERIFY(w.source() == "第一行\n    第二行\n\n    ");
		auto file = temp.filePath("breaks.md");
		VERIFY(w.save(file) && w.load(file) && w.source() == "第一行\n    第二行\n\n    ");
		auto c = e->textCursor();
		c.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, 2);
		e->setTextCursor(c);
		toggle->trigger();
		VERIFY(toggle->isChecked() && settle(e));
		VERIFY(e->textCursor().selectedText() == "第一" && !e->document()->isModified());
		VERIFY(Window(ini).findChild<QAction *>("showBreaks")->isChecked());
		VERIFY(w.save(file) && w.load(file) && w.source() == "第一行\n    第二行\n\n    ");
		e->setPlainText("~~~cpp\nint x;");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		QTest::keyClick(e, Qt::Key_Return, Qt::ShiftModifier);
		VERIFY(w.source() == "~~~cpp\nint x;\n");
		w.statusBar()->clearMessage();
		e->setPlainText("$$\na+b");
		e->moveCursor(QTextCursor::End);
		QTest::keyClick(e, Qt::Key_Return, Qt::ShiftModifier);
		VERIFY(w.source() == "$$\na+b\n");
		const QString breaks = "Word\nWord  \nWord\n\nWord\n";
		e->setPlainText(breaks);
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e));
		auto rowTop = [&](int n)
		{
			return e->cursorRect(QTextCursor(e->document()->findBlockByNumber(n))).top();
		};
		const int step = rowTop(1) - rowTop(0);
		const int distance = rowTop(4) - rowTop(2);
		VERIFY(qAbs(distance - step) <= 1 && rowTop(3) == rowTop(4));
		auto marks = e->viewport()->grab().toImage();
		toggle->trigger();
		VERIFY(settle(e) && rowTop(4) - rowTop(2) == distance && w.source() == breaks);
		auto plain = e->viewport()->grab().toImage();
		auto markBounds = [&](int row, int stop)
		{
			QRect pixels;
			auto scale = marks.devicePixelRatio();
			const int top = qRound(rowTop(row) * scale), bottom = qRound(rowTop(stop) * scale);
			if (marks.size() != plain.size() || top < 0 || bottom > marks.height())
				return pixels;
			for (int y = top; y < bottom; ++y)
				for (int x = 0; x < marks.width(); ++x)
					if (marks.pixel(x, y) != plain.pixel(x, y))
						pixels |= QRect(x, y, 1, 1);
			return pixels;
		};
		auto soft = markBounds(0, 1), hard = markBounds(1, 2), para = markBounds(2, 3);
		VERIFY(!soft.isEmpty() && !hard.isEmpty() && !para.isEmpty());
		VERIFY(markBounds(3, 4).isEmpty());
		VERIFY(hard.width() > 0 && qAbs(para.width() - hard.width()) <= 2);
		VERIFY(qAbs(hard.left() - para.left()) < 5 * marks.devicePixelRatio());
		toggle->trigger();
		QString demo = "# 换行与段落\n\n单换行，下一行紧接着写。\n按 **Shift + Enter** 换行并缩进。  "
					   "\n这里用双换行结束这一段。\n\n"
					   "当一段文字超过编辑区可用的宽度时，编辑器会自动折行。调整窗口宽度可以改变折行位置，自动折行处不"
					   "会出现额外标记。\n\n"
					   "~~~cpp\nint main() {\n    return 0;\n}\n~~~\n";
		e->setPlainText(demo);
		// Keep both sample rows visible even when font fallback increases line height.
		e->moveCursor(QTextCursor::Start);
		e->ensureCursorVisible();
		VERIFY(settle(e) && e->rendered(3) && toggle->isChecked());
		VERIFY(rowTop(2) >= 0 && rowTop(4) <= e->viewport()->height());
		VERIFY(w.grab().save("breaks-ui.png"));
		marks = e->viewport()->grab().toImage();
		const int demoTop = rowTop(2), demoMiddle = rowTop(3), demoBottom = rowTop(4);
		toggle->trigger();
		VERIFY(settle(e) && !toggle->isChecked());
		VERIFY(rowTop(2) == demoTop && rowTop(3) == demoMiddle && rowTop(4) == demoBottom);
		plain = e->viewport()->grab().toImage();
		// Compare entire blocks, including wrapped lines, without assuming a fully
		// opaque glyph pixel on every font rasterizer.
		VERIFY(!markBounds(2, 3).isEmpty());
		VERIFY(!markBounds(3, 4).isEmpty());
		toggle->trigger();
		e->moveCursor(QTextCursor::End);
		w.findChild<QAction *>("lightTheme")->trigger();
		e->setZoom(120);
		VERIFY(settle(e) && toggle->isChecked() && w.source() == demo);
		e->setZoom(100);
		e->insertPlainText("末尾");
		toggle->trigger();
		VERIFY(!toggle->isChecked() && settle(e));
		e->undo();
		VERIFY(w.source() == demo);
		return 0;
	}
	if (app.arguments().contains("--navigation"))
	{
		w.resize(1080, 680);
		const QString doc = "前言：按章节整理课程笔记。\n\n# 数据结构与算法\n\n本节介绍常用的查找方法。\n\n"
							"## **查找**与 *排序*\n\n### <u>二分查找</u>\n\n在有序数组中查找元素。\n\n"
							"### [快速排序](guide.md)\n\n~~~cpp\n# not a title\nint main() { return 0; }\n~~~\n\n"
							"## 复杂度分析\n\n# 课后练习\n\n###### 补充材料\n";
		e->setPlainText(doc);
		VERIFY(w.findChild<QAction *>("outlineMode")->isChecked());
		QTest::qWait(180);
		auto tree = w.findChild<QTreeWidget *>("headings");
		auto top = w.findChild<QToolButton *>("preface");
		VERIFY(tree && tree->isVisible() && top && top->isVisible());
		VERIFY(tree->topLevelItemCount() == 2 && tree->topLevelItem(0)->childCount() == 2);
		auto title = tree->topLevelItem(0)->child(0)->child(0);
		QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualItemRect(title).center());
		VERIFY(e->textCursor().blockNumber() == 8);
		top->click();
		VERIFY(e->textCursor().position() == 0 && settle(e));
		VERIFY(w.grab().save("outline-ui.png"));
		QTest::keyClick(e, Qt::Key_Slash, Qt::ControlModifier);
		VERIFY(settle(e) && !e->rendered(2) && w.source() == doc);
		auto runs = e->document()->findBlockByNumber(2).layout()->formats();
		VERIFY(!runs.isEmpty() && runs.first().format.fontPointSize() == e->font().pointSizeF());
		VERIFY(runs.first().format.foreground().color() == QColor("#66ccff"));
		VERIFY(w.grab().save("source-ui.png"));
		QTest::keyClick(e, Qt::Key_Slash, Qt::ControlModifier);
		VERIFY(settle(e) && e->rendered(2) && !e->document()->isModified());
		auto command = [&](QTreeWidgetItem *item, QChar key, bool enabled = true)
		{
			auto pos = tree->visualItemRect(item).center();
			bool found = false;
			QTimer::singleShot(45,
							   [&]
							   {
								   auto menu = qobject_cast<QMenu *>(app.activePopupWidget());
								   if (!menu)
									   return;
								   for (auto a : menu->actions())
								   {
									   if (a->data().toString() != QString(key))
										   continue;
									   found = a->isEnabled() == enabled;
									   if (enabled && found && key == 'U')
									   {
										   QTimer::singleShot(800, menu, &QMenu::close);
										   QTest::keyClick(menu, Qt::Key_U);
									   }
									   else if (enabled && found)
									   {
										   menu->setActiveAction(a);
										   QTest::keyClick(menu, Qt::Key_Return);
									   }
									   else
										   menu->close();
									   return;
								   }
								   menu->close();
							   });
			QContextMenuEvent ev(QContextMenuEvent::Mouse, pos, tree->viewport()->mapToGlobal(pos));
			QApplication::sendEvent(tree->viewport(), &ev);
			return found;
		};
		QTest::qWait(150);
		VERIFY(command(tree->topLevelItem(1)->child(0), 'U', false));
		VERIFY(command(tree->topLevelItem(0), 'U'));
		VERIFY(w.source().contains("## 复杂度分析\n\n## \n# 课后练习"));
		VERIFY(e->textCursor().block().text() == "## " && e->textCursor().positionInBlock() == 3);
		auto restore = [&]
		{
			e->undo();
			QTest::qWait(170);
			return w.source() == doc;
		};
		VERIFY(restore());
		VERIFY(command(tree->topLevelItem(0)->child(0), 'U'));
		VERIFY(w.source().contains("~~~\n\n### \n## 复杂度分析") && restore());
		VERIFY(command(tree->topLevelItem(1), 'U'));
		VERIFY(w.source().endsWith("###### 补充材料\n## ") && restore());
		VERIFY(command(tree->topLevelItem(0), 'N'));
		VERIFY(w.source().startsWith("前言：按章节整理课程笔记。\n\n# 课后练习"));
		VERIFY(restore());
		VERIFY(command(tree->topLevelItem(0)->child(0), 'T'));
		VERIFY(w.source().contains("#### <u>二分查找") && restore());
		VERIFY(command(tree->topLevelItem(0)->child(0), 'D'));
		VERIFY(!w.source().contains("快速排序") && w.source().contains("## 复杂度分析") && restore());
		VERIFY(command(tree->topLevelItem(0)->child(0), 'M'));
		VERIFY(w.source().contains("\n# **查找**") && restore());
		VERIFY(command(tree->topLevelItem(1), 'V'));
		VERIFY(w.source().indexOf("# 课后练习") < w.source().indexOf("# 数据结构") && restore());
		VERIFY(command(tree->topLevelItem(0), 'B'));
		VERIFY(w.source().contains("# \n# 数据结构") && restore());
		VERIFY(command(tree->topLevelItem(0), 'A'));
		VERIFY(w.source().contains("# \n# 课后练习") && restore());
		VERIFY(command(tree->topLevelItem(0), 'C') && !tree->topLevelItem(0)->isExpanded());
		VERIFY(command(tree->topLevelItem(0), 'E') && tree->topLevelItem(0)->isExpanded());
		auto levelMenu = [&](int n)
		{
			auto pos = tree->visualItemRect(tree->topLevelItem(0)).center();
			QTimer::singleShot(60,
							   [n]
							   {
								   auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
								   if (!menu)
									   return;
								   QTimer::singleShot(1200, menu, &QMenu::close);
								   menu->grab().save("menu-ui.png");
								   QTimer::singleShot(120, menu,
													  [n, menu]
													  {
														  auto levels =
															  qobject_cast<QMenu *>(QApplication::activePopupWidget());
														  if (levels && levels != menu)
														  {
															  if (levels->property("glassImage").isValid())
																  levels->grab().save("submenu-ui.png");
															  QTest::keyClick(levels, Qt::Key_0 + n);
														  }
														  else
															  menu->close();
													  });
								   QTest::keyClick(menu, Qt::Key_H);
							   });
			QContextMenuEvent ev(QContextMenuEvent::Mouse, pos, tree->viewport()->mapToGlobal(pos));
			QApplication::sendEvent(tree->viewport(), &ev);
		};
		levelMenu(2);
		VERIFY(QFileInfo::exists("submenu-ui.png"));
		VERIFY(!tree->topLevelItem(0)->child(0)->isHidden());
		VERIFY(tree->topLevelItem(0)->child(0)->child(0)->isHidden());
		VERIFY(command(tree->topLevelItem(0), 'E'));
		VERIFY(command(tree->topLevelItem(0), 'S'));
		VERIFY(e->textCursor().selectedText().contains("复杂度分析") &&
			   !e->textCursor().selectedText().contains("课后练习"));
		QTest::keyClick(e, Qt::Key_Backslash, Qt::ControlModifier);
		VERIFY(!tree->isVisible());
		w.findChild<QAction *>("settings")->trigger();
		QTest::qWait(70);
		auto sections = w.findChild<QListWidget *>("sections");
		auto back = w.findChild<QPushButton *>("back");
		VERIFY(sections && back && back->text().isEmpty() && back->isFlat());
		auto pos = sections->visualItemRect(sections->item(1)).center();
		auto viewport = sections->viewport();
		QMouseEvent move(QEvent::MouseMove, pos, viewport->mapToGlobal(pos), Qt::NoButton, Qt::NoButton,
						 Qt::NoModifier);
		QApplication::sendEvent(viewport, &move);
		auto navPixels = viewport->grab().toImage();
		auto stripe = [&](int n)
		{
			auto y = sections->visualItemRect(sections->item(n)).center().y();
			auto scale = navPixels.devicePixelRatio();
			return navPixels.pixelColor(qRound(6 * scale), qRound(y * scale));
		};
		VERIFY(stripe(0) == QColor("#f486a5") && stripe(1) == QColor("#777777"));
		VERIFY(w.grab().save("settings-ui.png"));
		QEvent leave(QEvent::Leave);
		QApplication::sendEvent(viewport, &leave);
		navPixels = viewport->grab().toImage();
		VERIFY(stripe(1) == stripe(2));
		VERIFY(sections->currentRow() == 0);
		VERIFY(sections->count() == 7 && sections->item(6)->text() == "导出");
		sections->setCurrentRow(6);
		VERIFY(w.findChild<QPushButton *>("exportMode0")->isVisible());
		VERIFY(w.grab().save("export-ui.png"));
		sections->setCurrentRow(0);
		auto side = w.findChild<QWidget *>("side");
		VERIFY(side && w.findChild<QFrame *>("navBoundary") && sections->item(5)->text().contains("另存为"));
		auto commands = side->findChildren<QPushButton *>();
		VERIFY(commands.size() == 1);
		for (auto button : commands)
			VERIFY(button->isFlat());
		QTest::mouseClick(back, Qt::LeftButton);
		VERIFY(e->isVisible() && w.source() == doc);
		w.findChild<QAction *>("settings")->trigger();
		QTest::qWait(70);
		QTest::keyClick(&w, Qt::Key_Escape);
		VERIFY(e->isVisible() && w.source() == doc);
		return 0;
	}
	if (app.arguments().contains("--appearance"))
	{
		const QString content = "# Camellia\n\n正文和 **强调**\n\n~~~cpp\nint value = 42;\n~~~\n";
		e->setPlainText(content);
		e->setTextCursor(QTextCursor(e->document()->findBlockByNumber(1)));
		auto action = w.findChild<QAction *>("customize");
		VERIFY(action && settle(e));
		action->trigger();
		QTest::qWait(80);
		auto dlg = w.findChild<QWidget *>("preferences");
		VERIFY(dlg && dlg->isVisible() && !app.activeModalWidget());
		{
			auto list = dlg->findChild<QListWidget *>("components");
			auto font = dlg->findChild<QFontComboBox *>("family");
			auto color = dlg->findChild<QLineEdit *>("hex");
			auto bold = dlg->findChild<QCheckBox *>("bold");
			auto italic = dlg->findChild<QCheckBox *>("italic");
			VERIFY(list && font && color && bold && italic);
			color->setText("#ffccee");
			list->setCurrentRow(15);
			italic->setChecked(true);
			list->setCurrentRow(1);
			bold->setChecked(false);
			italic->setChecked(true);
			dlg->findChild<QCheckBox *>("sameBody")->setChecked(false);
			font->setCurrentFont(QFont("Consolas"));
			color->setText("#ff8800");
			VERIFY(dlg->grab().save("appearance-ui.png"));
			// The default body typeface is KaiTi now; opt this document into 同界面
			// so the UI font change still drives the editor font for this check.
			list->setCurrentRow(0);
			dlg->findChild<QCheckBox *>("sameUI")->setChecked(true);
			dlg->findChild<QFontComboBox *>("uiFont")->setCurrentFont(QFont("Arial"));
			dlg->findChild<QPushButton *>("back")->click();
		}
		VERIFY(settle(e) && e->rendered(0) && w.font().family() == "Arial" && e->font().family() == "Arial");
		VERIFY(w.source() == content && !e->document()->isModified());
		VERIFY(e->palette().text().color() == QColor("#ffccee"));
		auto formats = e->document()->findBlockByNumber(5).layout()->formats();
		VERIFY(!formats.empty() && formats.first().format.fontItalic());
		auto image = e->viewport()->grab(QRect(24, 24, 320, 44)).toImage();
		VERIFY(image.save("custom-title.png"));
		int pixels = 0;
		for (int y = 0; y < image.height(); y++)
			for (int x = 0; x < image.width(); x++)
				if (image.pixelColor(x, y) == QColor("#ff8800"))
					++pixels;
		VERIFY(pixels > 10);
		w.findChild<QAction *>("lightTheme")->trigger();
		VERIFY(settle(e) && e->palette().text().color() != QColor("#ffccee"));
		w.findChild<QAction *>("darkTheme")->trigger();
		Window again(ini);
		again.show();
		VERIFY(QTest::qWaitForWindowExposed(&again));
		VERIFY(again.edit->palette().text().color() == QColor("#ffccee"));
		auto reopened = again.findChild<QAction *>("customize");
		VERIFY(reopened);
		VERIFY(again.font().family() == "Arial");
		auto reset = [&](bool accept)
		{
			reopened->trigger();
			auto page = again.findChild<QWidget *>("preferences");
			page->findChild<QPushButton *>("resetStyle")->click();
			if (accept)
				page->findChild<QPushButton *>("back")->click();
			else
				QTest::keyClick(&again, Qt::Key_Escape);
		};
		reset(false);
		VERIFY(again.edit->palette().text().color() == QColor("#ffccee"));
		reset(true);
		VERIFY(again.edit->palette().text().color() == Qt::white);
		return 0;
	}
	if (app.arguments().contains("--preedit"))
	{
		const QString input = "# 标题\n\n**正在输入**\n\n*下一段*";
		e->setPlainText(input);
		auto c = QTextCursor(e->document()->findBlockByNumber(2));
		c.movePosition(QTextCursor::EndOfBlock);
		e->setTextCursor(c);
		VERIFY(settle(e));
		auto stable = [&]
		{
			return e->rendered(0) && !e->rendered(2) && e->rendered(4);
		};
		VERIFY(stable());
		int lost = 0;
		for (QString text : {"z", "zh", "zhon", "zhong", "zhongw", "zhongwen"})
		{
			QInputMethodEvent event(text, {{QInputMethodEvent::Cursor, int(text.size()), 1, {}}});
			QApplication::sendEvent(e, &event);
			if (!stable())
				++lost;
			QTest::qWait(25);
			VERIFY(w.source() == input && stable());
		}
		std::cerr << "preview losses: " << lost << "\n";
		VERIFY(!lost);
		QInputMethodEvent cancel;
		QApplication::sendEvent(e, &cancel);
		VERIFY(settle(e) && stable() && w.source() == input);
		QInputMethodEvent next("zhong", {});
		QApplication::sendEvent(e, &next);
		QInputMethodEvent done;
		done.setCommitString("中");
		QApplication::sendEvent(e, &done);
		VERIFY(settle(e) && stable() && w.source().contains("**中"));
		e->undo();
		VERIFY(w.source() == input);
		return 0;
	}
	if (app.arguments().contains("--resize"))
	{
		bool offscreen = app.platformName() == "offscreen";
		w.resize(760, 520);
		auto nav = w.findChild<QWidget *>("outline");
		VERIFY(nav && nav->isVisible() && settle(e));
		VERIFY(e->geometry().left() == nav->geometry().right() + 17);
		w.findChild<QAction *>("outlineMode")->trigger();
		VERIFY(!nav->isVisible());
		QString content = "文档布局\n\n**窗口宽度**  " + QString("正文随窗口自动换行。").repeated(18) +
						  "\n\n~~~cpp\nint main() {\n    return 0;\n}\n~~~\n";
		e->setPlainText(content);
		auto c = e->textCursor();
		c.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, 2);
		e->setTextCursor(c);
		auto fits = [&]
		{
			const auto area = w.centralWidget()->contentsRect().adjusted(16, 0, -16, 0);
			std::cerr << "window " << w.width() << " editor " << e->width() << " x " << e->height() << "\n";
			auto button = e->findChild<QToolButton *>("copyCode");
			return e->geometry() == area && button && button->isVisible() &&
				   button->geometry().right() > e->viewport()->width() - 40 && e->rendered(2) &&
				   e->textCursor().selectedText() == "文档" && w.source() == content && !e->document()->isModified() &&
				   e->zoomPercent() == 100;
		};
		VERIFY(settle(e) && fits());
		int narrow = e->width();
		w.resize(offscreen ? 2560 : 1320, 640);
		VERIFY(settle(e) && fits() && e->width() > 1020);
		if (offscreen)
		{
			VERIFY(e->viewport()->width() > 2400);
			auto block = e->document()->findBlockByNumber(2);
			int y = e->cursorRect(QTextCursor(block)).top();
			auto strip = e->viewport()->grab(QRect(2100, y, 240, e->fontMetrics().height())).toImage();
			int ink = 0;
			for (int j = 0; j < strip.height(); j++)
				for (int i = 0; i < strip.width(); i++)
					if (qGray(strip.pixel(i, j)) > 100)
						++ink;
			VERIFY(ink > 40);
		}
		else
		{
			w.showMaximized();
			VERIFY(QTest::qWaitFor(
				[&]
				{
					return w.isMaximized();
				}));
			VERIFY(settle(e) && fits());
			VERIFY(w.grab().save("maximized-ui.png"));
			w.showNormal();
			VERIFY(QTest::qWaitFor(
				[&]
				{
					return !w.isMaximized();
				}));
		}
		w.resize(760, 520);
		VERIFY(settle(e) && fits() && e->width() == narrow);
		return 0;
	}
	if (app.arguments().contains("--style"))
	{
		w.resize(820, 555);
		QString sample = "# 二分查找\n\n在**有序数组**里，每次比较都能排除一半的候选元素。\n\n"
						 "~~~cpp\n#include <algorithm>\n#include <vector>\n\n"
						 "bool contains(const std::vector<int>& data, int key) {\n"
						 "\treturn std::binary_search(data.begin(), data.end(), key);\n}\n~~~\n\n"
						 "## 复杂度分析\n\n查找需要 *O(log n)* 次比较。\n额外空间为 `O(1)`。\n\n";
		e->setPlainText(sample + "## 练习\n\n输入数组中含有重复元素时，如何找到第一个匹配位置？\n" +
						"\n### 提示\n可以试试 `std::lower_bound`，再检查返回值。\n\n> 注意边界条件和空数组。\n\n" +
						QString("\n").repeated(90));
		auto block = [&](int n)
		{
			return e->document()->findBlockByNumber(n);
		};
		e->setTextCursor(QTextCursor(block(1)));
		VERIFY(settle(e));
		VERIFY(w.grab().save("style-ui.png"));
		auto pixels = e->viewport()->grab().toImage();
		auto light = [&](int x, int line)
		{
			auto y = e->cursorRect(QTextCursor(block(line))).center().y();
			auto scale = pixels.devicePixelRatio();
			return pixels.pixelColor(qRound(x * scale), qRound(y * scale)).lightness();
		};
		VERIFY(light(75, 7) == 20 && light(600, 2) == 0);
		VERIFY(qMax(light(11, 7), light(12, 7)) > light(75, 7));
		auto bar = w.findChild<QScrollBar *>("edgeScroll");
		VERIFY(bar->isVisible() && bar->grab().toImage().pixelColor(1, 45).lightness() < 20);
		auto c = QTextCursor(block(2));
		c.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor);
		e->setTextCursor(c);
		QTest::keyClick(e, Qt::Key_B, Qt::ControlModifier);
		VERIFY(block(2).text().startsWith("**在**") && e->textCursor().selectedText() == "在");
		QTest::keyClick(e, Qt::Key_B, Qt::ControlModifier);
		VERIFY(w.source().startsWith(sample));
		e->undo();
		VERIFY(block(2).text().startsWith("**在**"));
		e->redo();
		VERIFY(w.source().startsWith(sample));
		VERIFY(settle(e));
		e->setTextCursor(QTextCursor(block(1)));
		VERIFY(e->textCursor().blockNumber() != 1);
		e->setSourceMode(true);
		e->setTextCursor(QTextCursor(block(1)));
		QTest::keyClick(e, Qt::Key_I, Qt::ControlModifier);
		VERIFY(block(1).text() == "**" && e->textCursor().positionInBlock() == 1);
		e->setSourceMode(false);
		QString adjacent = "上文\n~~~cpp\nint x;\n~~~\n~~~js\nlet y;\n~~~\n下文\n";
		e->setPlainText(adjacent);
		VERIFY(settle(e));
		auto gap = [&](int row)
		{
			return e->cursorRect(QTextCursor(block(row + 1))).top() - e->cursorRect(QTextCursor(block(row))).bottom() -
				   1;
		};
		VERIFY(gap(0) >= 8 && gap(3) >= 16 && gap(6) >= 8 && w.source() == adjacent);
		const QString prose = "第一行\n**第二行**\n\n下一段\n   \n末段\n";
		e->setPlainText(prose);
		VERIFY(settle(e));
		auto y = [&](int n)
		{
			return e->cursorRect(QTextCursor(block(n))).top();
		};
		VERIFY(y(1) - y(0) <= qRound(e->fontMetrics().height() * 1.5) + 2);
		auto line = y(1) - y(0);
		auto originalHeight = e->fontMetrics().height();
		VERIFY(y(3) == y(2) && y(5) == y(4) && y(3) - y(1) < 2 * line);
		e->setTextCursor(QTextCursor(block(2)));
		VERIFY(settle(e) && y(3) == y(2) && e->textCursor().blockNumber() != 2);
		e->setTextCursor(QTextCursor(block(0)));
		VERIFY(settle(e) && y(3) - y(1) < 2 * line);
		VERIFY(w.source() == prose && !e->document()->isModified());
		e->setPlainText("上文\n\n\n\n下文\n~~~cpp\nint x;\n\nint y;\n~~~");
		VERIFY(settle(e) && y(4) - y(0) >= 3 * line && y(3) - y(2) >= line - 1 && y(4) - y(3) >= line - 1 &&
			   y(8) - y(7) >= line - 1);
		e->setPlainText(sample);
		e->setTextCursor(QTextCursor(block(1)));
		e->insertPlainText("示例");
		auto original = w.source();
		auto pos = e->textCursor().position();
		auto lightTheme = w.findChild<QAction *>("lightTheme");
		auto darkTheme = w.findChild<QAction *>("darkTheme");
		VERIFY(lightTheme && darkTheme);
		lightTheme->trigger();
		VERIFY(settle(e) && e->palette().base().color() == Qt::white);
		{
			Window reopened(ini);
			VERIFY(reopened.findChild<QAction *>("lightTheme")->isChecked());
			reopened.setAttribute(Qt::WA_ShowWithoutActivating);
			reopened.show();
			VERIFY(QTest::qWaitForWindowExposed(&reopened));
			VERIFY(reopened.edit->palette().base().color() == Qt::white);
		}
		w.activateWindow();
		e->setFocus();
		VERIFY(QTest::qWaitForWindowActive(&w));
		VERIFY(w.grab().save("light-ui.png"));
		auto wheel = [&](int delta)
		{
			QWheelEvent event(QPointF(60, 60), QPointF(60, 60), {}, QPoint(0, delta), Qt::NoButton, Qt::ControlModifier,
							  Qt::NoScrollPhase, false);
			QApplication::sendEvent(e->viewport(), &event);
		};
		wheel(60);
		VERIFY(e->zoomPercent() == 100);
		wheel(60);
		VERIFY(e->zoomPercent() == 110);
		wheel(240);
		VERIFY(e->zoomPercent() == 130 && e->fontMetrics().height() > originalHeight);
		wheel(-120);
		VERIFY(e->zoomPercent() == 120);
		VERIFY(settle(e) && w.grab().save("zoom-ui.png"));
		QTest::keyClick(e, Qt::Key_0, Qt::ControlModifier);
		VERIFY(e->zoomPercent() == 100);
		darkTheme->trigger();
		VERIFY(settle(e) && e->palette().base().color() == Qt::black);
		VERIFY(w.source() == original && e->textCursor().position() == pos);
		e->undo();
		VERIFY(w.source() == sample);
		e->redo();
		VERIFY(w.source() == original);
		e->setPlainText("测试\n\n行内 $x^2$\n\n~~~mermaid\nflowchart LR\n A --> B\n~~~\n");
		lightTheme->trigger();
		VERIFY(settle(e) && e->rendered(2) && e->rendered(4) && e->errors() == 0);
		darkTheme->trigger();
		VERIFY(settle(e) && e->rendered(2) && e->rendered(4) && e->errors() == 0);
		VERIFY(e->renderedImages() >= 4);
		return 0;
	}
	if (app.arguments().contains("--code") || app.arguments().contains("--native-code"))
	{
		bool native = app.arguments().contains("--native-code");
		if (!native)
			VERIFY(app.platformName() == "offscreen"); // Never overwrite the desktop clipboard.
		w.resize(710, 400);
		const QString body = "#include <vector>\nint main() {\n\tstd::vector<int> data{42}; // 数组\n"
							 "    if (data.empty()) return 0;\n\n\t/* 中文\n\t   注释 */\n\tprint(\"Hello\");\n}";
		e->setPlainText("~~~cpp\n" + body + "\n~~~\n\n" + QString("More lines\n").repeated(200));
		auto cursor = QTextCursor(e->document()->findBlockByNumber(2));
		cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, 3);
		e->setTextCursor(cursor);
		VERIFY(settle(e));
		auto block = [&](int n)
		{
			return e->document()->findBlockByNumber(n);
		};
		auto color = [&](int n, QString word)
		{
			auto b = block(n);
			int ix = b.text().indexOf(word);
			for (auto fmt : b.layout()->formats())
				if (fmt.start <= ix && ix < fmt.start + fmt.length)
					return fmt.format.foreground().color();
			return QColor{};
		};
		if (native)
			w.grab().save("code-ui.png");
		VERIFY(color(1, "<vector>") == QColor("#CE9178"));
		VERIFY(color(2, "int") == QColor("#569CD6"));
		VERIFY(color(2, "main") == QColor("#DCDCAA"));
		VERIFY(color(3, "vector") == QColor("#4EC9B0"));
		VERIFY(color(3, "42") == QColor("#B5CEA8"));
		VERIFY(color(3, "数组") == QColor("#6A9955"));
		VERIFY(color(4, "return") == QColor("#C586C0"));
		VERIFY(color(7, "注释") == QColor("#6A9955"));
		VERIFY(color(8, "Hello") == QColor("#CE9178"));
		auto advance = [&](int n, int len)
		{
			auto line = block(n).layout()->lineAt(0);
			return line.cursorToX(len) - line.cursorToX(0);
		};
		std::cerr << "Tab " << advance(3, 1) << ", spaces " << advance(4, 4) << "\n";
		VERIFY(qAbs(advance(3, 1) - advance(4, 4)) < 0.2);
		auto button = e->findChild<QToolButton *>("copyCode");
		VERIFY(button && button->isVisible());
		if (!native)
		{
			QTest::mouseClick(button, Qt::LeftButton);
			VERIFY(app.clipboard()->text() == body && button->text() == "已复制");
		}
		VERIFY(e->textCursor().selectedText() == "int" && !e->document()->isModified());
		auto bar = w.findChild<QScrollBar *>("edgeScroll");
		VERIFY(bar->isVisible());
		QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(bar->width() / 2, bar->height() - 7));
		VERIFY(bar->value() > 0);
		if (native)
		{
			bar->setValue(0);
			e->setTextCursor(QTextCursor(block(10)));
			VERIFY(settle(e));
			w.grab().save("code-ui.png");
			return 0;
		}
		bar->setValue(bar->maximum());
		VERIFY(settle(e) && !e->findChild<QToolButton *>("copyCode"));
		e->setPlainText("~~~~py\n\tprint(1)\n~~~\n\n~~~~\n");
		VERIFY(settle(e));
		button = e->findChild<QToolButton *>("copyCode");
		VERIFY(button && button->isVisible());
		QTest::mouseClick(button, Qt::LeftButton);
		VERIFY(app.clipboard()->text() == "\tprint(1)\n~~~\n");
		// Exercise clipboard operations using the isolated Qt clipboard.
		e->setPlainText("> > ```Python\n> > print(1)\n> > ```\n&#9;A\nend");
		e->moveCursor(QTextCursor::End);
		VERIFY(settle(e) && e->rendered(3));
		auto run = e->findChild<QToolButton *>("runCode");
		auto quotedCopy = e->findChild<QToolButton *>("copyCode");
		VERIFY(run && quotedCopy && run->x() < quotedCopy->x());
		quotedCopy->click();
		VERIFY(QApplication::clipboard()->text() == "print(1)");
		auto mime = new QMimeData;
		mime->setHtml("<p><strong>ABC</strong> <kbd>Ctrl</kbd></p>");
		QApplication::clipboard()->setMimeData(mime);
		e->selectAll();
		e->paste();
		VERIFY(w.source().contains("**ABC**") && w.source().contains("<kbd>Ctrl</kbd>"));
		return 0;
	}
	if (app.arguments().contains("--dpi"))
	{
		e->setPlainText("普通文字 Camellia **加粗** *斜体* ~~删除~~\n# 标题\n\n");
		auto at = [&](int line)
		{
			e->setTextCursor(QTextCursor(e->document()->findBlockByNumber(line)));
			e->project();
			QTest::qWait(80);
		};
		at(0);
		int pad = int(e->document()->documentMargin());
		const QRect region(pad, pad, 116, e->fontMetrics().height());
		auto source = e->viewport()->grab(region).toImage();
		at(2);
		VERIFY(e->rendered(0) && e->rendered(1));
		auto rendered = e->viewport()->grab(region).toImage();
		VERIFY(source.size() == rendered.size());
		int dpi = qRound(e->devicePixelRatioF() * 100);
		e->viewport()->grab(QRect(0, 0, 460, 100)).save(QString("type-%1.png").arg(dpi));
		int ink = 0, mismatch = 0;
		for (int y = 0; y < source.height(); ++y)
			for (int x = 4; x < source.width(); ++x)
			{
				bool a = qGray(source.pixel(x, y)) > 100;
				bool b = qGray(rendered.pixel(x, y)) > 100;
				ink += a;
				mismatch += a != b;
			}
		std::cerr << "scale=" << dpi << " ink=" << ink << " mismatch=" << mismatch << "\n";
		VERIFY(ink > 80 && mismatch < ink / 10);
		return 0;
	}
	QInputMethodEvent ime("zhong", {});
	QApplication::sendEvent(e, &ime);
	QInputMethodEvent commit;
	commit.setCommitString("中文🌺");
	QApplication::sendEvent(e, &commit);
	VERIFY(w.source() == "中文🌺");
	e->undo();
	VERIFY(w.source().isEmpty());
	e->redo();
	VERIFY(w.source() == "中文🌺");
	QTimer::singleShot(40,
					   []
					   {
						   if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
							   box->button(QMessageBox::Cancel)->click();
					   });
	VERIFY(!w.close() && w.isVisible());
	auto target = temp.filePath("新文档.md");
	VERIFY(w.save(target));
	VERIFY(w.load({}) && w.source().isEmpty());
	VERIFY(w.load(target) && w.source() == "中文🌺");
	QFile f(target);
	QByteArray exact = "\xef\xbb\xbf# 标题  \r\n混合\n换行\r";
	VERIFY(f.open(QIODevice::WriteOnly) && f.write(exact) == exact.size());
	f.close();
	VERIFY(w.load(target) && w.save(target));
	VERIFY(f.open(QIODevice::ReadOnly) && f.readAll() == exact);
	f.close();
	VERIFY(w.load(app.arguments().at(1)));
	auto before = w.source();
	VERIFY(settle(e));
	w.grab().save("sample-ui.png");
	auto go = [&](int line)
	{
		e->setTextCursor(QTextCursor(e->document()->findBlockByNumber(line)));
		e->project();
	};
	std::cerr << "images " << e->renderedImages() << " errors " << e->errors() << "\n";
	VERIFY(e->rendered(2) && e->rendered(9) && e->rendered(12) && e->rendered(16));
	VERIFY(!e->rendered(0));
	auto rect = e->cursorRect(QTextCursor(e->document()->findBlockByNumber(2)));
	auto lineImage =
		e->viewport()->grab(QRect(int(e->document()->documentMargin()), rect.top(), 135, rect.height())).toImage();
	int bright = 0;
	for (int y = 0; y < lineImage.height(); ++y)
		for (int x = 0; x < lineImage.width(); ++x)
			if (qGray(lineImage.pixel(x, y)) > 115)
				++bright;
	VERIFY(bright > 40);
	for (int line : {23, 27, 32})
	{
		auto formats = e->document()->findBlockByNumber(line).layout()->formats();
		VERIFY(!formats.empty() && formats.first().format.foreground().color() == QColor("#569CD6"));
	}
	auto point = e->cursorRect(QTextCursor(e->document()->findBlockByNumber(16))).center();
	QTest::mouseClick(e->viewport(), Qt::LeftButton, Qt::NoModifier, point + QPoint(250, 0));
	VERIFY(settle(e));
	VERIFY(e->textCursor().blockNumber() == 16 && !e->rendered(16));
	go(12);
	VERIFY(!e->rendered(12) && e->rendered(0));
	go(17);
	VERIFY(!e->rendered(16) && e->rendered(12));
	go(2);
	QTest::keyClicks(e, "abc");
	go(4);
	VERIFY(settle(e));
	VERIFY(e->document()->isUndoAvailable());
	e->undo();
	VERIFY(w.source() == before);
	e->redo();
	VERIFY(w.source() != before);
	e->undo();
	auto cursor = e->textCursor();
	cursor.setPosition(1);
	cursor.setPosition(before.indexOf("mermaid") + 4, QTextCursor::KeepAnchor);
	e->setTextCursor(cursor);
	auto selected = cursor.selectedText();
	e->project();
	VERIFY(!e->rendered(9) && !e->rendered(16));
	VERIFY(e->textCursor().selectedText() == selected && e->textCursor().anchor() == 1);
	go(0);
	VERIFY(settle(e));
	VERIFY(w.source() == before && !e->document()->isModified());
	e->setPlainText("start\n\n| x | y |\n|---|---|\n| 1 | 2 |\n");
	go(0);
	VERIFY(settle(e) && e->rendered(3));
	go(4);
	VERIFY(e->rendered(3));
	QImage local(32, 24, QImage::Format_RGB32);
	local.fill(Qt::green);
	VERIFY(local.save(temp.filePath("picture.png")));
	e->setPlainText("start\n\n![alt](picture.png)\n\n![missing](absent.png)\n");
	VERIFY(w.save(target));
	go(0);
	VERIFY(settle(e) && e->rendered(2) && !e->rendered(4));
	e->setPlainText("first\n\n$\\frac{$\n\n\x60\x60\x60mermaid\nbad\n\x60\x60\x60\n");
	go(0);
	VERIFY(settle(e));
	VERIFY(!e->rendered(2) && !e->rendered(5) && e->errors() >= 2);
	VERIFY(w.source().contains("bad"));
	go(5);
	e->insertPlainText("x");
	VERIFY(w.source().contains("xbad"));
	e->document()->setModified(false);
	VERIFY(w.close());
	return 0;
}
