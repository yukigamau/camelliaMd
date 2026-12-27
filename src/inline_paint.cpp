module;
#include <QtWidgets/QtWidgets>
#include <md4c.h>
module cam.ui;
import cam.markdown;

void Editor::activeMath()
{
	auto c = textCursor();
	auto b = c.block();
	auto text = b.text();
	QList<FormulaBox> next;
	if (!highlight->sourceMode && !c.hasSelection() && b.userState() <= 0 && b.previous().userState() <= 0 &&
		text.size() <= 16384 && (text.contains('$') || text.contains("\\(") || text.contains("\\[")))
	{
		auto line = texmarks::normalize(text);
		auto bytes = line.toStdString();
		auto pos = c.positionInBlock();
		int delimiter = 0;
		for (auto &e : cam::parse(bytes))
		{
			if (e.kind == cam::Event::spanStart)
				delimiter = e.type == MD_SPAN_LATEXMATH ? 1 : e.type == MD_SPAN_LATEXMATH_DISPLAY ? 2 : 0;
			if (!delimiter || e.kind != cam::Event::content || e.type != MD_TEXT_LATEXMATH ||
				e.offset == std::string::npos)
				continue;
			int start = QString::fromUtf8(bytes.data(), e.offset).size() - delimiter;
			auto body = QString::fromStdString(e.value);
			int length = body.size() + 2 * delimiter;
			auto mark = QString(delimiter, '$');
			if (start < 0 || line.mid(start, length) != mark + body + mark || (start <= pos && pos <= start + length))
				continue;
			auto image = fetch("M" + body);
			if (image.isNull())
				continue;
			auto max = qMax(48, viewport()->width() - 2 * int(document()->documentMargin()) - 12);
			if (image.deviceIndependentSize().width() > max)
				image.setDevicePixelRatio(double(image.width()) / max);
			next.append({start, length, image});
		}
	}
	if (!highlight->sourceMode && !c.hasSelection() && b.userState() <= 0 && text.contains("!["))
	{
		static const QRegularExpression img(R"(!\[[^\]]*\]\((?:<([^>]+)>|([^)]+))\))");
		auto matches = img.globalMatch(text);
		while (matches.hasNext())
		{
			auto m = matches.next();
			if (c.positionInBlock() >= m.capturedStart() && c.positionInBlock() <= m.capturedEnd())
				continue;
			auto path = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
			path.remove(QRegularExpression(R"re(\s+["'].*["']\s*$)re"));
			auto im = remoteImages.value(path);
			auto local = editing::localImagePath(base, path);
			if (!local.isEmpty())
			{
				QImageReader reader(local);
				auto size = reader.size();
				if (size.isValid() && qint64(size.width()) * size.height() <= 12000000)
					im = reader.read();
			}
			else if (im.isNull() && path.startsWith("https://"))
				requestRemoteImage(path);
			if (im.isNull())
				continue;
			int width = qMax(48, viewport()->width() - 52);
			if (im.width() > width || im.height() > 480)
				im = im.scaled(width, 480, Qt::KeepAspectRatio, Qt::SmoothTransformation);
			next.append({int(m.capturedStart()), int(m.capturedLength()), im});
		}
	}
	auto prev = highlight->active;
	if (next.isEmpty())
		b = {};
	if (prev == b && next == highlight->equations)
		return;
	highlight->active = b;
	highlight->equations = next;
	if (prev.isValid() && prev != b)
		highlight->rehighlightBlock(prev);
	if (b.isValid())
		highlight->rehighlightBlock(b);
}

void Editor::paintInline(QPainter &painter, QTextBlock b, QPointF origin)
{
	auto layout = b.layout();
	auto preedit = layout->preeditAreaPosition();
	auto index = [&](int pos)
	{
		return pos + (preedit >= 0 && pos >= preedit ? int(layout->preeditAreaText().size()) : 0);
	};
	painter.save();
	if (b == highlight->active)
	{
		for (auto &box : highlight->equations)
		{
			int i = index(box.start);
			auto line = layout->lineForTextPosition(i);
			if (!line.isValid())
				continue;
			auto &im = box.image;
			bool valid = false;
			auto baseline = im.text("tex-baseline").toDouble(&valid) / im.devicePixelRatio();
			auto y = valid ? line.ascent() - baseline : (line.height() - im.deviceIndependentSize().height()) * .5;
			painter.drawImage(origin + QPointF(line.cursorToX(i) + 1, line.y() + y), im);
		}
	}
	for (auto &run : layout->formats())
	{
		auto value = run.format.property(QTextFormat::UserProperty + 1);
		if (!value.isValid())
			continue;
		int pos = run.start;
		auto line = layout->lineForTextPosition(pos);
		if (!line.isValid())
			continue;
		auto font = run.format.font();
		auto width = font.letterSpacing();
		font.setLetterSpacing(QFont::PercentageSpacing, 100);
		painter.setFont(font);
		QPointF at = origin + QPointF(line.cursorToX(pos), line.y() + line.ascent());
		paintColorChip(painter, at - QPointF(0, width * .82), width - 2, value.value<QColor>());
		painter.setPen(run.format.property(QTextFormat::UserProperty + 2).value<QColor>());
		painter.drawText(at + QPointF(width, 0), "#");
	}
	painter.restore();
}
