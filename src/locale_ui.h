#pragma once
#include <QString>
#include <QLocale>
namespace locale_ui {
QString choose(QString saved, QLocale system=QLocale::system());
void initialize(const QString &language);
QString language();
}
const char *uiText(const char *source);
