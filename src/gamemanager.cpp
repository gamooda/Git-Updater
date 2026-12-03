#include "gamemanager.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>
#endif

#include <stdexcept>
#include <algorithm>

namespace GameManager {
namespace {

const QStringList executableCandidates{
    QStringLiteral("gmod.exe"),
    QStringLiteral("gmod_win64.exe"),
    QStringLiteral("bin/win64/gmod.exe"),
    QStringLiteral("bin/gmod.exe"),
    QStringLiteral("hl2.exe"),
    QStringLiteral("bin/win64/hl2.exe"),
    QStringLiteral("bin/hl2.exe"),
    QStringLiteral("garrysmod/bin/win64/hl2.exe"),
    QStringLiteral("garrysmod/bin/hl2.exe")
};

QString normalizePath(const QString& value)
{
    return QDir::cleanPath(QFileInfo(value).absoluteFilePath());
}

}

Installation findInstallation(const QString& addonsFolder)
{
    QString raw = addonsFolder.trimmed();
    if (raw.startsWith(QLatin1Char('"')) && raw.endsWith(QLatin1Char('"')) && raw.size() >= 2)
        raw = raw.mid(1, raw.size() - 2);
    if (raw.isEmpty())
        throw std::runtime_error("Укажи путь к конечной папке addons: GarrysMod/garrysmod/addons.");

    const QFileInfo addonsInfo(raw);
    if (!addonsInfo.exists() || !addonsInfo.isDir())
        throw std::runtime_error("Выбранный путь не является папкой.");
    const QString addons = addonsInfo.canonicalFilePath();
    const QDir addonsDir(addons);
    if (addonsDir.dirName().compare(QStringLiteral("addons"), Qt::CaseInsensitive) != 0
        || QFileInfo(addonsDir.absolutePath()).dir().dirName().compare(QStringLiteral("garrysmod"), Qt::CaseInsensitive) != 0) {
        throw std::runtime_error("Выбери именно конечную папку addons: GarrysMod/garrysmod/addons. Не выбирай родительскую папку garrysmod.");
    }

    QDir rootDirectory(addons);
    if (!rootDirectory.cdUp() || !rootDirectory.cdUp())
        throw std::runtime_error("Не удалось определить корневую папку игры.");
    const QString gameRoot = rootDirectory.absolutePath();
    if (!QFileInfo(gameRoot).isDir())
        throw std::runtime_error("Корневая папка Garry's Mod не найдена.");

    for (const QString& candidate : executableCandidates) {
        const QString path = QDir(gameRoot).filePath(candidate);
        if (QFileInfo(path).isFile())
            return {gameRoot, addons, QFileInfo(path).canonicalFilePath(), findProcessNames(gameRoot)};
    }
    throw std::runtime_error("В установке не найден gmod.exe или совместимый hl2.exe.");
}

QStringList findMaps(const QString& addonsFolder)
{
    const Installation installation = findInstallation(addonsFolder);
    const QString mapsRoot = QDir(installation.root).filePath(QStringLiteral("garrysmod/maps"));
    if (!QFileInfo(mapsRoot).isDir())
        return {};

    QSet<QString> result;
    QDirIterator iterator(mapsRoot, {QStringLiteral("*.bsp")}, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (iterator.hasNext() && result.size() < 3000) {
        const QString path = iterator.next();
        const QString relative = QDir(mapsRoot).relativeFilePath(path);
        if (relative.isEmpty() || relative.startsWith(QStringLiteral("../")) || relative.startsWith(QLatin1Char('/')))
            continue;
        QString map = relative;
        map.chop(4);
        const QStringList parts = map.split(QLatin1Char('/'));
        bool safe = true;
        for (const QString& part : parts) {
            if (part.isEmpty() || part == QStringLiteral(".") || part == QStringLiteral("..")) {
                safe = false;
                break;
            }
        }
        if (safe)
            result.insert(map);
    }
    QStringList maps = result.values();
    std::sort(maps.begin(), maps.end(), [](const QString& a, const QString& b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    return maps;
}

QStringList findProcessNames(const QString& gameRoot)
{
    QSet<QString> seen;
    QStringList names;
    for (const QString& candidate : executableCandidates) {
        const QFileInfo info(QDir(gameRoot).filePath(candidate));
        if (!info.isFile())
            continue;
        const QString name = info.fileName();
        const QString key = name.toCaseFolded();
        if (!seen.contains(key)) {
            seen.insert(key);
            names.push_back(name);
        }
    }
    return names;
}

bool isProcessRunning(const QStringList& processNames)
{
    QSet<QString> wanted;
    for (const QString& name : processNames) {
        if (!name.trimmed().isEmpty())
            wanted.insert(name.trimmed().toCaseFolded());
    }
    if (wanted.isEmpty())
        return false;

#ifdef Q_OS_WIN
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return false;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(PROCESSENTRY32W);
    bool found = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            const QString name = QString::fromWCharArray(entry.szExeFile).toCaseFolded();
            if (wanted.contains(name)) {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
#else
    QProcess process;
    process.start(QStringLiteral("ps"), {QStringLiteral("-A"), QStringLiteral("-o"), QStringLiteral("comm=")});
    if (!process.waitForFinished(4000) || process.exitCode() != 0)
        return false;
    const QStringList lines = QString::fromUtf8(process.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const QString name = QFileInfo(line.trimmed()).fileName().toCaseFolded();
        if (wanted.contains(name))
            return true;
    }
    return false;
#endif
}

bool validateMapName(const QString& mapName)
{
    if (mapName.isEmpty())
        return true;
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*$"));
    if (!pattern.match(mapName).hasMatch())
        return false;
    const QStringList parts = mapName.split(QLatin1Char('/'));
    for (const QString& part : parts) {
        if (part.isEmpty() || part == QStringLiteral(".") || part == QStringLiteral(".."))
            return false;
    }
    return !mapName.contains(QLatin1Char('\\'));
}

bool validateResolution(const QString& resolution)
{
    if (resolution.trimmed().isEmpty())
        return true;
    static const QRegularExpression pattern(QStringLiteral("^(\\d{3,4})x(\\d{3,4})$"));
    const auto match = pattern.match(resolution.trimmed().toLower());
    if (!match.hasMatch())
        return false;
    bool widthOk = false;
    bool heightOk = false;
    const int width = match.captured(1).toInt(&widthOk);
    const int height = match.captured(2).toInt(&heightOk);
    return widthOk && heightOk && width >= 640 && width <= 7680 && height >= 480 && height <= 4320;
}

QStringList buildArguments(const QString& executable,
                           const QString& mapName,
                           const QString& displayMode,
                           const QString& resolution)
{
    if (displayMode != QStringLiteral("fullscreen") && displayMode != QStringLiteral("windowed"))
        throw std::runtime_error("Неизвестный режим окна.");
    if (!validateResolution(resolution))
        throw std::runtime_error("Разрешение должно быть в формате 1920x1080 и находиться в допустимых пределах.");
    if (!validateMapName(mapName))
        throw std::runtime_error("Некорректное имя карты. Используй латинские буквы, цифры, дефис, точку или подчёркивание.");

    QStringList arguments{QStringLiteral("-steam")};
    const QFileInfo executableInfo(executable);
    const QString name = executableInfo.fileName().toCaseFolded();
    const QString parent = executableInfo.dir().dirName().toCaseFolded();
    if (name == QStringLiteral("hl2.exe") || parent == QStringLiteral("bin") || parent == QStringLiteral("win64"))
        arguments << QStringLiteral("-game") << QStringLiteral("garrysmod");

    arguments << (displayMode == QStringLiteral("fullscreen") ? QStringLiteral("-fullscreen") : QStringLiteral("-windowed"));
    const QString normalizedResolution = resolution.trimmed().toLower();
    if (!normalizedResolution.isEmpty()) {
        const QStringList dimensions = normalizedResolution.split(QLatin1Char('x'));
        arguments << QStringLiteral("-w") << dimensions[0] << QStringLiteral("-h") << dimensions[1];
    }
    if (!mapName.trimmed().isEmpty())
        arguments << QStringLiteral("+map") << mapName.trimmed();
    return arguments;
}

QString steamLaunchUrl(const QStringList& arguments)
{
    const QString raw = arguments.join(QLatin1Char(' '));
    const QByteArray encoded = QUrl::toPercentEncoding(raw, "+-._/");
    return QStringLiteral("steam://run/4000//") + QString::fromLatin1(encoded);
}

QVariantMap prepareLaunch(const QString& addonsFolder,
                          const QString& mapName,
                          const QString& displayMode,
                          const QString& resolution)
{
    const Installation installation = findInstallation(addonsFolder);
    const QStringList arguments = buildArguments(installation.executable, mapName, displayMode, resolution);
    const bool gameRunning = isProcessRunning(installation.processNames);
    const bool steamRunning = gameRunning ? false : isProcessRunning({QStringLiteral("steam.exe")});
    return {
        {QStringLiteral("game_root"), installation.root},
        {QStringLiteral("addons"), installation.addons},
        {QStringLiteral("executable"), installation.executable},
        {QStringLiteral("process_names"), installation.processNames},
        {QStringLiteral("arguments"), arguments},
        {QStringLiteral("launch_url"), steamLaunchUrl(arguments)},
        {QStringLiteral("game_running"), gameRunning},
        {QStringLiteral("steam_running"), steamRunning}
    };
}

}
