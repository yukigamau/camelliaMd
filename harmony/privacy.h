#pragma once
#include "locale_ui.h"
#include <QFile>

namespace harmony {
inline bool chineseUI() { return locale_ui::language().startsWith("zh"); }

inline QString privacyTitle() {
    return chineseUI() ? QStringLiteral("隐私政策") : QStringLiteral("Privacy policy");
}

inline QString privacyText() {
    QFile file(chineseUI() ? ":/harmony/privacy-zh.txt" : ":/harmony/privacy-en.txt");
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(file.readAll());
}
}
