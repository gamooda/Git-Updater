#include "backend.h"
#include "authlog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QDateTime>
#include <QElapsedTimer>
#include <QRegularExpression>

#include <stdexcept>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifndef APP_VERSION
#define APP_VERSION "0.4.9"
#endif

#ifndef APP_REPOSITORY
#define APP_REPOSITORY "gamooda/Git-Updater"
#endif

namespace Backend {
namespace {

QString apiRoot()
{
    return QStringLiteral("https://api.github.com");
}

QString userAgent()
{
    return QStringLiteral("Git-Updater/") + appVersion();
}

QByteArray networkRequest(const QUrl& url,
                          const QString& token = {},
                          const QByteArray& accept = "application/vnd.github+json",
                          int timeoutMs = 45000,
                          const Progress& progress = {})
{
    QNetworkAccessManager manager;
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", userAgent().toUtf8());
    request.setRawHeader("Accept", accept);
    request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    if (!token.isEmpty())
        request.setRawHeader("Authorization", QByteArray("Bearer ") + token.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(timeoutMs);

    QElapsedTimer elapsed;
    elapsed.start();
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    bool timedOut = false;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeout, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        reply->abort();
        loop.quit();
    });
    timeout.start(timeoutMs + 500);
    loop.exec();
    timeout.stop();

    const QByteArray data = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError networkError = reply->error();
    const QString networkMessage = reply->errorString();
    const QString finalHost = reply->url().host();
    reply->deleteLater();
    AuthLog::write(QStringLiteral("Network request completed: host=%1 | path=%2 | finalHost=%3 | httpStatus=%4 | networkError=%5 | error=%6 | elapsedMs=%7 | bytes=%8 | timedOut=%9 | timeoutMs=%10")
                       .arg(url.host(), url.path(), finalHost)
                       .arg(status)
                       .arg(static_cast<int>(networkError))
                       .arg(networkMessage)
                       .arg(elapsed.elapsed())
                       .arg(data.size())
                       .arg(timedOut)
                       .arg(timeoutMs));

    const QString requestPath = url.path();
    if (url.host().compare(QStringLiteral("api.github.com"), Qt::CaseInsensitive) == 0
        && (requestPath == QStringLiteral("/user") || requestPath.startsWith(QStringLiteral("/user/repos")))) {
        QString apiMessage;
        const QJsonDocument responseDocument = QJsonDocument::fromJson(data);
        if (responseDocument.isObject())
            apiMessage = responseDocument.object().value(QStringLiteral("message")).toString();
        AuthLog::write(QStringLiteral("GitHub API response: GET %1 | httpStatus=%2 | networkError=%3 | networkMessage=%4 | bytes=%5 | apiMessage=%6")
                           .arg(requestPath)
                           .arg(status)
                           .arg(static_cast<int>(networkError))
                           .arg(networkMessage)
                           .arg(data.size())
                           .arg(apiMessage.isEmpty() ? QStringLiteral("[none]") : apiMessage));
    }

    if (status == 401)
        throw std::runtime_error("GitHub отклонил авторизацию. Переподключи аккаунт.");
    if (status == 403) {
        QString detail = QString::fromUtf8(data);
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error == QJsonParseError::NoError && document.isObject())
            detail = document.object().value("message").toString(detail);
        throw std::runtime_error(QString("GitHub ограничил запрос или не выдал нужные права: %1").arg(detail).toStdString());
    }
    if (status == 404)
        throw std::runtime_error("Репозиторий, ветка или файл не найдены либо нет доступа.");
    if (status >= 400)
        throw std::runtime_error(QString("Ошибка GitHub API (%1): %2").arg(status).arg(QString::fromUtf8(data)).toStdString());
    if (networkError != QNetworkReply::NoError) {
        const QString detail = timedOut
            ? QStringLiteral("Истекло время ожидания запроса (%1 мс).").arg(timeoutMs)
            : networkMessage;
        throw std::runtime_error(QString("Не удалось подключиться к GitHub: %1").arg(detail).toStdString());
    }
    if (status == 0 && data.isEmpty())
        throw std::runtime_error("Сервер не вернул ответ. Проверь подключение к интернету.");

    Q_UNUSED(progress)
    return data;
}

QJsonDocument jsonRequest(const QUrl& url,
                          const QString& token = {},
                          const QByteArray& accept = "application/vnd.github+json",
                          int timeoutMs = 45000)
{
    const QByteArray bytes = networkRequest(url, token, accept, timeoutMs);
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError)
        throw std::runtime_error(QString("GitHub вернул некорректный JSON: %1").arg(error.errorString()).toStdString());
    return document;
}

QString encodedPath(const QString& path)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(path, "/"));
}

QString runCli(const QStringList& arguments, int timeoutMs = 15000, const QByteArray& input = {})
{
    const QString executable = githubCliPath();
    if (executable.isEmpty())
        throw std::runtime_error("GitHub CLI не найден. Используй готовую сборку Git-Updater или установи GitHub CLI.");

    QProcess process;
    process.setProgram(executable);
    process.setArguments(arguments);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();
    if (!process.waitForStarted(5000))
        throw std::runtime_error(QString("Не удалось запустить GitHub CLI: %1").arg(process.errorString()).toStdString());
    if (!input.isEmpty()) {
        process.write(input);
        process.closeWriteChannel();
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1500);
        throw std::runtime_error("GitHub CLI не ответил за отведённое время.");
    }
    const QByteArray standardOutput = process.readAllStandardOutput();
    const QByteArray standardError = process.readAllStandardError();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        QString message = QString::fromUtf8(standardError).trimmed();
        if (message.isEmpty())
            message = QString::fromUtf8(standardOutput).trimmed();
        if (message.isEmpty())
            message = "Команда GitHub CLI завершилась с ошибкой.";
        throw std::runtime_error(message.toStdString());
    }
    return QString::fromUtf8(standardOutput).trimmed();
}

QString normalizedFilesystemPath(const QString& path)
{
    if (path.isEmpty())
        return {};
    return QDir::fromNativeSeparators(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
}

bool pathInside(const QString& root, const QString& path)
{
    const QString normalizedRoot = normalizedFilesystemPath(root);
    const QString normalizedPath = normalizedFilesystemPath(path);
    if (normalizedRoot.isEmpty() || normalizedPath.isEmpty())
        return false;
    if (normalizedPath.compare(normalizedRoot,
#ifdef Q_OS_WIN
                               Qt::CaseInsensitive
#else
                               Qt::CaseSensitive
#endif
                               ) == 0)
        return true;

    const QString prefix = normalizedRoot.endsWith(QLatin1Char('/'))
        ? normalizedRoot
        : normalizedRoot + QLatin1Char('/');
#ifdef Q_OS_WIN
    return normalizedPath.startsWith(prefix, Qt::CaseInsensitive);
#else
    return normalizedPath.startsWith(prefix, Qt::CaseSensitive);
#endif
}

QStringList sortedKeys(const QMap<QString, QString>& map)
{
    QStringList keys = map.keys();
    std::sort(keys.begin(), keys.end());
    return keys;
}

QVariantList stringListVariant(const QStringList& values)
{
    QVariantList result;
    result.reserve(values.size());
    for (const QString& value : values)
        result.push_back(value);
    return result;
}

QMap<QString, QString> snapshotFromVariant(const QVariant& value)
{
    QMap<QString, QString> result;
    const QVariantMap map = value.toMap();
    for (auto it = map.cbegin(); it != map.cend(); ++it)
        result.insert(it.key(), it.value().toString());
    return result;
}

QString versionKey(const QString& version)
{
    static const QRegularExpression digits(QStringLiteral("\\d+"));
    QRegularExpressionMatchIterator iterator = digits.globalMatch(version);
    QStringList values;
    while (iterator.hasNext() && values.size() < 4)
        values.push_back(iterator.next().captured(0));
    while (values.size() < 4)
        values.push_back(QStringLiteral("0"));
    return values.join(QLatin1Char('.'));
}

bool versionGreater(const QString& left, const QString& right)
{
    const QStringList a = versionKey(left).split(QLatin1Char('.'));
    const QStringList b = versionKey(right).split(QLatin1Char('.'));
    for (qsizetype i = 0; i < qMin(a.size(), b.size()); ++i) {
        const qulonglong av = a[i].toULongLong();
        const qulonglong bv = b[i].toULongLong();
        if (av != bv)
            return av > bv;
    }
    return false;
}

QString safeReleaseUrl(const QString& url)
{
    const QUrl parsed(url);
    if (parsed.scheme() != QStringLiteral("https") || parsed.host().compare(QStringLiteral("github.com"), Qt::CaseInsensitive) != 0)
        throw std::runtime_error("Недопустимый адрес файла обновления.");
    return url;
}

QByteArray downloadReleaseAsset(const QString& url, const QByteArray& accept, qint64 maxBytes)
{
    const QString safeUrl = safeReleaseUrl(url);
    const auto downloadWithQt = [&]() {
        const QByteArray bytes = networkRequest(QUrl(safeUrl), {}, accept, 120000);
        if (bytes.isEmpty() || bytes.size() > maxBytes)
            throw std::runtime_error("Qt Network вернул файл недопустимого размера.");
        return bytes;
    };
    QString curl = QStandardPaths::findExecutable(QStringLiteral("curl.exe"));
    if (curl.isEmpty())
        curl = QStandardPaths::findExecutable(QStringLiteral("curl"));

    if (curl.isEmpty()) {
        AuthLog::write(QStringLiteral("Release asset download: curl.exe not found; using Qt Network fallback."));
        return downloadWithQt();
    }

    QTemporaryFile output(QDir::tempPath() + QStringLiteral("/Git-Updater-release-XXXXXX.tmp"));
    output.setAutoRemove(false);
    if (!output.open())
        throw std::runtime_error("Не удалось создать временный файл для загрузки GitHub CLI.");
    const QString outputPath = output.fileName();
    output.close();
    QFile::remove(outputPath);

    const QStringList arguments{
        QStringLiteral("--location"),
        QStringLiteral("--fail"),
        QStringLiteral("--silent"),
        QStringLiteral("--show-error"),
        QStringLiteral("--retry"), QStringLiteral("1"),
        QStringLiteral("--retry-delay"), QStringLiteral("1"),
        QStringLiteral("--connect-timeout"), QStringLiteral("20"),
        QStringLiteral("--max-time"), QStringLiteral("90"),
        QStringLiteral("--proto"), QStringLiteral("=https"),
        QStringLiteral("--user-agent"), userAgent(),
        QStringLiteral("--header"), QStringLiteral("Accept: ") + QString::fromLatin1(accept),
        QStringLiteral("--output"), outputPath,
        safeUrl
    };

    AuthLog::write(QStringLiteral("Release asset download: curl first | executable=%1 | host=%2 | path=%3 | maxBytes=%4 | maxTimeSeconds=90")
                       .arg(curl, QUrl(safeUrl).host(), QUrl(safeUrl).path())
                       .arg(maxBytes));

    QElapsedTimer elapsed;
    elapsed.start();
    QProcess process;
    process.setProgram(curl);
    process.setArguments(arguments);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();

    if (!process.waitForStarted(10000)) {
        QFile::remove(outputPath);
        const QString error = process.errorString();
        AuthLog::write(QStringLiteral("Release asset curl failed to start: %1").arg(error));
        throw std::runtime_error(QString("Не удалось запустить curl.exe: %1").arg(error).toStdString());
    }

    while (process.state() != QProcess::NotRunning)
        process.waitForFinished(250);

    const QByteArray standardError = process.readAllStandardError();
    const QByteArray standardOutput = process.readAllStandardOutput();
    const int exitCode = process.exitCode();
    const bool normalExit = process.exitStatus() == QProcess::NormalExit;
    const QFileInfo outputInfo(outputPath);
    const qint64 outputSize = outputInfo.exists() ? outputInfo.size() : 0;

    AuthLog::write(QStringLiteral("Release asset curl finished: exitCode=%1 | normalExit=%2 | elapsedMs=%3 | outputBytes=%4 | stderr=%5 | stdout=%6")
                       .arg(exitCode)
                       .arg(normalExit)
                       .arg(elapsed.elapsed())
                       .arg(outputSize)
                       .arg(QString::fromUtf8(standardError).trimmed())
                       .arg(QString::fromUtf8(standardOutput).trimmed()));

    if (!normalExit || exitCode != 0 || !outputInfo.exists() || outputSize <= 0 || outputSize > maxBytes) {
        QFile::remove(outputPath);
        const QString curlError = QString::fromUtf8(standardError).trimmed();
        AuthLog::write(QStringLiteral("Release asset curl failed; retrying same HTTPS URL through Qt Network."));
        try {
            const QByteArray bytes = downloadWithQt();
            AuthLog::write(QStringLiteral("Release asset Qt fallback succeeded; sizeBytes=%1.").arg(bytes.size()));
            return bytes;
        } catch (const std::exception& qtException) {
            const QString detail = QStringLiteral("curl: %1 (код %2, размер %3 байт); Qt Network: %4")
                .arg(curlError.isEmpty() ? QStringLiteral("нет подробностей от curl") : curlError)
                .arg(exitCode)
                .arg(outputSize)
                .arg(QString::fromUtf8(qtException.what()));
            AuthLog::write(QStringLiteral("Release asset download failed through both transports: %1").arg(detail));
            throw std::runtime_error(QString("Не удалось скачать официальный файл GitHub CLI. %1").arg(detail).toStdString());
        }
    }

    QFile downloaded(outputPath);
    if (!downloaded.open(QIODevice::ReadOnly)) {
        QFile::remove(outputPath);
        throw std::runtime_error("Не удалось открыть скачанный файл GitHub CLI.");
    }
    const QByteArray bytes = downloaded.readAll();
    downloaded.close();
    QFile::remove(outputPath);

    if (bytes.isEmpty() || bytes.size() > maxBytes)
        throw std::runtime_error("Скачанный файл GitHub CLI имеет недопустимый размер.");

    return bytes;
}

}

bool isPathInsideDirectory(const QString& root, const QString& path)
{
    return pathInside(root, path);
}

QString appVersion()
{
    return QStringLiteral(APP_VERSION);
}

QString appRepository()
{
    return QStringLiteral(APP_REPOSITORY);
}

QString downloadsDefaultPath()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (path.isEmpty())
        path = QDir::homePath() + QStringLiteral("/Downloads");
    QDir().mkpath(path);
    return QDir(path).absolutePath();
}

QString githubCliPath()
{
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString base = QCoreApplication::applicationDirPath();
    const QStringList candidates{
        QDir(appData).filePath(QStringLiteral("vendor/gh/gh.exe")),
        QDir(base).filePath(QStringLiteral("vendor/gh/gh.exe")),
        QDir(base).filePath(QStringLiteral("gh.exe")),
        QDir(QDir::currentPath()).filePath(QStringLiteral("vendor/gh/gh.exe")),
        QDir(QDir::currentPath()).filePath(QStringLiteral("gh.exe"))
    };
    for (const QString& candidate : candidates) {
        if (QFileInfo(candidate).isFile())
            return QFileInfo(candidate).absoluteFilePath();
    }
    return QStandardPaths::findExecutable(QStringLiteral("gh"));
}

bool githubCliAvailable()
{
    return !githubCliPath().isEmpty();
}

QString ensureGitHubCli()
{
    AuthLog::write(QStringLiteral("ensureGitHubCli: checking cached GitHub CLI."));
    const bool forceDownload = qEnvironmentVariableIsSet("GIT_UPDATER_FORCE_CLI_INSTALL");
    const QString existing = forceDownload ? QString() : githubCliPath();
    if (!existing.isEmpty()) {
        AuthLog::write(QStringLiteral("ensureGitHubCli: cached CLI found at %1.").arg(existing));
        return existing;
    }
    AuthLog::write(QStringLiteral("ensureGitHubCli: no cached CLI found; requesting latest official release metadata."));

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString cliDirectory = QDir(appData).filePath(QStringLiteral("vendor/gh"));
    const QString target = QDir(cliDirectory).filePath(QStringLiteral("gh.exe"));
    if (!QDir().mkpath(cliDirectory))
        throw std::runtime_error("Не удалось создать папку для GitHub CLI.");

    const QJsonObject release = jsonRequest(QUrl(QStringLiteral("https://api.github.com/repos/cli/cli/releases/latest"))).object();
    const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
    QJsonObject archiveAsset;
    QJsonObject checksumAsset;
    for (const QJsonValue& value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        if (name.endsWith(QStringLiteral("_windows_amd64.zip"), Qt::CaseInsensitive))
            archiveAsset = asset;
        else if (name.endsWith(QStringLiteral("_checksums.txt"), Qt::CaseInsensitive))
            checksumAsset = asset;
    }
    const QString archiveName = archiveAsset.value(QStringLiteral("name")).toString();
    const QString archiveUrl = archiveAsset.value(QStringLiteral("browser_download_url")).toString();
    AuthLog::write(QStringLiteral("ensureGitHubCli: releaseTag=%1 | archive=%2 | checksumAssetFound=%3")
                       .arg(release.value(QStringLiteral("tag_name")).toString(),
                            archiveName,
                            !checksumAsset.isEmpty() ? QStringLiteral("true") : QStringLiteral("false")));
    const QString checksumUrl = checksumAsset.value(QStringLiteral("browser_download_url")).toString();
    const qint64 archiveSize = archiveAsset.value(QStringLiteral("size")).toVariant().toLongLong();
    if (archiveName.isEmpty() || archiveUrl.isEmpty() || checksumUrl.isEmpty()
        || archiveSize <= 0 || archiveSize > 60 * 1024 * 1024)
        throw std::runtime_error("Не удалось найти официальный архив GitHub CLI для Windows x64.");

    AuthLog::write(QStringLiteral("ensureGitHubCli: downloading official checksum list through curl.exe with Qt Network fallback."));
    const QByteArray checksumData = downloadReleaseAsset(checksumUrl, "text/plain", 2 * 1024 * 1024);
    AuthLog::write(QStringLiteral("ensureGitHubCli: checksum list downloaded; sizeBytes=%1.")
                       .arg(checksumData.size()));
    QString expectedHash;
    const QRegularExpression hashPattern(QStringLiteral("^([0-9a-fA-F]{64})\\s+\\*?") + QRegularExpression::escape(archiveName) + QStringLiteral("\\s*$"),
                                         QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    const QRegularExpressionMatch hashMatch = hashPattern.match(QString::fromUtf8(checksumData));
    if (hashMatch.hasMatch())
        expectedHash = hashMatch.captured(1);
    if (expectedHash.isEmpty())
        throw std::runtime_error("Официальный файл контрольных сумм GitHub CLI не содержит запись для Windows x64.");

    AuthLog::write(QStringLiteral("ensureGitHubCli: downloading official Windows x64 archive through curl.exe with Qt Network fallback."));
    const QByteArray archive = downloadReleaseAsset(archiveUrl, "application/octet-stream", 60 * 1024 * 1024);
    AuthLog::write(QStringLiteral("ensureGitHubCli: archive downloaded; sizeBytes=%1.").arg(archive.size()));
    if (archive.size() < 4 || archive.size() > 60 * 1024 * 1024 || !archive.startsWith("PK"))
        throw std::runtime_error("Скачанный архив GitHub CLI повреждён.");

    const QByteArray actualHash = QCryptographicHash::hash(archive, QCryptographicHash::Sha256).toHex();
    if (actualHash.compare(expectedHash.toLatin1(), Qt::CaseInsensitive) != 0)
        throw std::runtime_error("Контрольная сумма GitHub CLI не совпадает. Файл отклонён.");
    AuthLog::write(QStringLiteral("ensureGitHubCli: SHA-256 verified successfully."));

    QTemporaryDir extraction(QDir(cliDirectory).filePath(QStringLiteral("extract-XXXXXX")));
    if (!extraction.isValid())
        throw std::runtime_error("Не удалось создать временную папку для распаковки GitHub CLI.");

    const QString archiveFilePath = [&]() {
        QTemporaryFile archiveFile(QDir::tempPath() + QStringLiteral("/Git-Updater-gh-XXXXXX.zip"));
        if (!archiveFile.open() || archiveFile.write(archive) != archive.size() || !archiveFile.flush())
            throw std::runtime_error("Не удалось сохранить архив GitHub CLI.");
        const QString path = archiveFile.fileName();
        archiveFile.setAutoRemove(false);
        archiveFile.close();
        return path;
    }();

    QString powershell = QStandardPaths::findExecutable(QStringLiteral("powershell.exe"));
    if (powershell.isEmpty()) {
        const QString candidate = QDir(qEnvironmentVariable("WINDIR"))
            .filePath(QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"));
        if (QFileInfo(candidate).isFile())
            powershell = candidate;
    }
    if (powershell.isEmpty()) {
        QFile::remove(archiveFilePath);
        throw std::runtime_error("Windows PowerShell не найден. Не удалось распаковать GitHub CLI.");
    }

    auto quotePowerShell = [](QString value) {
        value.replace(QLatin1Char(39), QStringLiteral("''"));
        return QLatin1Char(39) + value + QLatin1Char(39);
    };
    const QString extractionPath = QDir::toNativeSeparators(extraction.path());
    const QString nativeArchivePath = QDir::toNativeSeparators(archiveFilePath);
    const QString command = QStringLiteral(
        "$ErrorActionPreference = 'Stop'; "
        "Add-Type -AssemblyName System.IO.Compression.FileSystem; "
        "$attempt = 0; "
        "while ($true) { "
        "  try { [System.IO.Compression.ZipFile]::ExtractToDirectory(%1, %2); break } "
        "  catch { "
        "    $message = $_.Exception.ToString(); "
        "    if ($attempt -ge 7 -or $message -notmatch 'being used by another process|used by another process') { throw }; "
        "    $attempt++; Start-Sleep -Milliseconds 500 "
        "  } "
        "}; "
        "$gh = Join-Path %2 'bin\\gh.exe'; "
        "if (-not (Test-Path -LiteralPath $gh -PathType Leaf)) { "
        "  $candidate = Get-ChildItem -LiteralPath %2 -Filter 'gh.exe' -File -Recurse | Select-Object -First 1; "
        "  if ($candidate) { $gh = $candidate.FullName } "
        "}; "
        "if (-not (Test-Path -LiteralPath $gh -PathType Leaf)) { "
        "  $files = @(Get-ChildItem -LiteralPath %2 -Recurse -File | ForEach-Object { $_.FullName }); "
        "  throw ('gh.exe missing after extraction. Files: ' + ($files -join '; ')) "
        "}; "
        "Write-Output ('GIT_UPDATER_GH=' + $gh)"
    ).arg(quotePowerShell(nativeArchivePath), quotePowerShell(extractionPath));
    AuthLog::write(QStringLiteral("ensureGitHubCli: extracting archive with PowerShell=%1 | destination=%2.")
                       .arg(powershell, extractionPath));
    QProcess process;
    process.setProgram(powershell);
    process.setArguments({QStringLiteral("-NoLogo"), QStringLiteral("-NoProfile"),
                          QStringLiteral("-NonInteractive"), QStringLiteral("-ExecutionPolicy"),
                          QStringLiteral("Bypass"), QStringLiteral("-Command"), command});
    process.start();
    if (!process.waitForStarted(10000)) {
        const QString error = process.errorString();
        QFile::remove(archiveFilePath);
        throw std::runtime_error(QString("Не удалось запустить PowerShell: %1").arg(error).toStdString());
    }
    if (!process.waitForFinished(120000)) {
        process.kill();
        process.waitForFinished(2000);
        QFile::remove(archiveFilePath);
        throw std::runtime_error("Распаковка GitHub CLI заняла слишком много времени.");
    }
    const QString extractionStdout = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    const QString extractionStderr = QString::fromUtf8(process.readAllStandardError()).trimmed();
    QFile::remove(archiveFilePath);
    AuthLog::write(QStringLiteral("ensureGitHubCli: PowerShell extraction finished; exitCode=%1 | normalExit=%2 | stdout=%3 | stderr=%4")
                       .arg(process.exitCode())
                       .arg(process.exitStatus() == QProcess::NormalExit)
                       .arg(extractionStdout.isEmpty() ? QStringLiteral("[empty]") : extractionStdout)
                       .arg(extractionStderr.isEmpty() ? QStringLiteral("[empty]") : extractionStderr));
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        QString detail = extractionStderr;
        if (detail.isEmpty())
            detail = extractionStdout;
        if (detail.isEmpty())
            detail = process.errorString();
        throw std::runtime_error(QString("Не удалось распаковать GitHub CLI: %1").arg(detail).toStdString());
    }

    QString extractedExecutable;
    QString extractedLicense;
    const QString expectedExecutable = QDir(extraction.path()).filePath(QStringLiteral("bin/gh.exe"));
    const QString rootExecutable = QDir(extraction.path()).filePath(QStringLiteral("gh.exe"));
    if (QFileInfo(expectedExecutable).isFile())
        extractedExecutable = expectedExecutable;
    else if (QFileInfo(rootExecutable).isFile())
        extractedExecutable = rootExecutable;

    QStringList extractedFiles;
    QDirIterator iterator(extraction.path(), QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString path = iterator.next();
        const QString name = QFileInfo(path).fileName();
        extractedFiles.push_back(QDir::toNativeSeparators(path));
        if (extractedExecutable.isEmpty() && name.compare(QStringLiteral("gh.exe"), Qt::CaseInsensitive) == 0)
            extractedExecutable = path;
        else if (name.compare(QStringLiteral("LICENSE"), Qt::CaseInsensitive) == 0)
            extractedLicense = path;
    }
    AuthLog::write(QStringLiteral("ensureGitHubCli: extracted files=%1 | ghPath=%2")
                       .arg(extractedFiles.join(QStringLiteral("; ")),
                            extractedExecutable.isEmpty() ? QStringLiteral("[not found]") : extractedExecutable));
    if (extractedExecutable.isEmpty())
        throw std::runtime_error(QString("После распаковки GitHub CLI файл gh.exe не найден. Папка: %1 | PowerShell: %2")
                                     .arg(extractionPath, extractionStdout).toStdString());

    QFile executableCheck(extractedExecutable);
    if (!executableCheck.open(QIODevice::ReadOnly) || executableCheck.read(2) != QByteArray("MZ")) {
        executableCheck.close();
        throw std::runtime_error("Распакованный gh.exe повреждён или не является исполняемым файлом Windows.");
    }
    executableCheck.close();

    QFile::remove(target);
    if (!QFile::copy(extractedExecutable, target))
        throw std::runtime_error("Не удалось установить GitHub CLI в папку данных пользователя.");
    AuthLog::write(QStringLiteral("ensureGitHubCli: installed gh.exe at %1.").arg(target));
    if (!extractedLicense.isEmpty()) {
        const QString licenseTarget = QDir(cliDirectory).filePath(QStringLiteral("LICENSE-GITHUB-CLI.txt"));
        QFile::remove(licenseTarget);
        QFile::copy(extractedLicense, licenseTarget);
    }
    return QFileInfo(target).absoluteFilePath();
}

bool githubAuthenticated(int timeoutMs, QString* diagnostic)
{
    if (!githubCliAvailable()) {
        if (diagnostic)
            *diagnostic = QStringLiteral("GitHub CLI executable was not found.");
        return false;
    }
    try {
        runCli({QStringLiteral("auth"), QStringLiteral("status"), QStringLiteral("--hostname"), QStringLiteral("github.com")}, timeoutMs);
        if (diagnostic)
            *diagnostic = QStringLiteral("gh auth status returned exit code 0.");
        return true;
    } catch (const std::exception& exception) {
        const QString detail = QString::fromUtf8(exception.what());
        if (diagnostic)
            *diagnostic = detail;
        return false;
    }
}

QString githubToken()
{
    AuthLog::write(QStringLiteral("GitHub CLI: requesting auth token; token content will not be logged."));
    const QString token = runCli({QStringLiteral("auth"), QStringLiteral("token"), QStringLiteral("--hostname"), QStringLiteral("github.com")}, 15000);
    AuthLog::write(QStringLiteral("GitHub CLI: auth token command completed; tokenPresent=%1 | tokenLength=%2.")
                       .arg(!token.isEmpty())
                       .arg(token.size()));
    return token;
}

bool githubLogout(const QString& username, QString* error)
{
    QStringList arguments{QStringLiteral("auth"), QStringLiteral("logout"), QStringLiteral("--hostname"), QStringLiteral("github.com")};
    if (!username.isEmpty())
        arguments << QStringLiteral("--user") << username;
    try {
        runCli(arguments, 30000, QByteArray("y\n"));
        return true;
    } catch (const std::exception& exception) {
        if (error)
            *error = QString::fromUtf8(exception.what());
        return false;
    }
}

QJsonObject currentUser(const QString& token)
{
    AuthLog::write(QStringLiteral("GitHub API: requesting authenticated user profile."));
    const QJsonObject user = jsonRequest(QUrl(apiRoot() + QStringLiteral("/user")), token).object();
    AuthLog::write(QStringLiteral("GitHub API: user profile parsed; login=%1 | id=%2.")
                       .arg(user.value(QStringLiteral("login")).toString(),
                            user.value(QStringLiteral("id")).toVariant().toString()));
    return user;
}

QJsonArray repositories(const QString& token)
{
    AuthLog::write(QStringLiteral("GitHub API: requesting repositories visible to authenticated user."));
    QJsonArray result;
    int page = 1;
    while (true) {
        QUrl url(apiRoot() + QStringLiteral("/user/repos"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("per_page"), QStringLiteral("100"));
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        query.addQueryItem(QStringLiteral("sort"), QStringLiteral("updated"));
        query.addQueryItem(QStringLiteral("direction"), QStringLiteral("desc"));
        query.addQueryItem(QStringLiteral("affiliation"), QStringLiteral("owner,collaborator,organization_member"));
        url.setQuery(query);
        const QJsonArray batch = jsonRequest(url, token).array();
        if (batch.isEmpty())
            break;
        for (const QJsonValue& item : batch)
            result.push_back(item);
        if (batch.size() < 100)
            break;
        ++page;
    }
    AuthLog::write(QStringLiteral("GitHub API: repository listing completed; count=%1.")
                       .arg(result.size()));
    return result;
}

QJsonArray repositoryTree(const QString& token, const QString& repository, const QString& branch)
{
    const QString ref = QString::fromLatin1(QUrl::toPercentEncoding(branch));
    const QUrl url(apiRoot() + QStringLiteral("/repos/") + repository + QStringLiteral("/git/trees/") + ref + QStringLiteral("?recursive=1"));
    const QJsonObject result = jsonRequest(url, token).object();
    if (result.value(QStringLiteral("truncated")).toBool())
        throw std::runtime_error("Репозиторий слишком большой для одного запроса дерева. Выбери другой репозиторий.");
    return result.value(QStringLiteral("tree")).toArray();
}

QByteArray downloadFile(const QString& token, const QString& repository, const QString& branch, const QString& path)
{
    const QString ref = QString::fromLatin1(QUrl::toPercentEncoding(branch));
    const QString fullPath = encodedPath(path);
    const QUrl url(apiRoot() + QStringLiteral("/repos/") + repository + QStringLiteral("/contents/") + fullPath + QStringLiteral("?ref=") + ref);
    return networkRequest(url, token, "application/vnd.github.raw+json", 45000);
}

QByteArray downloadAvatar(const QString& url)
{
    const QUrl parsed(url);
    if (parsed.scheme() != QStringLiteral("https"))
        return {};
    try {
        return networkRequest(parsed, {}, "image/*", 20000);
    } catch (...) {
        return {};
    }
}

bool isSafeRelativePath(const QString& path)
{
    if (path.isEmpty() || path.contains(QLatin1Char('\0')) || path.contains(QLatin1Char('\\')) || path.contains(QLatin1Char(':')))
        return false;
    if (path.startsWith(QLatin1Char('/')) || QDir::isAbsolutePath(path))
        return false;
    const QStringList parts = path.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    if (parts.isEmpty())
        return false;
    for (const QString& part : parts) {
        if (part.isEmpty() || part == QStringLiteral(".") || part == QStringLiteral(".."))
            return false;
    }
    return true;
}

QMap<QString, QString> buildDownloadMapping(const QStringList& rawFilePaths, const QSet<QString>& selectedFolders)
{
    QStringList files = rawFilePaths;
    files.removeDuplicates();
    std::sort(files.begin(), files.end());
    if (files.isEmpty())
        return {};

    QStringList folders = selectedFolders.values();
    for (QString& folder : folders) {
        while (folder.startsWith(QLatin1Char('/')))
            folder.remove(0, 1);
        while (folder.endsWith(QLatin1Char('/')))
            folder.chop(1);
    }

    QStringList matching;
    for (const QString& folder : folders) {
        if (folder.isEmpty())
            continue;
        const QString prefix = folder + QLatin1Char('/');
        if (std::all_of(files.begin(), files.end(), [&](const QString& path) { return path.startsWith(prefix); }))
            matching.push_back(folder);
    }

    QMap<QString, QString> mapping;
    if (files.size() == 1 && matching.isEmpty()) {
        const QString path = files.first();
        mapping.insert(path, path.section(QLatin1Char('/'), -1));
        return mapping;
    }

    if (!matching.isEmpty()) {
        std::sort(matching.begin(), matching.end(), [](const QString& a, const QString& b) {
            return a.count(QLatin1Char('/')) > b.count(QLatin1Char('/'));
        });
        const QString folder = matching.first();
        const QString folderName = folder.section(QLatin1Char('/'), -1);
        for (const QString& path : files)
            mapping.insert(path, folderName + QLatin1Char('/') + path.mid(folder.size() + 1));
        return mapping;
    }

    QStringList common;
    const QStringList firstParents = files.first().split(QLatin1Char('/'));
    const qsizetype parentCount = firstParents.size() - 1;
    for (qsizetype index = 0; index < parentCount; ++index) {
        const QString part = firstParents[index];
        const bool same = std::all_of(files.begin(), files.end(), [&](const QString& path) {
            const QStringList parts = path.split(QLatin1Char('/'));
            return index < parts.size() - 1 && parts[index] == part;
        });
        if (!same)
            break;
        common.push_back(part);
    }
    const qsizetype commonCount = common.size();
    for (const QString& path : files) {
        const QStringList parts = path.split(QLatin1Char('/'));
        mapping.insert(path, parts.mid(commonCount).join(QLatin1Char('/')));
    }
    return mapping;
}

QVariantMap downloadFiles(const QString& token,
                          const QString& repository,
                          const QString& branch,
                          const QMap<QString, QString>& fileMap,
                          const QString& destination,
                          const QSet<QString>& allowedFilePaths,
                          Progress progress)
{
    if (fileMap.isEmpty())
        return {{QStringLiteral("completed"), 0}, {QStringLiteral("total"), 0}, {QStringLiteral("failures"), QStringList{}}};

    QDir().mkpath(destination);
    const QString canonicalRoot = QFileInfo(destination).canonicalFilePath();
    const QString root = normalizedFilesystemPath(canonicalRoot);
    if (canonicalRoot.isEmpty() || root.isEmpty() || !QFileInfo(root).isDir())
        throw std::runtime_error("Папка для загрузки недоступна.");

    QSet<QString> distinctTargets;
    for (auto it = fileMap.cbegin(); it != fileMap.cend(); ++it) {
        if (!isSafeRelativePath(it.key()) || !isSafeRelativePath(it.value()))
            throw std::runtime_error("Список загрузки содержит небезопасный путь.");
        if (distinctTargets.contains(it.value()))
            throw std::runtime_error("Несколько файлов пытаются сохраниться под одним именем.");
        distinctTargets.insert(it.value());
    }

    int completed = 0;
    int index = 0;
    QStringList failures;
    const int total = fileMap.size();

    for (auto it = fileMap.cbegin(); it != fileMap.cend(); ++it) {
        ++index;
        const QString sourcePath = it.key();
        const QString relativeTarget = it.value();
        if (!allowedFilePaths.contains(sourcePath)) {
            failures.push_back(sourcePath + QStringLiteral(": файл отсутствует в выбранном дереве репозитория"));
            if (progress)
                progress(index, total, sourcePath);
            continue;
        }

        const QString target = normalizedFilesystemPath(QDir(root).filePath(relativeTarget));
        if (!pathInside(root, target)) {
            failures.push_back(sourcePath + QStringLiteral(": путь выходит за пределы папки загрузки"));
            if (progress)
                progress(index, total, sourcePath);
            continue;
        }

        const QFileInfo targetInfo(target);
        if (targetInfo.isSymLink()) {
            failures.push_back(sourcePath + QStringLiteral(": конечный путь является символической ссылкой"));
            if (progress)
                progress(index, total, sourcePath);
            continue;
        }

        const QString parentDirectory = normalizedFilesystemPath(targetInfo.absolutePath());
        if (!QDir().mkpath(parentDirectory)) {
            failures.push_back(sourcePath + QStringLiteral(": не удалось создать папку назначения"));
            if (progress)
                progress(index, total, sourcePath);
            continue;
        }
        const QString canonicalParentPath = QFileInfo(parentDirectory).canonicalFilePath();
        const QString canonicalParent = normalizedFilesystemPath(canonicalParentPath);
        if (canonicalParentPath.isEmpty() || canonicalParent.isEmpty() || !pathInside(root, canonicalParent)) {
            failures.push_back(sourcePath + QStringLiteral(": путь назначения выходит за пределы папки загрузки"));
            if (progress)
                progress(index, total, sourcePath);
            continue;
        }

        try {
            const QByteArray bytes = downloadFile(token, repository, branch, sourcePath);
            QSaveFile output(target);
            if (!output.open(QIODevice::WriteOnly))
                throw std::runtime_error(QString("Не удалось открыть файл назначения: %1").arg(output.errorString()).toStdString());
            if (output.write(bytes) != bytes.size()) {
                output.cancelWriting();
                throw std::runtime_error(QString("Не удалось полностью записать файл: %1").arg(output.errorString()).toStdString());
            }
            if (!output.commit())
                throw std::runtime_error(QString("Не удалось сохранить файл: %1").arg(output.errorString()).toStdString());
            ++completed;
        } catch (const std::exception& exception) {
            failures.push_back(sourcePath + QStringLiteral(": ") + QString::fromUtf8(exception.what()));
        }

        if (progress)
            progress(index, total, sourcePath);
    }

    return {
        {QStringLiteral("completed"), completed},
        {QStringLiteral("total"), total},
        {QStringLiteral("failures"), stringListVariant(failures)}
    };
}

QMap<QString, QString> folderSnapshot(const QJsonArray& entries, const QString& folderPath)
{
    QString folder = folderPath;
    while (folder.startsWith(QLatin1Char('/')))
        folder.remove(0, 1);
    while (folder.endsWith(QLatin1Char('/')))
        folder.chop(1);
    if (!isSafeRelativePath(folder))
        throw std::runtime_error("Некорректный путь отслеживаемой папки.");

    const QString prefix = folder + QLatin1Char('/');
    QMap<QString, QString> snapshot;
    for (const QJsonValue& value : entries) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("type")).toString() != QStringLiteral("blob"))
            continue;
        const QString path = entry.value(QStringLiteral("path")).toString();
        if (!path.startsWith(prefix))
            continue;
        const QString relative = path.mid(prefix.size());
        if (!isSafeRelativePath(relative))
            continue;
        const QString sha = entry.value(QStringLiteral("sha")).toString();
        if (!sha.isEmpty())
            snapshot.insert(relative, sha);
    }
    return snapshot;
}

QMap<QString, QString> localFolderSnapshot(const QString& folderPath)
{
    const QString root = QFileInfo(folderPath).canonicalFilePath();
    if (root.isEmpty() || !QFileInfo(root).isDir())
        throw std::runtime_error("Локальная папка отслеживаемого аддона недоступна.");

    QMap<QString, QString> snapshot;
    QDirIterator iterator(root, QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString filePath = iterator.next();
        const QFileInfo info(filePath);
        if (info.isSymLink() || !info.isFile())
            continue;
        const QString relative = QDir(root).relativeFilePath(filePath).replace(QLatin1Char('\\'), QLatin1Char('/'));
        if (!isSafeRelativePath(relative))
            continue;

        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly))
            throw std::runtime_error(QString("Не удалось проверить локальный файл %1: %2").arg(filePath, file.errorString()).toStdString());

        QCryptographicHash hash(QCryptographicHash::Sha1);
        const QByteArray header = QByteArray("blob ") + QByteArray::number(info.size()) + '\0';
        hash.addData(header);
        while (!file.atEnd()) {
            const QByteArray chunk = file.read(1024 * 1024);
            if (chunk.isEmpty() && file.error() != QFile::NoError)
                throw std::runtime_error(QString("Ошибка чтения локального файла: %1").arg(filePath).toStdString());
            hash.addData(chunk);
        }
        snapshot.insert(relative, QString::fromLatin1(hash.result().toHex()));
    }
    return snapshot;
}

QVariantMap compareLocalToRemote(const QMap<QString, QString>& remote, const QMap<QString, QString>& local)
{
    QStringList added;
    QStringList modified;
    for (auto it = remote.cbegin(); it != remote.cend(); ++it) {
        const auto localIt = local.constFind(it.key());
        if (localIt == local.cend())
            added.push_back(it.key());
        else if (localIt.value() != it.value())
            modified.push_back(it.key());
    }
    std::sort(added.begin(), added.end());
    std::sort(modified.begin(), modified.end());
    return {
        {QStringLiteral("added"), stringListVariant(added)},
        {QStringLiteral("modified"), stringListVariant(modified)},
        {QStringLiteral("removed"), QVariantList{}}
    };
}

QVariantMap compareSnapshots(const QMap<QString, QString>& previous, const QMap<QString, QString>& current)
{
    QStringList added;
    QStringList modified;
    QStringList removed;
    for (auto it = current.cbegin(); it != current.cend(); ++it) {
        const auto old = previous.constFind(it.key());
        if (old == previous.cend())
            added.push_back(it.key());
        else if (old.value() != it.value())
            modified.push_back(it.key());
    }
    for (auto it = previous.cbegin(); it != previous.cend(); ++it) {
        if (!current.contains(it.key()))
            removed.push_back(it.key());
    }
    std::sort(added.begin(), added.end());
    std::sort(modified.begin(), modified.end());
    std::sort(removed.begin(), removed.end());
    return {
        {QStringLiteral("added"), stringListVariant(added)},
        {QStringLiteral("modified"), stringListVariant(modified)},
        {QStringLiteral("removed"), stringListVariant(removed)}
    };
}

QMap<QString, QString> trackedRemotePaths(const QString& folderPath, const QStringList& relativePaths)
{
    QString folder = folderPath;
    folder.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (folder.endsWith(QLatin1Char('/')))
        folder.chop(1);
    if (!isSafeRelativePath(folder))
        throw std::runtime_error("Некорректный путь отслеживаемой папки.");

    const QString prefix = folder + QLatin1Char('/');
    QMap<QString, QString> result;
    QStringList sorted = relativePaths;
    sorted.removeDuplicates();
    std::sort(sorted.begin(), sorted.end());
    for (QString relative : sorted) {
        relative.replace(QLatin1Char('\\'), QLatin1Char('/'));
        if (!isSafeRelativePath(relative))
            throw std::runtime_error("Некорректный путь в отслеживаемом аддоне.");
        if (relative.startsWith(prefix))
            relative = relative.mid(prefix.size());
        if (!isSafeRelativePath(relative))
            throw std::runtime_error("Некорректный путь в отслеживаемом аддоне.");
        result.insert(prefix + relative, relative);
    }
    return result;
}

QVariantMap checkLatestRelease(const QString& currentVersion)
{
    const QUrl url(apiRoot() + QStringLiteral("/repos/") + appRepository() + QStringLiteral("/releases/latest"));
    const QJsonObject release = jsonRequest(url, {}, "application/vnd.github+json", 25000).object();
    const QString tag = release.value(QStringLiteral("tag_name")).toString().trimmed();
    QString latest = tag;
    if (latest.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        latest.remove(0, 1);

    QJsonObject asset;
    const QJsonArray assets = release.value(QStringLiteral("assets")).toArray();
    for (const QJsonValue& value : assets) {
        const QJsonObject item = value.toObject();
        if (item.value(QStringLiteral("name")).toString().compare(QStringLiteral("Git-Updater.exe"), Qt::CaseInsensitive) == 0) {
            asset = item;
            break;
        }
    }

    const bool available = versionGreater(latest, currentVersion);
    if (available && asset.isEmpty())
        throw std::runtime_error("В новом релизе отсутствует Git-Updater.exe.");

    const QString releaseUrl = release.value(QStringLiteral("html_url")).toString();
    const QString assetUrl = asset.value(QStringLiteral("browser_download_url")).toString();
    if (available)
        safeReleaseUrl(assetUrl);

    return {
        {QStringLiteral("phase"), available ? QStringLiteral("available") : QStringLiteral("up_to_date")},
        {QStringLiteral("current_version"), currentVersion},
        {QStringLiteral("latest_version"), latest.isEmpty() ? currentVersion : latest},
        {QStringLiteral("latest_tag"), tag},
        {QStringLiteral("release_url"), releaseUrl},
        {QStringLiteral("asset_url"), assetUrl},
        {QStringLiteral("digest"), asset.value(QStringLiteral("digest")).toString()},
        {QStringLiteral("update_available"), available}
    };
}

QString downloadUpdate(const QString& assetUrl, const QString& expectedDigest, Progress progress)
{
    const QString safeUrl = safeReleaseUrl(assetUrl);
    const QString expected = expectedDigest.trimmed().toLower();
    if (expected.isEmpty())
        throw std::runtime_error("GitHub не предоставил SHA-256 для файла обновления.");

    QByteArray bytes;
    QString qtFailure;
    const bool forceCurl = qEnvironmentVariableIsSet("GIT_UPDATER_FORCE_CURL");

    if (!forceCurl) {
        QNetworkAccessManager manager;
        QNetworkRequest request{QUrl(safeUrl)};
        request.setRawHeader("User-Agent", userAgent().toUtf8());
        request.setRawHeader("Accept", "application/octet-stream");
        request.setTransferTimeout(120000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

        QNetworkReply* reply = manager.get(request);
        QEventLoop loop;
        QTimer timeout;
        timeout.setSingleShot(true);
        bool timedOut = false;
        bool tooLarge = false;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QObject::connect(&timeout, &QTimer::timeout, &loop, [&]() {
            timedOut = true;
            reply->abort();
            loop.quit();
        });
        QObject::connect(reply, &QIODevice::readyRead, &loop, [&]() {
            const QByteArray chunk = reply->readAll();
            bytes += chunk;
            if (bytes.size() > 250 * 1024 * 1024) {
                tooLarge = true;
                reply->abort();
                loop.quit();
                return;
            }
            if (progress) {
                const qint64 total = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
                progress(bytes.size(), static_cast<int>(qMin<qint64>(total, 2147483647)),
                         QString("Скачано %1 МБ").arg(bytes.size() / 1048576.0, 0, 'f', 1));
            }
        });

        timeout.start(125000);
        loop.exec();
        timeout.stop();
        bytes += reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString host = reply->url().host();
        const QString message = reply->errorString();
        const QNetworkReply::NetworkError networkError = reply->error();
        reply->deleteLater();

        if (tooLarge) {
            qtFailure = QStringLiteral("Размер файла превысил 250 МБ.");
            bytes.clear();
        } else if (timedOut) {
            qtFailure = QStringLiteral("Истекло время ожидания ответа GitHub.");
            bytes.clear();
        } else if (networkError != QNetworkReply::NoError || status < 200 || status >= 300 || bytes.isEmpty()) {
            qtFailure = QStringLiteral("HTTP %1, %2: %3").arg(status).arg(host, message);
            bytes.clear();
        }
    }

    if (bytes.size() < 2 || bytes.left(2) != "MZ") {
        bytes.clear();
        QString curl = QStandardPaths::findExecutable(QStringLiteral("curl.exe"));
        if (curl.isEmpty())
            curl = QStandardPaths::findExecutable(QStringLiteral("curl"));

        if (curl.isEmpty()) {
            throw std::runtime_error(QString("Qt не смог скачать обновление: %1. Системный curl не найден.")
                                         .arg(qtFailure.isEmpty() ? QStringLiteral("не получен EXE") : qtFailure)
                                         .toStdString());
        }

        QTemporaryFile curlOutput(QDir::tempPath() + QStringLiteral("/Git-Updater-curl-XXXXXX.exe"));
        curlOutput.setAutoRemove(false);
        if (!curlOutput.open())
            throw std::runtime_error("Не удалось создать временный файл для резервного скачивания.");
        const QString curlPath = curlOutput.fileName();
        curlOutput.close();
        QFile::remove(curlPath);

        if (progress)
            progress(0, 0, QStringLiteral("Повторяю скачивание через системный загрузчик Windows..."));

        QProcess process;
        process.setProgram(curl);
        process.setArguments({
            QStringLiteral("--location"),
            QStringLiteral("--fail"),
            QStringLiteral("--silent"),
            QStringLiteral("--show-error"),
            QStringLiteral("--retry"), QStringLiteral("2"),
            QStringLiteral("--connect-timeout"), QStringLiteral("25"),
            QStringLiteral("--max-time"), QStringLiteral("180"),
            QStringLiteral("--max-filesize"), QStringLiteral("262144000"),
            QStringLiteral("--user-agent"), userAgent(),
            QStringLiteral("--output"), curlPath,
            safeUrl
        });
        process.setProcessChannelMode(QProcess::SeparateChannels);
        process.start();
        if (!process.waitForStarted(10000)) {
            QFile::remove(curlPath);
            throw std::runtime_error(QString("Не удалось запустить системный curl: %1").arg(process.errorString()).toStdString());
        }

        while (!process.waitForFinished(250)) {
            if (progress)
                progress(0, 0, QStringLiteral("Скачиваю обновление через системный загрузчик Windows..."));
        }

        const QByteArray curlError = process.readAllStandardError();
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            QFile::remove(curlPath);
            const QString message = QString::fromUtf8(curlError).trimmed();
            throw std::runtime_error(QString("Не удалось скачать обновление. Qt: %1. curl: %2")
                                         .arg(qtFailure.isEmpty() ? QStringLiteral("загрузка не завершена") : qtFailure,
                                              message.isEmpty() ? QStringLiteral("код %1").arg(process.exitCode()) : message)
                                         .toStdString());
        }

        QFile downloaded(curlPath);
        if (!downloaded.open(QIODevice::ReadOnly)) {
            QFile::remove(curlPath);
            throw std::runtime_error("Системный загрузчик не создал файл обновления.");
        }
        bytes = downloaded.readAll();
        downloaded.close();
        QFile::remove(curlPath);
    }

    if (bytes.size() < 1024 || bytes.left(2) != "MZ")
        throw std::runtime_error("GitHub вернул файл, который не является корректным Windows EXE.");
    if (bytes.size() > 250 * 1024 * 1024)
        throw std::runtime_error("Размер обновления превышает допустимый предел.");

    QString expectedHash = expected;
    if (expectedHash.startsWith(QStringLiteral("sha256:")))
        expectedHash = expectedHash.mid(7);
    const QString actualHash = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    if (actualHash.compare(expectedHash, Qt::CaseInsensitive) != 0)
        throw std::runtime_error(QString("SHA-256 обновления не совпадает. Ожидалось %1, получено %2.")
                                     .arg(expectedHash, actualHash)
                                     .toStdString());

    QTemporaryFile output(QDir::tempPath() + QStringLiteral("/Git-Updater-XXXXXX.exe"));
    output.setAutoRemove(false);
    if (!output.open())
        throw std::runtime_error("Не удалось создать временный файл обновления.");
    if (output.write(bytes) != bytes.size()) {
        output.remove();
        throw std::runtime_error("Не удалось записать файл обновления.");
    }
    if (!output.flush()) {
        output.remove();
        throw std::runtime_error("Не удалось сохранить файл обновления на диск.");
    }
    const QString fileName = output.fileName();
    output.close();
    return fileName;
}

bool launchUpdate(const QString& downloadedFile, QString* error)
{
#ifndef Q_OS_WIN
    if (error)
        *error = QStringLiteral("Автоматическое обновление доступно только в Windows.");
    return false;
#else
    const QString target = QFileInfo(QCoreApplication::applicationFilePath()).absoluteFilePath();
    const QString source = QFileInfo(downloadedFile).absoluteFilePath();
    if (!QFileInfo(target).isFile() || !QFileInfo(source).isFile()) {
        if (error)
            *error = QStringLiteral("Не удалось определить EXE приложения или скачанное обновление.");
        return false;
    }

    QFile input(source);
    if (!input.open(QIODevice::ReadOnly) || input.read(2) != "MZ") {
        if (error)
            *error = QStringLiteral("Файл обновления повреждён.");
        return false;
    }

    const QString targetDirectory = QFileInfo(target).absolutePath();
    const QString staged = target + QStringLiteral(".git-updater-new");
    const QString backup = target + QStringLiteral(".git-updater-backup");
    QFile::remove(staged);
    if (!QFile::copy(source, staged)) {
        if (error)
            *error = QStringLiteral("Не удалось подготовить новую версию рядом с EXE. Проверь права на папку приложения.");
        return false;
    }

    QString powershell = QStandardPaths::findExecutable(QStringLiteral("powershell.exe"));
    if (powershell.isEmpty()) {
        const QString candidate = QDir(qEnvironmentVariable("WINDIR"))
            .filePath(QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"));
        if (QFileInfo(candidate).isFile())
            powershell = candidate;
    }
    if (powershell.isEmpty()) {
        QFile::remove(staged);
        if (error)
            *error = QStringLiteral("Windows PowerShell не найден. Скачанная версия сохранена, но автоматический перезапуск недоступен.");
        return false;
    }

    auto psQuote = [](QString value) {
        value.replace(QLatin1Char(39), QStringLiteral("''"));
        return QLatin1Char(39) + value + QLatin1Char(39);
    };

    const quint64 pid = GetCurrentProcessId();
    const QString scriptPath = QDir(QDir::tempPath()).filePath(
        QStringLiteral("Git-Updater-update-") + QString::number(pid) + QStringLiteral(".ps1"));
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString logPath = QDir(appData).filePath(QStringLiteral("update.log"));
    QDir().mkpath(QFileInfo(logPath).absolutePath());

    const QString script = QStringList{
        QStringLiteral("$ErrorActionPreference = 'Stop'"),
        QStringLiteral("$processId = ") + QString::number(pid),
        QStringLiteral("$target = ") + psQuote(QDir::toNativeSeparators(target)),
        QStringLiteral("$staged = ") + psQuote(QDir::toNativeSeparators(staged)),
        QStringLiteral("$backup = ") + psQuote(QDir::toNativeSeparators(backup)),
        QStringLiteral("$workingDirectory = ") + psQuote(QDir::toNativeSeparators(targetDirectory)),
        QStringLiteral("$logPath = ") + psQuote(QDir::toNativeSeparators(logPath)),
        QStringLiteral("$scriptPath = ") + psQuote(QDir::toNativeSeparators(scriptPath)),
        QStringLiteral("$newProcess = $null"),
        QStringLiteral("$moved = $false"),
        QStringLiteral("function Write-UpdateLog([string]$message) { Add-Content -LiteralPath $logPath -Value ((Get-Date).ToString('s') + ' ' + $message) }"),
        QStringLiteral("try {"),
        QStringLiteral("  while (Get-Process -Id $processId -ErrorAction SilentlyContinue) { Start-Sleep -Milliseconds 300 }"),
        QStringLiteral("  if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force }"),
        QStringLiteral("  for ($attempt = 0; $attempt -lt 40; $attempt++) {"),
        QStringLiteral("    try { Move-Item -LiteralPath $target -Destination $backup -Force; $moved = $true; break } catch { Start-Sleep -Milliseconds 500 }"),
        QStringLiteral("  }"),
        QStringLiteral("  if (-not $moved) { throw 'Could not move the old executable. Check folder permissions.' }"),
        QStringLiteral("  Move-Item -LiteralPath $staged -Destination $target -Force"),
        QStringLiteral("  if (-not (Test-Path -LiteralPath $target)) { throw 'The updated executable is missing.' }"),
        QStringLiteral("  $newProcess = Start-Process -FilePath $target -WorkingDirectory $workingDirectory -PassThru"),
        QStringLiteral("  Start-Sleep -Seconds 12"),
        QStringLiteral("  $newProcess.Refresh()"),
        QStringLiteral("  if ($newProcess.HasExited) { throw 'The updated application exited during startup.' }"),
        QStringLiteral("  Remove-Item -LiteralPath $backup -Force"),
        QStringLiteral("  Write-UpdateLog 'Update installed successfully.'"),
        QStringLiteral("} catch {"),
        QStringLiteral("  $message = $_.Exception.Message"),
        QStringLiteral("  try {"),
        QStringLiteral("    if ($newProcess -and -not $newProcess.HasExited) { Stop-Process -Id $newProcess.Id -Force -ErrorAction SilentlyContinue; Start-Sleep -Milliseconds 500 }"),
        QStringLiteral("    if ($moved -and (Test-Path -LiteralPath $backup)) {"),
        QStringLiteral("      if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force }"),
        QStringLiteral("      Move-Item -LiteralPath $backup -Destination $target -Force"),
        QStringLiteral("      Start-Process -FilePath $target -WorkingDirectory $workingDirectory"),
        QStringLiteral("    }"),
        QStringLiteral("  } catch { $message = $message + ' Rollback failed: ' + $_.Exception.Message }"),
        QStringLiteral("  Write-UpdateLog ('Update failed: ' + $message)"),
        QStringLiteral("} finally {"),
        QStringLiteral("  Start-Sleep -Milliseconds 700"),
        QStringLiteral("  Remove-Item -LiteralPath $scriptPath -Force -ErrorAction SilentlyContinue"),
        QStringLiteral("}")
    }.join(QStringLiteral("\r\n"));

    QFile scriptFile(scriptPath);
    if (!scriptFile.open(QIODevice::WriteOnly)) {
        QFile::remove(staged);
        if (error)
            *error = QStringLiteral("Не удалось создать сценарий установки обновления.");
        return false;
    }
    QByteArray scriptBytes("\xEF\xBB\xBF", 3);
    scriptBytes += script.toUtf8();
    if (scriptFile.write(scriptBytes) != scriptBytes.size()) {
        scriptFile.close();
        QFile::remove(scriptPath);
        QFile::remove(staged);
        if (error)
            *error = QStringLiteral("Не удалось записать сценарий установки обновления.");
        return false;
    }
    scriptFile.close();

    if (!QProcess::startDetached(powershell,
                                 {QStringLiteral("-NoLogo"), QStringLiteral("-NoProfile"),
                                  QStringLiteral("-NonInteractive"), QStringLiteral("-WindowStyle"),
                                  QStringLiteral("Hidden"), QStringLiteral("-ExecutionPolicy"),
                                  QStringLiteral("Bypass"), QStringLiteral("-File"), scriptPath},
                                 targetDirectory)) {
        QFile::remove(scriptPath);
        QFile::remove(staged);
        if (error)
            *error = QStringLiteral("Не удалось запустить установщик обновления.");
        return false;
    }

    QFile::remove(source);
    return true;
#endif

}

}
