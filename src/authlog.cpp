#include "authlog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {

QMutex& logMutex()
{
    static QMutex mutex;
    return mutex;
}

QString& activeLogPath()
{
    static QString path;
    return path;
}

QString preferredLogPath()
{
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("Git-Updater-auth.log"));
}

QString fallbackLogPath()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return QDir(directory).filePath(QStringLiteral("Git-Updater-auth.log"));
}

void rotateLog(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists() || info.size() < 5 * 1024 * 1024)
        return;
    const QString backup = path + QStringLiteral(".1");
    QFile::remove(backup);
    QFile::rename(path, backup);
}

}

namespace AuthLog {

QString filePath()
{
    QMutexLocker locker(&logMutex());
    return activeLogPath().isEmpty() ? preferredLogPath() : activeLogPath();
}

QString redact(QString value)
{
    value.remove(QRegularExpression(QStringLiteral("\\x1B\\[[0-?]*[ -/]*[@-~]")));
    value.replace(QRegularExpression(QStringLiteral("\\b[A-Z0-9]{4}-[A-Z0-9]{4}\\b"), QRegularExpression::CaseInsensitiveOption),
                  QStringLiteral("[DEVICE_CODE_REDACTED]"));
    value.replace(QRegularExpression(QStringLiteral("\\b(?:gh[pousr]_[A-Za-z0-9_]{20,}|github_pat_[A-Za-z0-9_]{20,})\\b")),
                  QStringLiteral("[TOKEN_REDACTED]"));
    value.replace(QRegularExpression(QStringLiteral("(?i)(Authorization\\s*[:=]\\s*(?:Bearer\\s+)?)[^\\s,;]+")),
                  QStringLiteral("\\1[TOKEN_REDACTED]"));
    value.replace(QRegularExpression(QStringLiteral("(?i)((?:access_token|refresh_token|oauth_token|token)\\s*[:=]\\s*[\\\"']?)[^\\\"'\\s,}]+")),
                  QStringLiteral("\\1[TOKEN_REDACTED]"));
    return value;
}

void write(const QString& message)
{
    QMutexLocker locker(&logMutex());

    QString path = preferredLogPath();
    rotateLog(path);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        path = fallbackLogPath();
        QDir().mkpath(QFileInfo(path).absolutePath());
        rotateLog(path);
        file.setFileName(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
            return;
    }

    const QString timestamp = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    if (activeLogPath() != path) {
        activeLogPath() = path;
        file.write(QStringLiteral("[%1] LOG_FILE=%2\n").arg(timestamp, path).toUtf8());
    }

    QString safeMessage = redact(message);
    safeMessage.replace(QStringLiteral("\\r\\n"), QStringLiteral("\\n"));
    file.write(QStringLiteral("[%1] %2\n").arg(timestamp, safeMessage).toUtf8());
    file.flush();
}

}
