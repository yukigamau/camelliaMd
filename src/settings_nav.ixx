module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>
#include "draw_points.h"

export module cam.ui:settings_nav;

export {
	namespace appearance
	{
		// A single visual treatment for page links and the commands below the rule.
		inline void paintNavigation(QPainter &p, QRect rect, const QString &label, bool light, bool selected,
									bool hover, int icon = -1, QColor custom = {})
		{
			const QColor ink = light ? QColor("#25364a") : QColor("#f2f2f2");
			const QColor accent = custom.isValid() ? custom : light ? QColor("#185792") : QColor("#91b9eb");
			p.save();
			p.setClipRect(rect);
			if (selected)
			{
				p.setBrush(Qt::NoBrush);
				p.setPen(QPen(ink, 2));
				p.drawRect(QRectF(rect).adjusted(2, 1, -2, -1));
			}
			if (selected || hover)
			{
				p.setPen(Qt::NoPen);
				p.setBrush(selected ? accent : light ? QColor("#8a96a5") : QColor("#777777"));
				p.drawRoundedRect(QRectF(rect.left() + 5, rect.top() + 4, 3, rect.height() - 8), 1.5, 1.5);
			}
			if (icon >= 0)
			{
				p.save();
				p.setRenderHint(QPainter::Antialiasing);
				p.translate(rect.left() + 27, rect.center().y());
				p.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				p.setBrush(Qt::NoBrush);
				switch (icon == 0 ? 3 : icon >= 4 ? icon : icon - 1)
				{
				case 0:
					for (int i = -1; i <= 1; ++i)
					{
						int x = i == 0 ? 4 : -3, y = 6 * i;
						p.drawLine(-9, y, x - 2, y);
						p.drawLine(x + 2, y, 9, y);
						p.drawEllipse(QPointF(x, y), 2, 2);
					}
					break;
				case 1:
				{
					p.drawRoundedRect(QRectF(-10, -8, 20, 16), 2, 2);
					p.drawLine(-10, -3, 10, -3);
					p.drawLine(-6, -5, -5, -5);
					p.drawLine(-4, -3, -4, 8);
					break;
				}
				case 2:
					p.drawLine(-8, -6, 7, -6);
					p.drawLine(-8, 0, 3, 0);
					p.drawLine(-8, 6, -3, 6);
					drawing::polygon(p, {{0, 8}, {1, 4}, {8, -3}, {11, 0}, {4, 7}});
					break;
				case 3:
					drawing::polyline(p, {{-10, 0}, {0, -9}, {10, 0}});
					drawing::polyline(p, {{-8, -2}, {-8, 9}, {-2, 9}, {-2, 2}, {2, 2}, {2, 9}, {8, 9}, {8, -2}});
					break;
				case 6:
					p.drawRect(-9, 0, 18, 9);
					p.drawLine(0, 4, 0, -10);
					drawing::polyline(p, {{-5, -5}, {0, -10}, {5, -5}});
					break;
				case 5:
					drawing::polygon(p, {{-9, -9}, {4, -9}, {9, -4}, {9, 2}, {2, 9}, {-9, 9}});
					p.drawRect(-4, -9, 6, 6);
					p.drawLine(-4, 6, 7, -5);
					break;
				case 4:
					p.drawEllipse(QPointF(0, 0), 9, 9);
					p.drawLine(0, -1, 0, 5);
					p.drawPoint(0, -5);
					break;
				}
				p.restore();
			}
			p.setPen(selected ? accent : ink);
			auto text = rect.adjusted(icon == -2 ? 17 : 48, 0, -5, 0);
			p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
					   p.fontMetrics().elidedText(label, Qt::ElideRight, text.width()));
			p.restore();
		}

		class NavigationDelegate final : public QStyledItemDelegate
		{
			bool light, icons;
			QListWidget *list;
			int hovered = -1;
			bool eventFilter(QObject *object, QEvent *event) override
			{
				if (event->type() == QEvent::MouseMove || event->type() == QEvent::Leave)
				{
					int row = event->type() == QEvent::Leave
								  ? -1
								  : list->indexAt(static_cast<QMouseEvent *>(event)->position().toPoint()).row();
					if (row != hovered)
					{
						hovered = row;
						list->viewport()->update();
					}
				}
				return false;
			}

		  public:
			NavigationDelegate(QListWidget *list, bool light, bool icons)
				: QStyledItemDelegate(list), light(light), icons(icons), list(list)
			{
				list->viewport()->installEventFilter(this);
				list->setMouseTracking(true);
				list->setItemDelegate(this);
				list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			}
			QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &) const override
			{
				return {100, qMax(icons ? 43 : 36, opt.fontMetrics.height() + 14)};
			}
			void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
			{
				p->save();
				p->setFont(opt.font);
				paintNavigation(*p, opt.rect, index.data().toString(), list->window()->property("lightUI").toBool(),
								opt.state & QStyle::State_Selected, index.row() == hovered, icons ? index.row() : -2,
								QColor(list->window()->property("accent").toString()));
				p->restore();
			}
		};

		class NavigationButton final : public QPushButton
		{
			bool light, back, compact;

		  public:
			NavigationButton(const QString &text, bool light, bool back = false, bool compact = false)
				: QPushButton(text), light(light), back(back), compact(compact)
			{
				setAttribute(Qt::WA_Hover);
				setCursor(Qt::PointingHandCursor);
				setFlat(true);
				setFixedHeight(back ? 52 : compact ? 36 : 43);
				setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
				if (back)
				{
					setToolTip(uiText("保存设置并返回编辑"));
					setAccessibleName(uiText("返回编辑"));
				}
			}
			void paintEvent(QPaintEvent *) override
			{
				QPainter p(this);
				const bool light = window()->property("lightUI").toBool();
				if (!back)
				{
					paintNavigation(p, rect(), text(), light, false, underMouse() || hasFocus(), compact ? -2 : -1);
					return;
				}
				p.setRenderHint(QPainter::Antialiasing);
				p.translate(27, height() / 2);
				const bool active = underMouse() || hasFocus();
				const QColor ink = light ? QColor("#25364a") : QColor("#f2f2f2");
				p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
				if (active)
					p.setBrush(QColor(128, 151, 180, 75));
				p.drawEllipse(QPointF(0, 0), 13, 13);
				drawing::polyline(p, {{-1, -6}, {-7, 0}, {-1, 6}});
				p.drawLine(-7, 0, 7, 0);
			}
		};
	} // namespace appearance
}
