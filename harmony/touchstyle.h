#pragma once
#include <QtWidgets/QtWidgets>

namespace harmony {
class TouchItem final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const override {
        auto size = QStyledItemDelegate::sizeHint(opt, index);
        size.setHeight(qMax(48, size.height() + 8));
        return size;
    }
};

// Harmony can deliver a finger drag as either touch or a left mouse drag.
// Intercept both before the combo view starts selecting rows at its edges.
class PopupTouch final : public QObject {
    QComboBox *box;
    QScrollBar *bar;
    QPropertyAnimation glide;
    QElapsedTimer clock;
    QPointF start;
    qreal lastY = 0, velocity = 0;
    bool active = false, dragged = false, touching = false;

    void begin(QPointF pos) {
        dragged = glide.state() == QAbstractAnimation::Running;
        glide.stop();
        active = true;
        start = pos;
        lastY = pos.y();
        velocity = 0;
        clock.start();
    }
    void move(QPointF pos) {
        if (!dragged && (pos - start).manhattanLength() < 5) return;
        dragged = true;
        const int delta = qRound(lastY - pos.y());
        if (!delta) return;
        const auto elapsed = qMax<qint64>(1, clock.restart());
        const int before = bar->value();
        bar->setValue(before + delta);
        lastY -= delta;
        const qreal speed = qBound(-3., (bar->value() - before) / qreal(elapsed), 3.);
        velocity = velocity * speed <= 0 ? speed : .4 * velocity + .6 * speed;
    }
    void finish(QPointF pos) {
        move(pos);
        active = false;
        if (dragged) {
            if (clock.elapsed() < 75 && qAbs(velocity) > .15) {
                const int end = qBound(bar->minimum(), bar->value() + qRound(velocity * 120), bar->maximum());
                glide.setStartValue(bar->value());
                glide.setEndValue(end);
                glide.start();
            }
            return;
        }
        auto index = box->view()->indexAt(pos.toPoint());
        if (!index.isValid() || !(index.flags() & Qt::ItemIsEnabled) ||
            !(index.flags() & Qt::ItemIsSelectable)) return;
        auto view = box->view();
        view->setCurrentIndex(index);
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(view, &enter);
    }
public:
    explicit PopupTouch(QComboBox *owner) : QObject(owner), box(owner),
        bar(owner->view()->verticalScrollBar()), glide(bar, "value") {
        auto view = box->view();
        view->setAutoScroll(false);
        view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        glide.setDuration(360);
        glide.setEasingCurve(QEasingCurve::OutCubic);
        auto viewport = view->viewport();
        viewport->setAttribute(Qt::WA_AcceptTouchEvents);
        viewport->installEventFilter(this);
    }
    bool eventFilter(QObject *, QEvent *event) override {
        const auto type = event->type();
        switch (type) {
        case QEvent::Hide:
        case QEvent::TouchCancel:
            glide.stop();
            touching = active = false;
            return false;
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd: {
            event->accept();
            auto touch = static_cast<QTouchEvent *>(event);
            touching = type != QEvent::TouchEnd;
            if (touch->points().size() != 1) {
                active = false;
                return true;
            }
            const auto pos = touch->points().first().position();
            if (type == QEvent::TouchBegin) begin(pos);
            else if (active && type == QEvent::TouchEnd) finish(pos);
            else if (active) move(pos);
            return true;
        }
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::MouseButtonRelease: {
            auto mouse = static_cast<QMouseEvent *>(event);
            if (touching) return true;
            if (type == QEvent::MouseMove) {
                if (!active) return false;
                move(mouse->position());
            } else if (mouse->button() != Qt::LeftButton) return false;
            else if (type == QEvent::MouseButtonRelease) {
                if (active) finish(mouse->position());
            } else begin(mouse->position());
            return true;
        }
        default: return false;
        }
    }
};

class TouchStyle final : public QProxyStyle {
public:
    TouchStyle() : QProxyStyle("Fusion") {}
    using QProxyStyle::polish;
    void polish(QWidget *widget) override {
        QProxyStyle::polish(widget);
        if (widget->isWindow() && widget->parentWidget())
            widget->setAttribute(Qt::WA_WindowPropagation);
        if (auto menu = qobject_cast<QMenu *>(widget)) {
            menu->setAttribute(Qt::WA_TranslucentBackground);
            menu->setAttribute(Qt::WA_AcceptTouchEvents);
            menu->installEventFilter(this);
        }
        auto box = qobject_cast<QComboBox *>(widget);
        if (!box || box->property("touchList").toBool()) return;
        box->setProperty("touchList", true);
        box->setItemDelegate(new TouchItem(box));
        box->setMaxVisibleItems(7);
        new PopupTouch(box);
    }
    bool eventFilter(QObject *obj, QEvent *event) override {
        auto popup = qobject_cast<QMenu *>(obj);
        if (popup && (event->type() == QEvent::TouchBegin || event->type() == QEvent::TouchUpdate ||
                      event->type() == QEvent::TouchEnd)) {
            auto touch = static_cast<QTouchEvent *>(event);
            event->accept();
            if (touch->points().isEmpty()) return true;
            auto pos = touch->points().first().position();
            if (event->type() == QEvent::TouchBegin) {
                popup->setProperty("touchStart", pos);
                popup->setProperty("dragged", false);
                return true;
            }
            auto start = popup->property("touchStart").toPointF();
            auto dy = pos.y() - start.y();
            if ((pos - start).manhattanLength() >= QApplication::startDragDistance())
                popup->setProperty("dragged", true);
            if (popup->property("dragged").toBool()) {
                if (qAbs(dy) >= 32) {
                    QWheelEvent wheel(pos, popup->mapToGlobal(pos), {}, QPoint(0, 120 * int(dy / 32)),
                                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                    popup->setProperty("touchStart", pos);
                    QApplication::sendEvent(popup, &wheel);
                }
            } else if (event->type() == QEvent::TouchEnd) {
                QPointer<QMenu> guard(popup);
                for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
                    if (!guard) break;
                    QMouseEvent tap(type, pos, popup->mapToGlobal(pos), Qt::LeftButton,
                                    type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(popup, &tap);
                }
            }
            return true;
        }
        if (event->type() == QEvent::Show) {
            if (auto menu = qobject_cast<QMenu *>(obj)) {
                static const QRegularExpression mnemonic(QStringLiteral(R"(\s*[(（]\s*&[A-Za-z]\s*[)）])"));
                for (auto action : menu->actions()) {
                    if (action->isSeparator()) {
                        action->setVisible(false);
                        continue;
                    }
                    auto label = action->text().section('\t', 0, 0);
                    label.remove(mnemonic).replace(QRegularExpression("(?<!&)&(?=[A-Za-z])"), "");
                    if (label != action->text()) action->setText(label.trimmed());
                }

            }
        }
        return QProxyStyle::eventFilter(obj, event);
    }
    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option,
                            QPainter *p, const QWidget *widget = nullptr) const override {
        if (control != CC_ScrollBar || option->state.testFlag(State_Horizontal)) {
            QProxyStyle::drawComplexControl(control, option, p, widget);
            return;
        }
        // Keep the wider hit area, but paint just a flat, narrow thumb.
        auto thumb = subControlRect(control, option, SC_ScrollBarSlider, widget);
        auto ink = option->palette.color(QPalette::WindowText);
        ink.setAlpha(option->state.testFlag(State_Sunken) ? 150 : 85);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(ink);
        p->drawRoundedRect(QRectF(thumb.center().x() - 2, thumb.y(), 4, thumb.height()), 2, 2);
        p->restore();
    }
    void drawPrimitive(PrimitiveElement element, const QStyleOption *opt, QPainter *p,
                       const QWidget *widget = nullptr) const override {
        if (element == PE_FrameFocusRect) return;
        if (element == PE_IndicatorCheckBox) {
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            const QRectF r = QRectF(opt->rect).adjusted(1, 1, -1, -1);
            auto accent = widget ? widget->property("touchAccent").value<QColor>() : QColor();
            if (!accent.isValid()) accent = opt->palette.highlight().color();
            bool checked = opt->state & State_On;
            p->setPen(QPen(checked ? accent : QColor("#909098"), 1.5));
            p->setBrush(checked ? QBrush(accent) : QBrush(Qt::NoBrush));
            p->drawRoundedRect(r, 5, 5);
            if (checked) {
                p->translate(r.topLeft());
                p->scale(r.width(), r.height());
                p->setPen(QPen(Qt::white, .12, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p->drawPolyline(QPolygonF{QPointF(.21,.52), QPointF(.42,.73), QPointF(.79,.29)});
            }
            p->restore();
            return;
        }
        QProxyStyle::drawPrimitive(element, opt, p, widget);
    }
    int styleHint(StyleHint hint, const QStyleOption *opt, const QWidget *widget,
                  QStyleHintReturn *result) const override {
        if (hint == SH_Menu_Scrollable) return 1;
        if (hint == SH_ComboBox_Popup) return 0;
        if (hint == SH_Slider_AbsoluteSetButtons && widget && widget->objectName() == "brightnessSlider")
            return Qt::LeftButton;
        if (hint == SH_ItemView_ActivateItemOnSingleClick && widget && widget->objectName() == "folderFiles")
            return 1;
        return QProxyStyle::styleHint(hint, opt, widget, result);
    }
    int pixelMetric(PixelMetric metric, const QStyleOption *opt, const QWidget *w) const override {
        if (metric == PM_IndicatorWidth || metric == PM_IndicatorHeight) return 21;
        if (metric == PM_CheckBoxLabelSpacing) return 8;
        return QProxyStyle::pixelMetric(metric, opt, w);
    }
};
}
