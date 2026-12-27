#pragma once
#include <QRectF>
#include <QString>
class QWidget;
bool chooseCrop(QWidget *owner, const QString &file, QRectF &selection);
