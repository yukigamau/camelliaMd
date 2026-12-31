module;
#include "locale_ui.h"
#ifdef CAM_HARMONY_UI
#include "desktop.h"
#endif
#include <QtWidgets/QtWidgets>
#include <QtCore/private/qzipwriter_p.h>
module cam.ui;
import cam.document;

namespace
{
	bool writeFile(const QString &dest, const QByteArray &data)
	{
		QSaveFile out(dest);
		return out.open(QIODevice::WriteOnly) && out.write(data) == data.size() && out.commit();
	}
	void renderMarkdown(QTextDocument &doc, const QString &markdown, QMap<QString, QString> *embedded = nullptr)
	{
		// Preserve the original fence as readable code if the renderer fails.
		static const QRegularExpression fence(
			R"((?m)^[ \t]*(\x60{3,}|~{3,})mermaid[ \t]*\n([\s\S]*?)^[ \t]*\1[ \t]*$)");
		auto matches = fence.globalMatch(markdown);

		QMap<QUrl, QImage> charts;
		QString output;
		qsizetype last = 0;
		while (matches.hasNext())
		{
			auto match = matches.next();
#ifdef CAM_HARMONY_UI
			auto svg = harmony::renderBytes(match.captured(2), true, true, embedded != nullptr);
#else
			QProcess renderer;
			renderer.start(QCoreApplication::applicationDirPath() + "/camelliaRender",
						   embedded ? QStringList{"--flow", "--light", "--svg"} : QStringList{"--flow", "--light"});
			renderer.write(match.captured(2).toUtf8());
			renderer.closeWriteChannel();
			if (!renderer.waitForFinished(8000) || renderer.exitCode() != 0)
				continue;
			auto svg = renderer.readAllStandardOutput();
#endif
			if (svg.isEmpty())
				continue;
			auto token = QUuid::createUuid().toString(QUuid::Id128);
			if (embedded)
				embedded->insert(token, "<img alt=\"Mermaid\" src=\"data:image/svg+xml;base64," +
											QString::fromLatin1(svg.toBase64()) + "\">");
			else
			{
				auto image = QImage::fromData(svg);
				if (image.isNull())
					continue;
				if (image.width() > 650 || image.height() > 900)
					image = image.scaled(650, 900, Qt::KeepAspectRatio, Qt::SmoothTransformation);
				charts.insert(QUrl("chart:" + token), image);
				token = "![Mermaid](chart:" + token + ")";
			}
			output += markdown.mid(last, match.capturedStart() - last) + "\n\n" + token + "\n\n";
			last = match.capturedEnd();
		}
		doc.setMarkdown(output + markdown.mid(last),
						QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) |
							QTextDocument::MarkdownNoHTML);
		for (auto it = charts.cbegin(); it != charts.cend(); ++it)
			doc.addResource(QTextDocument::ImageResource, it.key(), it.value());
	}
	QString webPage(const QString &markdown, const QString &path, const QString &target)
	{
		QTextDocument doc;
		QMap<QString, QString> figures;
		renderMarkdown(doc, markdown, &figures);
		auto html = doc.toHtml();
		for (auto it = figures.cbegin(); it != figures.cend(); ++it)
			html.replace(it.key(), it.value());
		auto base = path.isEmpty() ? QFileInfo(target).absolutePath() : QFileInfo(path).absolutePath();
		// Rebase local links individually. A base element would also redirect
		// the CSS link and fragment-only navigation to the source directory.
		static const QRegularExpression attrs(R"re(\b(?:href|src)="([^"]+)")re");
		auto attrsIt = attrs.globalMatch(html);
		QString expanded;
		qsizetype end = 0;
		while (attrsIt.hasNext())
		{
			auto m = attrsIt.next();
			if (m.capturedView(1).startsWith(u"data:"))
				continue;
			QUrl url(m.captured(1).replace("&amp;", "&"));
			if (!url.isRelative() || url.path().isEmpty() || !url.host().isEmpty())
				continue;
			auto abs = QDir(base).absoluteFilePath(url.path());
			auto rel = QFileInfo(target).dir().relativeFilePath(abs);
			if (QDir::isAbsolutePath(rel))
				url = QUrl::fromLocalFile(abs);
			else
				url.setPath(rel);
			expanded += html.mid(end, m.capturedStart(1) - end) + url.toString(QUrl::FullyEncoded).toHtmlEscaped();
			end = m.capturedEnd(1);
		}
		html = expanded + html.mid(end);
		html.replace("</head>",
					 "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
					 "<meta http-equiv=\"Content-Security-Policy\" content=\"script-src 'none';object-src 'none'\">"
					 "<title>" +
						 QFileInfo(target).completeBaseName().toHtmlEscaped() +
						 "</title>"
						 "<style>body{max-width:56rem;margin:auto;padding:2rem;line-height:1.6}img{max-width:100%;"
						 "height:auto}pre{overflow:auto;background:#f4f5f7;padding:1em}table{border-collapse:collapse}"
						 "td,th{border:1px solid #bbb;padding:.4em}</style></head>");
		return html;
	}

	bool writePage(QString html, const QString &dest, int mode)
	{
		if (!mode)
		{
			static const QRegularExpression images(R"re(<img\b[^>]*\bsrc="([^"]+)")re");
			auto it = images.globalMatch(html);
			QString result;
			qsizetype last = 0;
			while (it.hasNext())
			{
				auto m = it.next();
				if (m.capturedView(1).startsWith(u"data:"))
					continue;
				QUrl url(m.captured(1).replace("&amp;", "&"));
				if (!url.isRelative() || !url.host().isEmpty())
					continue;
				QFile file(QFileInfo(dest).dir().absoluteFilePath(url.path()));
				if (!file.open(QIODevice::ReadOnly))
					continue;
				auto mime = QMimeDatabase().mimeTypeForFile(file.fileName(), QMimeDatabase::MatchContent).name();
				if (!mime.startsWith("image/"))
					continue;
				result += html.mid(last, m.capturedStart(1) - last) + "data:" + mime + ";base64," +
						  QString::fromLatin1(file.readAll().toBase64());
				last = m.capturedEnd(1);
			}
			html = result + html.mid(last);
		}
		if (mode)
		{
			QString css;
			QRegularExpression sheet(R"(<style\b[^>]*>([\s\S]*?)</style>)");
			auto rules = sheet.globalMatch(html);
			while (rules.hasNext())
				css += rules.next().captured(1) + "\n";
			html.remove(sheet);
			QRegularExpression attr(R"re(\sstyle="([^"]*)")re");
			auto matches = attr.globalMatch(html);
			QString result;
			qsizetype last = 0;
			QMap<QString, QString> classes;
			while (matches.hasNext())
			{
				auto m = matches.next();
				result += html.mid(last, m.capturedStart() - last);
				if (mode != 1)
				{
					auto value = QTextDocumentFragment::fromHtml(m.captured(1)).toPlainText();
					if (!classes.contains(value))
					{
						auto name = "fmt" + QString::number(classes.size());
						css += "." + name + "{" + value + "}\n";
						classes[value] = name;
					}
					result += " class=\"" + classes[value] + "\"";
				}
				last = m.capturedEnd();
			}
			html = result + html.mid(last);
			if (mode != 1)
			{
				auto file = QFileInfo(dest).completeBaseName() + ".css";
				if (!writeFile(QFileInfo(dest).dir().filePath(file), css.toUtf8()))
					return false;
				html.replace("</head>", "<link rel=\"stylesheet\" href=\"" +
											QString::fromLatin1(QUrl::toPercentEncoding(file)) + "\"></head>");
			}
		}
		return writeFile(dest, html.toUtf8());
	}

	// Discover the complete graph first. Use one common root so ../ links
	// keep their meaning and cannot escape the new output directory.
	bool bundle(QString path, const QString &source, const QString &dest)
	{
		if (QFileInfo::exists(dest))
			return false;
		if (path.isEmpty())
			path = QFileInfo(dest).dir().filePath("index.md");
		QMap<QString, QString> pages;
		QMap<QString, QString> files;
		QHash<QString, QString> seen;
		QStringList queue{path};
		QString base = QFileInfo(path).absolutePath();
		seen.insert(Reading::key(path), path);
		static const QRegularExpression link(R"re(\b(href|src)="([^"]+)")re");
		for (int i = 0; i < queue.size(); ++i)
		{
			const QString file = queue[i];
			auto md = i ? QString::fromStdWString(cam::Document::open(QFileInfo(file).filesystemFilePath()).text) : source;
			QString html = webPage(md, file, file);
			html.remove(QRegularExpression("<base [^>]*>"));
			auto matches = link.globalMatch(html);
			qsizetype last = 0;
			QString result;
			while (matches.hasNext())
			{
				auto m = matches.next();
				auto raw = m.captured(2);
				if (raw.startsWith("data:", Qt::CaseInsensitive))
					continue;
				QUrl url(raw.replace("&amp;", "&"));
				if (!url.isRelative() || url.path().isEmpty() || url.path().startsWith('/') || !url.host().isEmpty())
					continue;
				QFileInfo info(QFileInfo(file).dir(), url.path());
				if (!info.isFile())
				{
					if (m.captured(1) == "src")
						return false;
					continue;
				}
				QString full = QDir::cleanPath(info.absoluteFilePath());
				auto key = Reading::key(full);
				auto relative = QDir(base).relativeFilePath(full);
				while (relative.startsWith("../"))
				{
					QDir up(base);
					if (!up.cdUp())
						return false;
					base = up.absolutePath();
					relative = QDir(base).relativeFilePath(full);
				}
				if (QDir::isAbsolutePath(relative) || info.isSymLink())
					return false;
				bool doc = QStringList{"md",	"markdown", "mdown", "mkdn", "mkd", "mdwn",
									   "mdtxt", "mdtext",	"mdx",	 "rmd",	 "qmd"}
							   .contains(info.suffix().toLower());
				if (!seen.contains(key))
				{
					seen[key] = full;
					if (doc)
						queue << full;
					else
						files[full] = full;
				}
				QString target = seen.value(key);
				if (doc)
					target = target.left(target.lastIndexOf('.')) + ".html";
				url.setPath(QFileInfo(file).dir().relativeFilePath(target));
				result += html.mid(last, m.capturedStart(2) - last) + url.toString(QUrl::FullyEncoded).toHtmlEscaped();
				last = m.capturedEnd(2);
			}
			pages[file] = result + html.mid(last);
		}
		QTemporaryDir stage(QFileInfo(dest).dir().filePath(".camellia-XXXXXX"));
		if (!stage.isValid())
			return false;
		QSet<QString> used;
		auto reserve = [&](const QString &name)
		{
			auto key = Reading::key(name);
			if (used.contains(key))
				return false;
			used.insert(key);
			return QDir().mkpath(QFileInfo(name).absolutePath());
		};
		for (auto it = pages.cbegin(); it != pages.cend(); ++it)
		{
			auto rel = QDir(base).relativeFilePath(it.key());
			auto stem = stage.filePath(rel.left(rel.lastIndexOf('.')));
			if (!reserve(stem + ".html") || !reserve(stem + ".css") || !writePage(it.value(), stem + ".html", 3))
				return false;
		}
		for (auto file : files)
		{
			auto name = stage.filePath(QDir(base).relativeFilePath(file));
			if (!reserve(name) || !QFile::copy(file, name))
				return false;
		}
		if (!QDir().rename(stage.path(), dest))
			return false;
		stage.setAutoRemove(false);
		return true;
	}

	bool wordFile(const QString &dest, QTextDocument &doc, bool styled, const appearance::Styles &styles)
	{
		QByteArray bytes;
		QBuffer buf(&bytes);
		buf.open(QIODevice::WriteOnly);
		QZipWriter zip(&buf);
		zip.addFile(
			"[Content_Types].xml",
			QByteArray(
				R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="png" ContentType="image/png"/><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)"));
		zip.addFile(
			"_rels/.rels",
			QByteArray(
				R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"));
		QByteArray xml;
		QXmlStreamWriter writer(&xml);
		writer.writeStartDocument();
		writer.writeStartElement("w:document");
		writer.writeNamespace("http://schemas.openxmlformats.org/wordprocessingml/2006/main", "w");
		writer.writeNamespace("http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing", "wp");
		writer.writeNamespace("http://schemas.openxmlformats.org/drawingml/2006/main", "a");
		writer.writeNamespace("http://schemas.openxmlformats.org/drawingml/2006/picture", "pic");
		writer.writeNamespace("http://schemas.openxmlformats.org/officeDocument/2006/relationships", "r");
		QByteArray rels = R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)";
		int index = 0;
		writer.writeStartElement("w:body");
		for (auto b = doc.begin(); b.isValid(); b = b.next())
		{
			writer.writeStartElement("w:p");
			if (auto list = b.textList())
			{
				writer.writeStartElement("w:r");
				auto marker = list->itemText(b);
				writer.writeTextElement("w:t", marker.isEmpty() ? QString("•") : marker);
				writer.writeEmptyElement("w:tab");
				writer.writeEndElement();
			}
			for (auto it = b.begin(); !it.atEnd(); ++it)
			{
				auto fragment = it.fragment();
				auto format = fragment.charFormat();
				writer.writeStartElement("w:r");
				if (format.isImageFormat())
				{
					auto name = format.toImageFormat().name();
					auto url = doc.baseUrl().resolved(QUrl(name));
					auto image = doc.resource(QTextDocument::ImageResource, url).value<QImage>();
					if (image.isNull() && url.isLocalFile())
						image.load(url.toLocalFile());
					if (!image.isNull())
					{
						QByteArray pixels;
						QBuffer png(&pixels);
						png.open(QIODevice::WriteOnly);
						image.save(&png, "PNG");
						auto id = QByteArray::number(++index);
						auto file = "media/image" + id + ".png";
						zip.addFile(QString::fromLatin1("word/" + file), pixels);
						rels += "<Relationship Id=\"img" + id +
								"\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
								"Target=\"" +
								file + "\"/>";
						auto size = image.size();
						if (size.width() > 580 || size.height() > 830)
							size.scale(580, 830, Qt::KeepAspectRatio);
						auto extent = [&](QString tag)
						{
							writer.writeEmptyElement(tag);
							writer.writeAttribute("cx", QString::number(size.width() * 9525));
							writer.writeAttribute("cy", QString::number(size.height() * 9525));
						};
						auto props = [&](QString tag)
						{
							writer.writeEmptyElement(tag);
							writer.writeAttribute("id", QString::number(index));
							writer.writeAttribute("name", name);
						};
						writer.writeStartElement("w:drawing");
						writer.writeStartElement("wp:inline");
						extent("wp:extent");
						props("wp:docPr");
						writer.writeStartElement("a:graphic");
						writer.writeStartElement("a:graphicData");
						writer.writeAttribute("uri", "http://schemas.openxmlformats.org/drawingml/2006/picture");
						writer.writeStartElement("pic:pic");
						writer.writeStartElement("pic:nvPicPr");
						props("pic:cNvPr");
						writer.writeEmptyElement("pic:cNvPicPr");
						writer.writeEndElement();
						writer.writeStartElement("pic:blipFill");
						writer.writeEmptyElement("a:blip");
						writer.writeAttribute("r:embed", "img" + QString::number(index));
						writer.writeStartElement("a:stretch");
						writer.writeEmptyElement("a:fillRect");
						writer.writeEndElement();
						writer.writeEndElement();
						writer.writeStartElement("pic:spPr");
						writer.writeStartElement("a:xfrm");
						writer.writeEmptyElement("a:off");
						writer.writeAttribute("x", "0");
						writer.writeAttribute("y", "0");
						extent("a:ext");
						writer.writeEndElement();
						writer.writeStartElement("a:prstGeom");
						writer.writeAttribute("prst", "rect");
						writer.writeEmptyElement("a:avLst");
						for (int depth = 0; depth < 8; ++depth)
							writer.writeEndElement();
						continue;
					}
				}
				if (styled)
				{
					using namespace appearance;
					int role = b.blockFormat().headingLevel();
					if (!role && b.blockFormat().hasProperty(QTextFormat::BlockCodeFence))
						role = Code;
					if (!role)
						role = format.isAnchor()					? Link
							   : format.fontFixedPitch()			? Inline
							   : format.fontWeight() >= QFont::Bold ? Strong
							   : format.fontItalic()				? Emphasis
							   : b.textList()						? List
																	: Body;
					auto style = styles.value(role);
					writer.writeStartElement("w:rPr");
					writer.writeEmptyElement("w:rFonts");
					for (auto key : {"w:ascii", "w:hAnsi", "w:eastAsia"})
						writer.writeAttribute(key, style.family.isEmpty() ? doc.defaultFont().family() : style.family);
					if (style.bold.value_or(specs[role].bold || format.fontWeight() >= QFont::Bold))
						writer.writeEmptyElement("w:b");
					if (style.italic.value_or(specs[role].italic || format.fontItalic()))
						writer.writeEmptyElement("w:i");
					if (style.color.isValid() && style.color != Qt::white)
					{
						writer.writeEmptyElement("w:color");
						writer.writeAttribute("w:val", style.color.name().mid(1));
					}
					writer.writeEmptyElement("w:sz");
					writer.writeAttribute("w:val", QString::number(qRound(2 * pointSize(styles, role))));
					writer.writeEndElement();
				}
				writer.writeStartElement("w:t");
				writer.writeAttribute("xml:space", "preserve");
				writer.writeCharacters(format.isImageFormat() ? format.toImageFormat().name() : fragment.text());
				writer.writeEndElement();
				writer.writeEndElement();
			}
			writer.writeEndElement();
		}
		writer.writeEndDocument();
		if (writer.hasError())
			return false;
		zip.addFile("word/document.xml", xml);
		if (index)
			zip.addFile("word/_rels/document.xml.rels", rels + "</Relationships>");
		zip.close();
		return zip.status() == QZipWriter::NoError && writeFile(dest, bytes);
	}
} // namespace
bool Window::exportHtml(const QString &target)
{
	return exportDocument(target, 0);
}
bool exportMarkdown(const QString &target, int mode, const QString &path, const QString &markdown,
					const appearance::Styles &styles)
try
{
	if (target.isEmpty() || (!path.isEmpty() && Reading::key(path) == Reading::key(target)))
		return false;
	if (mode == 3)
		return bundle(path, markdown, target);
	if (mode < 3)
		return writePage(webPage(markdown, path, target), target, mode);
	QTextDocument doc;
	doc.setBaseUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath() + "/"));
	renderMarkdown(doc, markdown);
	if (mode >= 6)
		return wordFile(target, doc, mode == 6, styles);
	QSaveFile out(target);
	if (!out.open(QIODevice::WriteOnly))
		return false;
	{
		QPdfWriter pdf(&out);
		pdf.setResolution(96);
		pdf.setPageSize(QPageSize(QPageSize::A4));
		auto page = pdf.pageLayout().paintRectPixels(96).size();
		doc.setPageSize(page);
		QTextDocument contents;
		contents.setPageSize(page);
		if (mode == 5)
		{
			int offset = 1;
			for (int pass = 0; pass < 4; ++pass)
			{
				QString toc = uiText("<h1>目录</h1>");
				for (auto b = doc.begin(); b.isValid(); b = b.next())
				{
					int level = b.blockFormat().headingLevel();
					if (!level)
						continue;
					int number = 1 + offset + int(doc.documentLayout()->blockBoundingRect(b).top() / page.height());
					toc += QString("<p style='margin-left:%1px'>%2 ··· %3</p>")
							   .arg((level - 1) * 18)
							   .arg(b.text().toHtmlEscaped())
							   .arg(number);
				}
				contents.setHtml(toc);
				if (offset == contents.pageCount())
					break;
				offset = contents.pageCount();
			}
		}
		QPainter painter(&pdf);
		if (!painter.isActive())
			return false;
		bool first = true;
		auto printPages = [&](QTextDocument &document)
		{
			for (int i = 0; i < document.pageCount(); ++i)
			{
				if (!first && !pdf.newPage())
					return false;
				first = false;
				painter.save();
				painter.translate(0, -i * page.height());
				document.drawContents(&painter, QRectF(0, i * page.height(), page.width(), page.height()));
				painter.restore();
			}
			return true;
		};
		if ((mode == 5 && !printPages(contents)) || !printPages(doc) || !painter.end())
			return false;
	}
	return out.commit();
}
catch (...)
{
	return false;
}

bool Window::exportDocument(const QString &target, int mode)
{
	return exportMarkdown(target, mode, path, source(), edit->componentStyles());
}
