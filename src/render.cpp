#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <QSvgGenerator>
#include <QDir>
#include <QFile>
#include <QBuffer>
#include <QRegularExpression>
#include <QSettings>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#undef TRANSPARENT
#endif
#ifdef CAM_HARMONY_UI
#include "desktop.h"
#include <QDirIterator>
#include <QMutex>
#include <QSaveFile>
#include <QStandardPaths>

// MicroTeX reads XML and fonts via native file paths, not Qt resources.
static QString texRoot()
{
	auto base = qApp->property("texCache").toString();
	if (base.isEmpty()) base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
	QDir root(base + "/microtex");
	QDirIterator iter(":/tex", QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
	while (iter.hasNext())
	{
		QFile input(iter.next());
		auto path = root.filePath(input.fileName().mid(6));
		if (!input.open(QIODevice::ReadOnly) || !root.mkpath(QFileInfo(path).absolutePath()))
		{ qWarning() << "Cannot read formula resource" << path << input.errorString(); return {}; }
		const auto bytes = input.readAll();
		QFile existing(path);
		if (existing.open(QIODevice::ReadOnly) && existing.readAll() == bytes)
			continue;
		existing.close();
		QSaveFile copy(path);
		if (!copy.open(QIODevice::WriteOnly) || copy.write(bytes) != bytes.size() || !copy.commit())
		{ qWarning() << "Cannot cache formula resource" << path << copy.errorString(); return {}; }
	}
	return root.exists(".clatexmath-res_root") ? root.absolutePath() : QString();
}
#endif
#include "latex.h"
#include "platform/qt/graphic_qt.h"

extern "C" char *diagram_render(const char *);
extern "C" char *diagram_render_light(const char *);
extern "C" void diagram_free(char *);

// Mathematical glyphs are paths in SVG, avoiding a dependency on installed TeX fonts.
class VectorGraphics final : public tex::Graphics2D_qt
{
  public:
	using tex::Graphics2D_qt::Graphics2D_qt;
	void drawText(const std::wstring &text, float x, float y) override
	{
		auto painter = getQPainter();
		QPainterPath path;
		auto font = static_cast<const tex::Font_qt *>(getFont())->getQFont();
		path.addText(QPointF(x, y), font, tex::wstring_to_QString(text));
		painter->fillPath(path, painter->pen().brush());
	}
};
static QImage formula(QString input, bool light = false, QIODevice *svg = nullptr)
{
	int depth = 0;
	bool escape = false;
	for (QChar c : input)
	{
		if (escape)
		{
			escape = false;
			continue;
		}
		if (c == '\\')
			escape = true;
		if (c == '{' && ++depth > 48)
			return {};
		if (c == '}' && --depth < 0)
			return {};
	}
	if (depth || escape || input.size() > 4096)
		return {};
	static bool ready = false;
	if (!ready)
	{
#ifdef CAM_HARMONY_UI
		auto root = texRoot();
		if (root.isEmpty()) { qWarning("Missing formula resources"); return {}; }
		tex::LaTeX::init(root.toStdString());
#else
		if (!QFile::exists("res/.clatexmath-res_root"))
			return {};
		tex::LaTeX::init("res");
#endif
		ready = true;
	}
	std::unique_ptr<tex::TeXRender> texRender(
		tex::LaTeX::parse(input.toStdWString(), 1600, 38, 8, light ? 0xff243342 : 0xffffffff));
	if (!texRender)
		return {};
	int w = texRender->getWidth(), h = texRender->getHeight();
	if (w < 1 || h < 1 || w > 4096 || h > 2048)
		return {};
	QImage out(w + 12, h + 12, QImage::Format_ARGB32_Premultiplied);
	out.fill(Qt::transparent);
	QSvgGenerator vector;
	if (svg)
	{
		vector.setOutputDevice(svg);
		vector.setSize(out.size());
		vector.setViewBox(QRect(QPoint(), out.size()));
		vector.setTitle("camelliaMd formula");
	}
	QPainter painter;
	if (!painter.begin(svg ? static_cast<QPaintDevice *>(&vector) : static_cast<QPaintDevice *>(&out)))
		return {};
	painter.setRenderHint(QPainter::Antialiasing);
	if (svg)
	{
		VectorGraphics graphics(&painter);
		texRender->draw(graphics, 6, 6);
	}
	else
	{
		tex::Graphics2D_qt graphics(&painter);
		texRender->draw(graphics, 6, 6);
	}
	painter.end();
	out.setText("tex-baseline", QString::number(6 + h * texRender->getBaseline()));
	return out;
}

static QByteArray flowSvg(const QString &input, bool light = false)
{
	if (!input.startsWith("flowchart ") && !input.startsWith("graph "))
		return {};
	std::unique_ptr<char, decltype(&diagram_free)> svg(
		(light ? diagram_render_light : diagram_render)(input.toUtf8().constData()), diagram_free);
	if (!svg)
		return {};
	// Qt SVG ignores dy between consecutive tspans. Emit separate text nodes
	// for the renderer's multiline labels so native PNG previews match SVG.
	QString xml = QString::fromUtf8(svg.get());
	static const QRegularExpression lines(
		R"re(<text x="([^"]+)" y="([^"]+)"([^>]*)>((?:<tspan x="[^"]+" dy="[^"]+">[^<]*</tspan>){2,})</text>)re");
	static const QRegularExpression span(R"re(<tspan x="([^"]+)" dy="([^"]+)">([^<]*)</tspan>)re");
	auto match = lines.globalMatch(xml);
	QString result;
	qsizetype start = 0;
	while (match.hasNext())
	{
		auto group = match.next();
		result += xml.mid(start, group.capturedStart() - start);
		double y = group.captured(2).toDouble();
		auto parts = span.globalMatch(group.captured(4));
		while (parts.hasNext())
		{
			auto part = parts.next();
			y += part.captured(2).toDouble();
			result += "<text x=\"" + part.captured(1) + "\" y=\"" + QString::number(y, 'f', 2) + "\"" +
					  group.captured(3) + ">" + part.captured(3) + "</text>";
		}
		start = group.capturedEnd();
	}
	return (result + xml.mid(start)).toUtf8();
}
static QImage flow(const QString &input, bool light = false)
{
	QSvgRenderer renderer(flowSvg(input, light));
	auto size = renderer.defaultSize();
	if (!renderer.isValid() || size.isEmpty() || size.width() > 30000 || size.height() > 30000)
		return {};
	size *= 2;
	// Keep narrow, tall diagrams legible within the editor's 24 MiB cache.
	size.scale(qMin(size.width(), 3000), qMin(size.height(), 30000), Qt::KeepAspectRatio);
	const double pixels = double(size.width()) * size.height();
	if (pixels > 5000000.)
		size *= qSqrt(5000000. / pixels);
	if (size.isEmpty())
		return {};
	QImage out(size, QImage::Format_ARGB32_Premultiplied);
	out.fill(Qt::transparent);
	QPainter p(&out);
	renderer.render(&p);
	p.end();
	return out;
}
#ifdef CAM_HARMONY_UI
QImage harmony::render(const QString &source, bool diagram, bool light, QByteArray *svg)
try
{
	// MicroTeX keeps a shared parser, including across document windows.
	static QMutex guard;
	QMutexLocker lock(&guard);
	auto input = source.trimmed();
	if (input.isEmpty() || input.contains(QChar::Null) || input.toUtf8().size() > 65536)
		return {};
	if (diagram)
	{
		if (!svg) return flow(input, light);
		*svg = flowSvg(input, light);
		if (!QSvgRenderer(*svg).isValid()) svg->clear();
		return {};
	}
	// Do not allow a document to define persistent macros in the shared parser.
	static const QRegularExpression definitions(R"(\\(?:def|gdef|newcommand|renewcommand|newenvironment|renewenvironment|input|include|includegraphics)\b)");
	if (definitions.match(input).hasMatch()) return {};
	if (!svg) return formula(input, light);
	QBuffer buffer(svg);
	buffer.open(QIODevice::WriteOnly);
	auto image = formula(input, light, &buffer);
	if (image.isNull()) svg->clear();
	return image;
}
catch (const std::exception &e)
{
	qWarning() << "Rendering failed:" << e.what();
	if (svg) svg->clear();
	return {};
}
catch (...)
{
	if (svg) svg->clear();
	return {};
}

QByteArray harmony::renderBytes(const QString &source, bool diagram, bool light, bool svg)
{
	QByteArray data;
	auto image = render(source, diagram, light, svg ? &data : nullptr);
	if (!svg)
	{
		QBuffer buffer(&data);
		buffer.open(QIODevice::WriteOnly);
		if (!image.save(&buffer, "PNG")) return {};
	}
	return data;
}
#else
int main(int argc, char **argv)
try
{
#ifdef _WIN32
	SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
#endif
	QGuiApplication app(argc, argv);
	QDir::setCurrent(app.applicationDirPath());
	if (app.arguments().contains("--probe"))
	{
		int i = 0;
		for (auto s :
			 {"E=mc^2", R"(\int_0^1 x^2\,dx=\frac{1}{3})", R"(\sqrt{x^2+y^2})", "flowchart LR\n A[输入] --> B[输出]"})
		{
			QImage im = i == 3 ? flow(s) : formula(s);
			if (i == 3)
			{
				const auto other = flow(s, true);
				if (im.isNull() || other.isNull() || im.pixelColor(0, 0).alpha() || other.pixelColor(0, 0).alpha())
					return 19;
			}
			int ink = 0;
			for (int y = 0; y < im.height(); ++y)
				for (int x = 0; x < im.width(); ++x)
					if (qAlpha(im.pixel(x, y)))
						++ink;
			if (ink < 50 || !im.save(QString("probe%1.png").arg(i)))
				return 10 + i;
			++i;
		}
		return formula("\\frac{").isNull() && flow("bad").isNull() ? 0 : 20;
	}
#ifdef _WIN32
	_setmode(_fileno(stdin), _O_BINARY);
	_setmode(_fileno(stdout), _O_BINARY);
#endif
	QFile in, out;
	if (!in.open(stdin, QIODevice::ReadOnly) || !out.open(stdout, QIODevice::WriteOnly))
		return 2;
	auto data = in.read(65537);
	if (data.size() > 65536 || data.contains('\0'))
		return 3;
	auto input = QString::fromUtf8(data).trimmed();
	bool light = app.arguments().contains("--light");
	if (app.arguments().contains("--svg"))
	{
		if (app.arguments().contains("--flow"))
		{
			auto bytes = flowSvg(input, light);
			if (bytes.isEmpty() || !QSvgRenderer(bytes).isValid() || out.write(bytes) != bytes.size())
				return 4;
		}
		else if (formula(input, light, &out).isNull())
			return 4;
		out.flush();
		return 0;
	}
	auto image = app.arguments().contains("--flow") ? flow(input, light) : formula(input, light);
	if (image.isNull() || !image.save(&out, "PNG"))
		return 4;
	out.flush();
	return 0;
}
catch (...)
{
	return 5;
}

#endif
