#pragma once

#include <QString>

namespace AuthLog {

QString filePath();
QString redact(QString value);
void write(const QString& message);

}
