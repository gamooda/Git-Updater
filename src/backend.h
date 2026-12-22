#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <functional>

namespace Backend {

using Progress = std::function<void(int, int, const QString&)>;

QString githubCliPath();
bool githubCliAvailable();
QString ensureGitHubCli();
bool githubAuthenticated(int timeoutMs = 4000, QString* diagnostic = nullptr);
QString githubToken();
bool githubLogout(const QString& username, QString* error = nullptr);
QJsonObject currentUser(const QString& token);
QJsonArray repositories(const QString& token);
QJsonArray repositoryTree(const QString& token, const QString& repository, const QString& branch);
QByteArray downloadFile(const QString& token, const QString& repository, const QString& branch, const QString& path);
QByteArray downloadAvatar(const QString& url);

bool isSafeRelativePath(const QString& path);
bool isPathInsideDirectory(const QString& root, const QString& path);
QMap<QString, QString> buildDownloadMapping(const QStringList& filePaths, const QSet<QString>& selectedFolders = {});
QVariantMap downloadFiles(const QString& token,
                          const QString& repository,
                          const QString& branch,
                          const QMap<QString, QString>& fileMap,
                          const QString& destination,
                          const QSet<QString>& allowedFilePaths,
                          Progress progress = {});

QMap<QString, QString> folderSnapshot(const QJsonArray& entries, const QString& folderPath);
QMap<QString, QString> localFolderSnapshot(const QString& folderPath);
QVariantMap compareLocalToRemote(const QMap<QString, QString>& remote, const QMap<QString, QString>& local);
QVariantMap compareSnapshots(const QMap<QString, QString>& previous, const QMap<QString, QString>& current);
QMap<QString, QString> trackedRemotePaths(const QString& folderPath, const QStringList& relativePaths);

QVariantMap checkLatestRelease(const QString& currentVersion);
QString downloadUpdate(const QString& assetUrl, const QString& expectedDigest, Progress progress = {});
bool launchUpdate(const QString& downloadedFile, QString* error = nullptr);

QString appVersion();
QString appRepository();
QString downloadsDefaultPath();

}
