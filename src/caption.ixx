module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>

export module cam.ui:caption;
export import :toggle;

export {
	class Caption final : public QWidget
	{
		QWidget *quick, *controls;
		QToolButton *maximize;
		QLabel *logo;
		QString full;
		void toggleMax()
		{
			window()->isMaximized() ? window()->showNormal() : window()->showMaximized();
		}
		void arrange()
		{
			bool narrow = width() < 910;
			if (narrow != automatic->text().isEmpty())
				automatic->setText(narrow ? "" : uiText("自动保存"));
			quick->setGeometry(10, 0, quick->sizeHint().width(), height());
			controls->setGeometry(width() - 138, 0, 138, height());
			int left = quick->geometry().right() + 6;
			int wanted = qMin(270, name->fontMetrics().horizontalAdvance(full) + 10);
			int n = qBound(168, width() / 4, 420);
			int x = qMax((width() - n) / 2, left + qMin(wanted, qMax(0, width() - left - 296)));
			if (width() < 665)
			{
				x = left + qMax(0, width() - left - 260);
				n = qMax(0, width() - x - 144);
			}
			search->setGeometry(x, (height() - 30) / 2, qMax(0, qMin(n, width() - x - 144)), 30);
			search->setVisible(!settings && search->width() >= 68);
			name->setGeometry(left, 0, qMax(0, (settings ? width() - 144 : x) - left - 4), height());
			auto label = full;
			if (name->fontMetrics().horizontalAdvance(full) > name->width() - 4)
				label = full.section(" · ", 0, 0);
			name->setText(name->fontMetrics().elidedText(label, Qt::ElideMiddle, qMax(0, name->width() - 4)));
			maximize->setText(window()->isMaximized() ? "\uE923" : "\uE922");
			maximize->setToolTip(window()->isMaximized() ? uiText("还原") : uiText("最大化"));
		}
		bool settings = false;

	  protected:
		void resizeEvent(QResizeEvent *) override
		{
			arrange();
		}
		void mousePressEvent(QMouseEvent *e) override
		{
			if (e->button() == Qt::LeftButton)
				window()->windowHandle()->startSystemMove();
		}
		void mouseDoubleClickEvent(QMouseEvent *e) override
		{
			if (e->button() == Qt::LeftButton)
				toggleMax();
		}

	  public:
		Switch *automatic;
		QLabel *name;
		QLineEdit *search;
		QAction *skip;
		Caption(QWidget *owner) : QWidget(owner)
		{
			setObjectName("caption");
			setFixedHeight(44);
			quick = new QWidget(this);
			auto row = new QHBoxLayout(quick);
			row->setContentsMargins(0, 0, 0, 0);
			row->setSpacing(3);
			logo = new QLabel;
			logo->setPixmap(owner->windowIcon().pixmap(23, 23));
			row->addWidget(logo);
			row->addSpacing(7);
			automatic = new Switch(uiText("自动保存"));
			automatic->setAccessibleName(uiText("自动保存"));
			automatic->setObjectName("automatic");
			automatic->setToolTip(uiText("自动保存已命名的文档"));
			automatic->setFocusPolicy(Qt::NoFocus);
			row->addWidget(automatic);
			name = new QLabel(this);
			name->setObjectName("documentName");
			name->setAttribute(Qt::WA_TransparentForMouseEvents);
			name->setTextFormat(Qt::PlainText);
			search = new QLineEdit(this);
			search->setObjectName("search");
			search->setPlaceholderText(uiText("搜索    Ctrl+F"));
			search->setClearButtonEnabled(true);
			search->setToolTip(uiText("Enter 下一处，Shift+Enter 上一处，Esc 返回正文"));
			QPixmap magnifier(40, 40);
			magnifier.fill(Qt::transparent);
			QPainter p(&magnifier);
			p.setRenderHint(QPainter::Antialiasing);
			p.setPen(QPen(QColor("#8997a6"), 3, Qt::SolidLine, Qt::RoundCap));
			p.drawEllipse(QPointF(17, 16), 11, 11);
			p.drawLine(25, 24, 35, 34);
			p.end();
			skip = search->addAction(QIcon(magnifier), QLineEdit::LeadingPosition);
			skip->setCheckable(true);
			skip->setChecked(true);
			skip->setObjectName("ignoreMarkdown");
			auto mode = [this](bool enabled)
			{
				skip->setToolTip(enabled ? uiText("已忽略 Markdown 标记，点击搜索源码")
										 : uiText("正在搜索源码，点击忽略 Markdown 标记"));
				search->setPlaceholderText(enabled ? uiText("搜索    Ctrl+F") : uiText("搜索源码    Ctrl+F"));
			};
			connect(skip, &QAction::toggled, this, mode);
			mode(true);
			controls = new QWidget(this);
			auto buttons = new QHBoxLayout(controls);
			buttons->setContentsMargins(0, 0, 0, 0);
			buttons->setSpacing(0);
			auto control = [&](QString id, QString symbol, QString label, auto fn)
			{
				auto b = new QToolButton;
				b->setProperty("ownTypeface", true);
				b->setObjectName(id);
				b->setText(symbol);
				b->setToolTip(label);
				b->setAccessibleName(label);
				b->setFixedSize(46, 44);
				b->setFocusPolicy(Qt::NoFocus);
				buttons->addWidget(b);
				connect(b, &QToolButton::clicked, this, fn);
				return b;
			};
			control("minimize", "\uE921", uiText("最小化"),
					[owner]
					{
						owner->showMinimized();
					});
			maximize = control("maximize", "\uE922", uiText("最大化"),
							   [this]
							   {
								   toggleMax();
							   });
			control("closeWindow", "\uE8BB", uiText("关闭"),
					[owner]
					{
						owner->close();
					});
		}
		void attach(QAction *a)
		{
			auto button = new QToolButton;
			button->setDefaultAction(a);
			button->setFocusPolicy(Qt::NoFocus);
			button->setIconSize({19, 19});
			quick->layout()->addWidget(button);
		}
		void title(QString value)
		{
			full = value;
			name->setToolTip(full);
			arrange();
		}
		void preferences(bool open)
		{
			settings = open;
			automatic->setVisible(!open);
			for (auto button : quick->findChildren<QToolButton *>())
				button->setVisible(!open);
			quick->layout()->invalidate();
			arrange();
		}
	};
}
