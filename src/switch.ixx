module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>

export module cam.ui:toggle;

export {
	class Switch final : public QCheckBox
	{
	  public:
		explicit Switch(QString label) : QCheckBox(label)
		{
			setCursor(Qt::PointingHandCursor);
			setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
		}
		QSize sizeHint() const override
		{
			return {54 + (text().isEmpty() ? 0 : fontMetrics().horizontalAdvance(text()) + 8),
					qMax(28, fontMetrics().height() + 6)};
		}
		QSize minimumSizeHint() const override
		{
			return sizeHint();
		}

	  protected:
		bool hitButton(const QPoint &pos) const override
		{
			return rect().contains(pos);
		}
		void paintEvent(QPaintEvent *) override
		{
			QPainter p(this);
			p.setRenderHint(QPainter::Antialiasing);
			auto ink = palette().color(QPalette::WindowText);
			auto accent = QColor(window()->property("accent").toString());
			if (!accent.isValid())
				accent = ink.lightness() > 128 ? QColor("#86b9ed") : QColor("#2464aa");
			if (!isEnabled())
				p.setOpacity(.45);
			int y = height() / 2;
			p.setPen(ink);
			p.drawText(QRect(0, 0, width() - 56, height()), Qt::AlignLeft | Qt::AlignVCenter, text());
			p.translate(width() - 52, y);
			if (hasFocus() && focusPolicy() != Qt::NoFocus)
			{
				p.setPen(QPen(accent, 1, Qt::DotLine));
				p.drawRoundedRect(QRectF(-2, -13, 54, 26), 13, 13);
			}
			p.setPen(QPen(isChecked() || underMouse() ? accent : ink, 1.2));
			p.setBrush(isChecked() ? accent : QColor(128, 128, 128, 40));
			p.drawRoundedRect(QRectF(0, -10, 49, 20), 10, 10);
			auto fg = isChecked() ? (accent.lightness() > 140 ? QColor("#111820") : QColor(Qt::white)) : ink;
			p.setPen(Qt::NoPen);
			p.setBrush(fg);
			p.drawEllipse(QPointF(isChecked() ? 39 : 10, 0), 7, 7);
			auto f = font();
			f.setPixelSize(12);
			p.setFont(f);
			p.setPen(fg);
			p.drawText(QRect(isChecked() ? 5 : 21, -10, 23, 20), Qt::AlignCenter, isChecked() ? uiText("开") : uiText("关"));
		}
	};
}
