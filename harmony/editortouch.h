#pragma once
#include <QtWidgets/QtWidgets>

namespace harmony {
// Delay the editor press until a tap is confirmed, so a swipe never starts a selection.
class EditorTouch final : public QObject {
    QPlainTextEdit *pane;
    QScroller *scroller = QScroller::scroller(this);
    QTimer hold;
    QPoint start;
    QTextCursor word;
    enum State { Idle, Pending, Scrolling, Selecting, Cancelled } state = Idle;
    bool replay = false;
    int lineHeight() const { return qMax(1, pane->fontMetrics().lineSpacing()); }

    // QPlainTextEdit scrolls in lines, while QScroller works in pixels.
    bool event(QEvent *e) override {
        if (e->type() == QEvent::ScrollPrepare) {
            auto prep = static_cast<QScrollPrepareEvent *>(e);
            auto bar = pane->verticalScrollBar();
            prep->setViewportSize(pane->viewport()->size());
            prep->setContentPosRange(QRectF(0, 0, 0, qreal(bar->maximum()) * lineHeight()));
            prep->setContentPos(QPointF(0, qreal(bar->value()) * lineHeight()));
            prep->accept();
            return true;
        }
        if (e->type() == QEvent::Scroll) {
            auto y = static_cast<QScrollEvent *>(e)->contentPos().y();
            pane->verticalScrollBar()->setValue(qRound(y / lineHeight()));
            e->accept();
            return true;
        }
        return QObject::event(e);
    }
    void selectWord() {
        if (state != Pending) return;
        state = Selecting;
        scroller->stop();
        const auto cursor = pane->cursorForPosition(start);
        word = pane->textCursor();
        if (!word.hasSelection() || cursor.position() < word.selectionStart() || cursor.position() >= word.selectionEnd()) {
            word = cursor;
            word.select(QTextCursor::WordUnderCursor);
            pane->setTextCursor(word);
        }
    }
    void begin(QPoint pos) {
        start = pos;
        const bool moving = scroller->state() == QScroller::Scrolling;
        scroller->stop();
        state = moving ? Scrolling : Pending;
        scroller->handleInput(QScroller::InputPress, pos);
        if (!moving) hold.start();
    }
    void move(QPoint pos) {
        if ((pos - start).manhattanLength() < QApplication::startDragDistance() && state != Scrolling) return;
        hold.stop();
        if (state == Pending) state = Scrolling;
        if (state == Scrolling) scroller->handleInput(QScroller::InputMove, pos);
        if (state == Selecting) {
            const int end = pane->cursorForPosition(pos).position();
            auto cursor = word;
            cursor.setPosition(end < word.selectionStart() ? word.selectionEnd() : word.selectionStart());
            cursor.setPosition(end, QTextCursor::KeepAnchor);
            pane->setTextCursor(cursor);
        }
    }
    void finish(QPoint pos) {
        hold.stop();
        if (state == Pending && (pos - start).manhattanLength() >= QApplication::startDragDistance())
            move(pos);
        auto previous = std::exchange(state, Idle);
        if (previous == Scrolling) {
            scroller->handleInput(QScroller::InputRelease, pos);
            return;
        }
        scroller->stop();
        auto view = pane->viewport();
        if (previous == Selecting) {
            // Resolve links at the original press, even if selection moved the caret.
            QTimer::singleShot(0, this, [this] {
                auto view = pane->viewport();
                if (!view->isVisible()) return;
                QContextMenuEvent menu(QContextMenuEvent::Mouse, start, view->mapToGlobal(start));
                QApplication::sendEvent(view, &menu);
            });
        } else if (previous == Pending) {
            QScopedValueRollback guard(replay, true);
            if (pane->focusPolicy() != Qt::NoFocus) pane->setFocus(Qt::MouseFocusReason);
            for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
                QMouseEvent tap(type, pos, view->mapToGlobal(pos), Qt::LeftButton,
                                type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(view, &tap);
            }
            if (!pane->isReadOnly() && pane->hasFocus()) {
                QGuiApplication::inputMethod()->show();
                pane->ensureCursorVisible();
            }
        }
    }
    bool eventFilter(QObject *, QEvent *e) override {
        if (replay) return false;
        switch (e->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd: {
            auto touch = static_cast<QTouchEvent *>(e);
            e->accept();
            if (touch->points().size() != 1) {
                hold.stop();
                scroller->stop();
                state = e->type() == QEvent::TouchEnd ? Idle : Cancelled;
                return true;
            }
            auto pos = touch->points().first().position().toPoint();
            if (e->type() == QEvent::TouchBegin) begin(pos);
            else if (e->type() == QEvent::TouchUpdate) move(pos);
            else finish(pos);
            return true;
        }
        case QEvent::ContextMenu:
            return state != Idle;
        case QEvent::TouchCancel:
        case QEvent::Hide:
            hold.stop();
            scroller->stop();
            state = Idle;
            return false;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::MouseButtonRelease: {
            auto mouse = static_cast<QMouseEvent *>(e);
            if (mouse->modifiers() != Qt::NoModifier) return false;
            if (mouse->source() == Qt::MouseEventNotSynthesized &&
                mouse->pointingDevice()->type() != QInputDevice::DeviceType::TouchScreen &&
                !qApp->property("camPhone").toBool()) return false;
            if (e->type() == QEvent::MouseMove) {
                if (!(mouse->buttons() & Qt::LeftButton)) return false;
                move(mouse->pos());
            } else if (mouse->button() != Qt::LeftButton) return false;
            else if (e->type() == QEvent::MouseButtonRelease) finish(mouse->pos());
            else begin(mouse->pos());
            return true;
        }
        default: return false;
        }
    }
public:
    explicit EditorTouch(QPlainTextEdit *editor) : QObject(editor), pane(editor) {
        hold.setSingleShot(true);
        hold.setInterval(480);
        connect(&hold, &QTimer::timeout, this, &EditorTouch::selectWord);
        pane->viewport()->setAttribute(Qt::WA_AcceptTouchEvents);
        pane->viewport()->installEventFilter(this);
    }
};
}
