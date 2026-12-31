#pragma once
#include <QImage>
#include <QString>
#include <QFutureWatcher>
#include <QPromise>
#include <QThreadPool>
namespace harmony {
// The job owns its input. Destroying the editor disconnects the result handler.
template<typename Task, typename Callback>
void async(QObject *owner, Task task, Callback done)
{
    using T = decltype(task());
    auto watcher = new QFutureWatcher<T>(owner);
    QObject::connect(watcher, &QFutureWatcher<T>::finished, owner, [watcher, done] {
        watcher->deleteLater();
        done(watcher->result());
    });
    QPromise<T> promise;
    watcher->setFuture(promise.future());
    QThreadPool::globalInstance()->start([p = std::move(promise), task]() mutable {
        p.start();
        try { p.addResult(task()); } catch (...) { p.addResult(T{}); }
        p.finish();
    });
}
#ifdef CAM_OHOS
QByteArray previewScript(QByteArray input);
#endif
QImage render(const QString &source, bool diagram, bool light, QByteArray *svg = nullptr);
QByteArray renderBytes(const QString &source, bool diagram, bool light, bool svg);
}

