#pragma once
#include <QRectF>
#include <QString>
class QWidget;
class QSlider;
bool chooseCrop(QWidget *owner, const QString &file, QRectF &selection, QSlider *scale);
