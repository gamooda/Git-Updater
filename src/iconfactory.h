#pragma once
#include <QColor>
#include <QIcon>
#include <QPixmap>

namespace IconFactory {
QPixmap pixmap(const QString& name, const QColor& color = QColor("#8b949e"), int size = 18, qreal scale = 1.0);
QIcon icon(const QString& name, const QColor& color = QColor("#8b949e"), int size = 18);
}
