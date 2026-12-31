module;
#include <QtWidgets/QtWidgets>
#include "draw_points.h"

export module cam.ui:toolbar;
export import :theme;

export {
	namespace toolbar
	{
		enum class Symbol
		{
			New,
			Open,
			Save,
			Undo,
			Redo,
			Bold,
			Italic,
			Strike,
			Code,
			Marks
		};
		inline QIcon icon(Symbol symbol, bool light = false, QColor accent = {})
		{
			QPixmap image(72, 72);
			image.fill(Qt::transparent);
			QPainter p(&image);
			p.scale(3, 3);
			p.setRenderHint(QPainter::Antialiasing);
			const QColor ink(light ? "#222222" : "#f2f2f2");
			const QColor paper(light ? "#fafafa" : "#191919");
			p.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
			switch (symbol)
			{
			case Symbol::New:
				drawing::polyline(p, {{14, 3}, {5, 3}, {5, 21}, {19, 21}, {19, 8}, {14, 3}, {14, 8}, {19, 8}});
				p.setPen(QPen(ink, 1.8));
				p.drawLine(9, 14, 15, 14);
				p.drawLine(12, 11, 12, 17);
				break;
			case Symbol::Open:
				p.setBrush(QColor("#858585"));
				p.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				drawing::polygon(p, {{3, 19}, {3, 5}, {10, 5}, {12, 7}, {20, 7}, {20, 19}});
				p.setBrush(paper);
				drawing::polygon(p, {{3, 19}, {6, 10}, {22, 10}, {19, 19}});
				break;
			case Symbol::Save:
				p.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				p.setBrush(paper);
				drawing::polygon(p, {{4, 4}, {17, 4}, {21, 8}, {21, 20}, {4, 20}});
				p.setBrush(QColor("#909090"));
				p.drawRect(8, 4, 7, 5);
				p.drawRect(8, 13, 9, 7);
				break;
			case Symbol::Undo:
			case Symbol::Redo:
			{
				if (symbol == Symbol::Redo)
				{
					p.translate(24, 0);
					p.scale(-1, 1);
				}
				drawing::polyline(p, {{9, 4}, {4, 9}, {9, 14}});
				QPainterPath curve;
				curve.moveTo(4, 9);
				curve.cubicTo(15, 9, 20, 8, 20, 19);
				p.drawPath(curve);
				break;
			}
			case Symbol::Bold:
			case Symbol::Italic:
			case Symbol::Strike:
			{
				QFont face("Segoe UI");
				face.setPixelSize(18);
				face.setBold(symbol == Symbol::Bold);
				face.setItalic(symbol == Symbol::Italic);
				p.setFont(face);
				p.drawText(QRect(0, 0, 24, 23), Qt::AlignCenter,
						   symbol == Symbol::Bold	  ? "B"
						   : symbol == Symbol::Italic ? "I"
													  : "S");
				if (symbol == Symbol::Strike)
					p.drawLine(5, 12, 19, 12);
				break;
			}
			case Symbol::Marks:
			{
				QFont face("Segoe UI");
				face.setPixelSize(20);
				face.setBold(true);
				p.setFont(face);
				p.drawText(QRect(0, 0, 24, 23), Qt::AlignCenter, "¶");
				break;
			}
			case Symbol::Code:
				drawing::polyline(p, {{7, 7}, {2, 12}, {7, 17}});
				drawing::polyline(p, {{17, 7}, {22, 12}, {17, 17}});
				p.drawLine(14, 5, 10, 19);
				break;
			}
			p.end();
			QIcon result(image);
			result.addPixmap(image, QIcon::Normal, QIcon::Off);
			auto disabled = image.copy();
			QPainter dim(&disabled);
			dim.setCompositionMode(QPainter::CompositionMode_SourceIn);
			dim.fillRect(disabled.rect(), light ? QColor("#b0b0b0") : QColor("#606060"));
			dim.end();
			result.addPixmap(disabled, QIcon::Disabled, QIcon::Off);
			result.addPixmap(disabled, QIcon::Disabled, QIcon::On);
			if (accent.isValid())
			{
				QPainter tint(&image);
				tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
				tint.fillRect(image.rect(), accent);
				tint.end();
				result.addPixmap(image, QIcon::Active, QIcon::Off);
				result.addPixmap(image, QIcon::Active, QIcon::On);
				result.addPixmap(image, QIcon::Normal, QIcon::On);
			}
			return result;
		}
	} // namespace toolbar
}
