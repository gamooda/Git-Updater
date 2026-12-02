#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>

namespace GameManager {

struct Installation {
    QString root;
    QString addons;
    QString executable;
    QStringList processNames;
};

Installation findInstallation(const QString& addonsFolder);
QStringList findMaps(const QString& addonsFolder);
QStringList findProcessNames(const QString& gameRoot);
bool isProcessRunning(const QStringList& processNames);
QStringList buildArguments(const QString& executable,
                           const QString& mapName,
                           const QString& displayMode,
                           const QString& resolution);
QString steamLaunchUrl(const QStringList& arguments);
QVariantMap prepareLaunch(const QString& addonsFolder,
                          const QString& mapName,
                          const QString& displayMode,
                          const QString& resolution);
bool validateMapName(const QString& mapName);
bool validateResolution(const QString& resolution);

}
