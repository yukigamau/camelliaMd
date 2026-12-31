#pragma once
#include <QFileDialog>
#ifdef CAM_OHOS
#include <filemanagement/file_uri/oh_file_uri.h>
#endif

namespace harmony {
inline QString localPath(const QUrl &url)
{
    if (!url.isLocalFile())
        return {};
#ifdef CAM_OHOS
    if (!url.host().isEmpty()) {
        auto bytes = url.toEncoded();
        char *path = nullptr;
        if (OH_FileUri_GetPathFromUri(bytes.constData(), bytes.size(), &path) != 0)
            return {};
        QString result = QString::fromUtf8(path);
        free(path);
        return result;
    }
#endif
    return url.toLocalFile();
}

inline QString getSaveFileName(QWidget *parent, const QString &title, const QString &name,
                               const QString &filter, QString *selected = nullptr)
{
    return localPath(QFileDialog::getSaveFileUrl(parent, title, QUrl::fromLocalFile(name), filter, selected));
}

inline QString getOpenFileName(QWidget *parent, const QString &title, const QString &name,
                               const QString &filter, QString *selected = nullptr)
{
    return localPath(QFileDialog::getOpenFileUrl(parent, title, QUrl::fromLocalFile(name), filter, selected));
}

inline QString getExistingDirectory(QWidget *parent, const QString &title, const QString &dir)
{
    return localPath(QFileDialog::getExistingDirectoryUrl(parent, title, QUrl::fromLocalFile(dir)));
}
}
