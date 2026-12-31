module;
#include "locale_ui.h"
#ifdef CAM_HARMONY_UI
#include "desktop.h"
#endif
#include <QtWidgets/QtWidgets>
#include <QtNetwork/QtNetwork>
#include <QtSvg/QSvgRenderer>
#include <md4c.h>
module cam.ui;
import cam.markdown;

namespace
{
	constexpr qint64 MaxImage = 24 * 1024 * 1024;
	bool supportedImage(const QUrl &url)
	{
		static const QSet<QString> formats = {"png", "jpg", "jpeg", "gif", "bmp", "webp", "svg", "ico", "tif", "tiff"};
		return formats.contains(QFileInfo(url.path()).suffix().toLower());
	}
	QImage readLocal(const QString &path)
	{
		QImageReader reader(path);
		reader.setAutoTransform(true);
		auto size = reader.size();
		if (!size.isValid() || qint64(size.width()) * size.height() > 16000000)
			return {};
		return reader.read();
	}
	QByteArray pngBytes(const QImage &image)
	{
		QByteArray data;
		QBuffer buffer(&data);
		buffer.open(QIODevice::WriteOnly);
		if (image.isNull() || !image.save(&buffer, "PNG"))
			return {};
		return data;
	}
	QByteArray downloadImage(QWidget *parent, const QUrl &url)
	{
		QNetworkAccessManager network;
		QNetworkRequest request(url);
		request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
		request.setTransferTimeout(15000);
		auto reply = network.get(request);
		QEventLoop loop;
		QTimer timeout;
		timeout.setSingleShot(true);
		QProgressDialog progress(uiText("正在下载图片…"), uiText("取消"), 0, 0, parent);
		progress.setWindowModality(Qt::WindowModal);
		progress.setMinimumDuration(0);
		QByteArray bytes;
		QObject::connect(&timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
		QObject::connect(&progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
		QObject::connect(reply, &QIODevice::readyRead, &loop,
						 [&]
						 {
							 if (reply->bytesAvailable() > MaxImage - bytes.size())
							 {
								 reply->abort();
								 return;
							 }
							 bytes += reply->readAll();
						 });
		QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
		timeout.start(20000);
		progress.show();
		if (!reply->isFinished())
			loop.exec();
		if (reply->error() != QNetworkReply::NoError || reply->bytesAvailable() > MaxImage - bytes.size())
			return {};
		bytes += reply->readAll();
		return bytes;
	}
	struct Item
	{
		QString kind, body;
	};
	QList<Item> mediaItems(QTextBlock block)
	{
		QList<Item> items;
		if (!block.isValid())
			return items;
		// Acquire the enclosing display or Mermaid fence even if rendering failed.
		auto doc = block.document();
		QString mark, body;
		int start = -1;
		bool diagram = false;
		for (auto b = doc->begin(); b.isValid() && b.blockNumber() <= block.blockNumber(); b = b.next())
		{
			const auto text = b.text();
			auto t = text.trimmed();
			if (mark.isEmpty())
			{
				auto fence = editing::fence.match(text);
				if (fence.hasMatch())
				{
					mark = fence.captured(1);
					diagram = t.mid(mark.size()).trimmed() == "mermaid";
					start = b.blockNumber();
					body.clear();
				}
				else if (t == "$$" || t.startsWith("\\["))
				{
					mark = t == "$$" ? "$$" : "\\[";
					diagram = false;
					start = b.blockNumber();
					body.clear();
					if (mark == "\\[")
					{
						auto last = texmarks::display(b, &body);
						if (last.isValid() && last.blockNumber() >= block.blockNumber())
							return {{"math", body}};
						if (last.isValid())
						{
							b = last;
							mark.clear();
						}
					}
				}
			}
			else if (t == mark ||
					 (mark != "$$" && mark != "\\[" && t.startsWith(mark) && t == QString(t.size(), mark[0])))
			{
				if (b.blockNumber() == block.blockNumber() && (diagram || mark == "$$"))
					return {{diagram ? "flow" : "math", body.trimmed()}};
				mark.clear();
				start = -1;
			}
			else
				body += text + "\n";
		}
		if (!mark.isEmpty() && start >= 0 && (diagram || mark == "$$" || mark == "\\["))
		{
			auto b = doc->findBlockByNumber(start).next();
			body.clear();
			bool closed = false;
			for (; b.isValid(); b = b.next())
			{
				auto t = b.text().trimmed();
				if (t == mark || (!diagram && mark == "\\[" && t.endsWith("\\]")) ||
					(diagram && t.size() >= mark.size() && t == QString(t.size(), mark[0])))
				{
					if (mark == "\\[" && t != "\\]")
						body += t.chopped(2);
					closed = true;
					break;
				}
				body += b.text() + "\n";
			}
			return {{diagram ? "flow" : "math", closed ? body.trimmed() : QString()}};
		}
		auto source = block.text();
		if (editing::indent(source) > 0)
			source = source.trimmed();
		bool collecting = false;
		QString math;
		for (auto &e : cam::parse(texmarks::normalize(source).toStdString(), true))
		{
			if (e.kind == cam::Event::spanStart && e.type == MD_SPAN_IMG)
				items.append({"image", QString::fromStdString(e.value)});
			if (e.kind == cam::Event::spanStart && (e.type == MD_SPAN_LATEXMATH || e.type == MD_SPAN_LATEXMATH_DISPLAY))
			{
				collecting = true;
				math.clear();
			}
			if (collecting && e.kind == cam::Event::content)
				math += QString::fromStdString(e.value);
			if (e.kind == cam::Event::spanEnd && collecting &&
				(e.type == MD_SPAN_LATEXMATH || e.type == MD_SPAN_LATEXMATH_DISPLAY))
			{
				items.append({"math", math});
				collecting = false;
			}
		}
		if (items.isEmpty() &&
			(source.contains("![") || source.contains('$') || source.contains("\\(") || source.contains("\\[")))
			items.append(Item{source.contains("![") ? "image" : "math", QString()});
		return items;
	}
} // namespace
bool Editor::canInsertFromMimeData(const QMimeData *data) const
{
	return !isReadOnly() &&
		   (data->hasHtml() || data->hasImage() || data->hasUrls() || QPlainTextEdit::canInsertFromMimeData(data));
}
void Editor::insertImagePath(QString path)
{
	if (!path.contains("://") && !base.isEmpty())
	{
		// relativeFilePath retains the absolute path for a different Windows volume.
		path = QDir(base).relativeFilePath(QDir::cleanPath(path));
		if (!QDir::isAbsolutePath(path) && !path.startsWith("../") && !path.startsWith("./"))
			path = "./" + path;
	}
	auto link = path.contains("://") ? QString::fromLatin1(QUrl(path).toEncoded()) : editing::mdPath(path);
	link.replace("(", "%28").replace(")", "%29");
	auto c = textCursor();
	c.beginEditBlock();
	c.insertText("![](" + link + ")");
	c.endEditBlock();
	setTextCursor(c);
	project();
}
void Editor::insertFromMimeData(const QMimeData *data)
{
	if (isReadOnly())
		return;
	auto plain = data->text();
	auto trimmed = plain.trimmed();
	auto before = textCursor().block().text().left(textCursor().positionInBlock());
	static const QRegularExpression destination(R"(!?\[[^\]]*\]\(<?$)");
	static const QRegularExpression webpage(R"(^https?://[^\s<>]+$)", QRegularExpression::CaseInsensitiveOption);
	if (webpage.match(trimmed).hasMatch() &&
		(destination.match(before).hasMatch() || (!supportedImage(QUrl(trimmed)) && !data->hasImage())))
	{
		insertPlainText(trimmed);
		return;
	}
	if (data->hasHtml() && !plain.isEmpty() && !data->hasImage())
	{
		auto html = data->html();
		static const QRegularExpression rich(
			R"(<(?:strong|b|i|em|h[1-6]|ul|ol|table|a|img|blockquote|kbd)\b|font-weight:\s*(?:bold|[6-9]00))",
			QRegularExpression::CaseInsensitiveOption);
		if (textCursor().block().previous().userState() > 0 || html.contains("<pre", Qt::CaseInsensitive) ||
			html.contains("<code", Qt::CaseInsensitive) || !rich.match(html).hasMatch())
		{
			insertPlainText(plain.replace("\r\n", "\n"));
			return;
		}
	}
	QList<QUrl> urls = data->urls();
	QUrl htmlImage;
	if (data->hasHtml())
	{
		auto fragment = data->html();
		int start = fragment.indexOf("<!--StartFragment-->", 0, Qt::CaseInsensitive);
		int end = fragment.indexOf("<!--EndFragment-->", 0, Qt::CaseInsensitive);
		if (start >= 0 && end > start + 20)
			fragment = fragment.mid(start + 20, end - start - 20);
		constexpr auto ci = QRegularExpression::CaseInsensitiveOption;
		static const QRegularExpression body(R"(<body\b[^>]*>([\s\S]*)</body>)", ci);
		auto content = body.match(fragment);
		if (content.hasMatch())
			fragment = content.captured(1);
		static const QRegularExpression imageOnly(
			R"(^\s*(?:<(?:div|span|p)\b[^>]*>\s*)*<img\b[^>]*>\s*(?:</(?:div|span|p)>\s*)*$)", ci);
		if (!imageOnly.match(fragment).hasMatch() && !fragment.trimmed().isEmpty())
		{
			// Protect unsupported tags from Qt's HTML importer.
			static const QRegularExpression tag(R"(<\s*/?\s*([a-z][\w:-]*)\b[^>]*>)", ci);
			static const QSet<QString> supported = {
				"a",	  "p",	"br", "hr", "div", "span", "b",			 "strong", "i",		"em",	 "s",	  "del",
				"strike", "ol", "ul", "li", "pre", "code", "blockquote", "table",  "thead", "tbody", "tfoot", "tr",
				"th",	  "td", "h1", "h2", "h3",  "h4",   "h5",		 "h6",	   "img",	"font",	 "o:p"};
			auto matches = tag.globalMatch(fragment);
			QString html;
			QStringList raw;
			auto prefix = QUuid::createUuid().toString(QUuid::Id128);
			qsizetype last = 0;
			while (matches.hasNext())
			{
				auto m = matches.next();
				if (supported.contains(m.captured(1).toLower()))
					continue;
				html += fragment.mid(last, m.capturedStart() - last) + prefix + QString::number(raw.size()) + "Z";
				raw << m.captured();
				last = m.capturedEnd();
			}
			html += fragment.mid(last);
			struct OfflineDocument final : QTextDocument
			{
				QVariant loadResource(int, const QUrl &) override
				{
					return {};
				}
			} doc;
			doc.setHtml(html);
			auto md = doc.toMarkdown(QTextDocument::MarkdownDialectGitHub);
			// A font backend without a bold face may lose explicit emphasis.
			static const QRegularExpression strong(R"(</?(?:strong|b)\b[^>]*>)", ci);
			if (!md.contains("**") && strong.match(html).hasMatch())
			{
				auto token = prefix + "Bold";
				doc.setHtml(html.replace(strong, token));
				md = doc.toMarkdown(QTextDocument::MarkdownDialectGitHub).replace(token, "**");
			}
			while (md.endsWith('\n'))
				md.chop(1);
			for (int i = 0; i < raw.size(); ++i)
				md.replace(prefix + QString::number(i) + "Z", raw[i]);
			static const QRegularExpression merged(R"(\b(?:rowspan|colspan)\s*=)", ci);
			insertPlainText(md.isEmpty() || merged.match(fragment).hasMatch() ? fragment : md);
			return;
		}
		static const QRegularExpression img(R"re(<img\b[^>]*\bsrc\s*=\s*['"]([^'"]+)['"])re",
											QRegularExpression::CaseInsensitiveOption);
		auto match = img.match(data->html());
		if (match.hasMatch())
		{
			QUrl url = QUrl::fromUserInput(match.captured(1));
			if (url.isLocalFile() || url.scheme() == "http" || url.scheme() == "https")
			{
				htmlImage = url;
				urls.prepend(url);
			}
		}
	}
	if (urls.isEmpty() && data->hasText())
	{
		auto u = QUrl(data->text().trimmed());
		if (u.scheme() == "http" || u.scheme() == "https" || u.isLocalFile())
			urls.append(u);
	}
	QList<QUrl> images;
	for (auto url : urls)
	{
		if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile() && QImageReader(url.toLocalFile()).canRead())
			images.append(url);
		else if ((url.scheme() == "https" || url.scheme() == "http") && url.userInfo().isEmpty() &&
				 (supportedImage(url) || data->hasImage() || url == htmlImage))
			images.append(url);
	}
	auto savePixels = [this](const QImage &image, QString suggestion)
	{
		if (image.isNull() || qint64(image.width()) * image.height() > 16000000)
		{
			QMessageBox::warning(this, uiText("插入图片"), uiText("无法读取图片，或图片尺寸过大。"));
			return;
		}
		if (base.isEmpty() && (!ensureSaved || !ensureSaved()))
			return;
		auto dir = QDir(base);
		if (!imageInSameFolder)
		{
			if (imageFolder.isEmpty() || imageFolder == "." || imageFolder == ".." || imageFolder.contains('/') ||
				imageFolder.contains('\\'))
			{
				QMessageBox::warning(this, uiText("插入图片"), uiText("请先设置有效的图片子文件夹。"));
				return;
			}
			if (!dir.mkpath(imageFolder) || !dir.cd(imageFolder))
			{
				QMessageBox::warning(this, uiText("插入图片"), uiText("无法创建图片文件夹。"));
				return;
			}
		}
		bool ok = false;
		auto name = QInputDialog::getText(
			this, uiText("保存图片"), uiText("图片文件名（PNG）"), QLineEdit::Normal,
			suggestion.isEmpty() ? "image-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") : suggestion,
			&ok);
		if (!ok)
			return;
		name = name.trimmed();
		static const QRegularExpression invalid(R"re([<>:"/\\|?*\x00-\x1f])re");
		if (name.isEmpty() || invalid.match(name).hasMatch() || name == "." || name == ".." || name.endsWith('.'))
		{
			QMessageBox::warning(this, uiText("插入图片"), uiText("图片文件名无效。"));
			return;
		}
		if (!name.endsWith(".png", Qt::CaseInsensitive))
			name += ".png";
		auto path = dir.filePath(name);
		if (QFileInfo::exists(path))
		{
			QMessageBox::warning(this, uiText("插入图片"), uiText("同名文件已存在，未覆盖。"));
			return;
		}
		auto bytes = pngBytes(image);
		QSaveFile output(path);
		if (bytes.isEmpty() || !output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() ||
			!output.commit())
		{
			QMessageBox::warning(this, uiText("插入图片"), uiText("图片保存失败。"));
			return;
		}
		insertImagePath(path);
	};
	if (!images.isEmpty())
	{
		for (auto url : images)
		{
			if (url.isLocalFile())
			{
				insertImagePath(url.toLocalFile());
				continue;
			}
			auto choice = QMessageBox::question(this, uiText("网络图片"),
												uiText("是否下载网络图片并保存在文档所在目录？\n选择“否”只插入原链接。"),
												QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
			if (choice == QMessageBox::Cancel)
				continue;
			if (choice == QMessageBox::No)
			{
				insertImagePath(url.toString());
				continue;
			}
			auto bytes = downloadImage(this, url);
			QBuffer buffer(&bytes);
			buffer.open(QIODevice::ReadOnly);
			QImageReader reader(&buffer);
			reader.setAutoTransform(true);
			auto size = reader.size();
			QImage image;
			if (size.isValid() && qint64(size.width()) * size.height() <= 16000000)
				image = reader.read();
			savePixels(image, QFileInfo(url.path()).completeBaseName());
		}
		return;
	}
	if (data->hasImage())
	{
		auto image = qvariant_cast<QImage>(data->imageData());
		if (image.isNull())
			image = qvariant_cast<QPixmap>(data->imageData()).toImage();
		savePixels(image, {});
		return;
	}
	auto c = textCursor();
	c.beginEditBlock();
	QPlainTextEdit::insertFromMimeData(data);
	c.setPosition(textCursor().position());
	normalizeLists(c);
	c.endEditBlock();
	setTextCursor(c);
}
void Editor::contextMenuEvent(QContextMenuEvent *event)
{
	auto menu = createStandardContextMenu(event->pos());
	menu->setParent(this, menu->windowFlags());
	for (auto action : menu->actions())
	{
		if (action->objectName() == "edit-undo" || action->objectName() == "edit-redo" ||
			action->text().contains("Ctrl+Z") || action->text().contains("Ctrl+Y"))
			menu->removeAction(action);
	}
	if (!menu->actions().isEmpty() && menu->actions().first()->isSeparator())
		menu->removeAction(menu->actions().first());
	const auto pos = event->reason() == QContextMenuEvent::Keyboard ? cursorRect().center() : event->pos();
	auto block = cursorForPosition(pos).block();
	auto it = previews.constFind(block.blockNumber());
	if (it != previews.cend() && it->first != it->last && !it->rich)
		block = document()->findBlockByNumber(it->first);
	const auto href = linkAt(pos);
	const auto definition = referenceAt(cursorForPosition(pos));
	if (!href.isEmpty() || definition.isValid())
		menu->addSeparator();
	if (!href.isEmpty())
		menu->addAction(uiText("打开链接"), this, [this, href] { openLink(href); })->setObjectName("openLink");
	if (definition.isValid())
		menu->addAction(uiText("跳转至链接位置\tF12"), this,
						[this, definition]
						{
							jumpTo(definition);
						})->setObjectName("goToDefinition");
	auto url = QUrl(href);
	auto local =
		url.isLocalFile() ? url.toLocalFile() : QDir(base).absoluteFilePath(QUrl::fromPercentEncoding(href.toUtf8()));
	if (!href.isEmpty() && (url.isLocalFile() || url.scheme().isEmpty()) && QFileInfo::exists(local))
	{
		menu->addAction(style()->standardIcon(QStyle::SP_DirOpenIcon), uiText("打开文件夹(&I)"), this,
						[local]
						{
							QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(local).absolutePath()));
						});
	}
	if (!mediaItems(block).isEmpty())
	{
		menu->addSeparator();
		auto action = menu->addAction(style()->standardIcon(QStyle::SP_DialogSaveButton), uiText("导出图片…"), this,
									  [this, block]
									  {
										  exportAt(block);
									  });
		action->setObjectName("exportImage");
	}
	menu->exec(event->globalPos());
	delete menu;
}
void Editor::exportAt(QTextBlock block)
{
	auto items = mediaItems(block);
	if (items.isEmpty())
		return;
	int index = 0;
	if (items.size() > 1)
	{
		QStringList names;
		for (int i = 0; i < items.size(); ++i)
			names << QString("%1 · %2").arg(i + 1).arg(items[i].body.left(100));
		bool ok = false;
		auto choice = QInputDialog::getItem(this, uiText("导出图片"), uiText("选择图片或公式"), names, 0, false, &ok);
		if (!ok)
			return;
		index = names.indexOf(choice);
	}
	auto item = items.at(index);
	QByteArray data;
	QImage image;
	if (item.body.isEmpty())
	{
		QMessageBox::warning(this, uiText("导出图片"), uiText("语法不完整，无法渲染图片。"));
		return;
	}
	QString filter;
	auto name = QFileDialog::getSaveFileName(
		this, uiText("导出图片"),
		QDir(base.isEmpty() ? QDir::homePath() : base).filePath(item.kind == "image" ? "image.png" : "formula.png"),
		uiText("PNG 图片 (*.png);;SVG 矢量图 (*.svg)"), &filter);
	if (name.isEmpty())
		return;
	bool svg = filter.startsWith("SVG") || name.endsWith(".svg", Qt::CaseInsensitive);
	if (!name.endsWith(svg ? ".svg" : ".png", Qt::CaseInsensitive))
		name += svg ? ".svg" : ".png";
	if (item.kind == "image")
	{
		auto path = editing::localImagePath(base, item.body);
		image = readLocal(path);
		if (!image.isNull())
		{
			if (svg && path.endsWith(".svg", Qt::CaseInsensitive))
			{
				QFile input(path);
				if (input.open(QIODevice::ReadOnly) && input.size() < MaxImage)
					data = input.readAll();
			}
			if (data.isEmpty())
			{
				data = pngBytes(image);
				if (svg && !data.isEmpty())
				{
					auto w = QByteArray::number(image.width()), h = QByteArray::number(image.height());
					data =
						"<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink' width='" +
						w + "' height='" + h + "' viewBox='0 0 " + w + " " + h + "'><image width='" + w + "' height='" +
						h + "' xlink:href='data:image/png;base64," + data.toBase64() + "'/></svg>";
				}
			}
		}
	}
	else
	{
#ifdef CAM_HARMONY_UI
		data = harmony::renderBytes(item.body, item.kind == "flow", light, svg);
#else
		QProcess render;
		QStringList args{item.kind == "flow" ? "--flow" : "--math"};
		if (light)
			args << "--light";
		if (svg)
			args << "--svg";
		render.start(QCoreApplication::applicationDirPath() + "/camelliaRender", args);
		if (render.waitForStarted(2000))
		{
			render.write(item.body.toUtf8());
			render.closeWriteChannel();
			if (render.waitForFinished(6000) && render.exitStatus() == QProcess::NormalExit && render.exitCode() == 0)
				data = render.readAllStandardOutput();
			else if (render.state() != QProcess::NotRunning)
			{
				render.kill();
				render.waitForFinished();
			}
		}
#endif
	}
	if (data.isEmpty() || (svg && !QSvgRenderer(data).isValid()) || (!svg && QImage::fromData(data, "PNG").isNull()))
	{
		QMessageBox::warning(this, uiText("导出图片"), uiText("无法渲染图片。请检查路径、公式或图表语法。"));
		return;
	}
	QSaveFile output(name);
	if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit())
		QMessageBox::warning(this, uiText("导出图片"), uiText("无法写入目标文件。"));
}
