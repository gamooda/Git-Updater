#include <QtTest>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTemporaryDir>
#include <QProcess>
#include <stdexcept>

#include "backend.h"
#include "gamemanager.h"
#include "authlog.h"

class BackendTests final : public QObject
{
    Q_OBJECT

private slots:
    void authLogRedactsDeviceCodesAndTokens()
    {
        const QString raw = QStringLiteral("code=AB12-CD34 token=ghp_abcdefghijklmnopqrstuvwxyz0123456789 Authorization: Bearer github_pat_abcdefghijklmnopqrstuvwxyz0123456789");
        const QString safe = AuthLog::redact(raw);
        QVERIFY(!safe.contains(QStringLiteral("AB12-CD34")));
        QVERIFY(!safe.contains(QStringLiteral("ghp_abcdefghijklmnopqrstuvwxyz")));
        QVERIFY(!safe.contains(QStringLiteral("github_pat_abcdefghijklmnopqrstuvwxyz")));
        QVERIFY(safe.contains(QStringLiteral("[DEVICE_CODE_REDACTED]")));
        QVERIFY(safe.contains(QStringLiteral("[TOKEN_REDACTED]")));
    }

    void safeRelativePaths()
    {
        QVERIFY(Backend::isSafeRelativePath(QStringLiteral("lua/weapons/weapon.lua")));
        QVERIFY(Backend::isSafeRelativePath(QStringLiteral("readme.md")));
        QVERIFY(!Backend::isSafeRelativePath(QStringLiteral("../secret.txt")));
        QVERIFY(!Backend::isSafeRelativePath(QStringLiteral("lua/../secret.txt")));
        QVERIFY(!Backend::isSafeRelativePath(QStringLiteral("/root/file")));
        QVERIFY(!Backend::isSafeRelativePath(QStringLiteral("C:/root/file")));
        QVERIFY(!Backend::isSafeRelativePath(QStringLiteral("lua\\weapon.lua")));
        QVERIFY(!Backend::isSafeRelativePath(QStringLiteral("lua//weapon.lua")));
    }

    void downloadPathContainmentNormalizesSeparators()
    {
        QTemporaryDir temporaryDirectory;
        QVERIFY(temporaryDirectory.isValid());

        const QString root = QDir(temporaryDirectory.path()).absolutePath();
        const QString inside = QDir(root).filePath(QStringLiteral("garland_swep/lua/entities/init.lua"));
        const QString nativeInside = QDir::toNativeSeparators(inside);
        const QString outside = QDir(root).filePath(QStringLiteral("../outside/addon.json"));
        const QString sibling = root + QStringLiteral("_outside/addon.json");

        QVERIFY(Backend::isPathInsideDirectory(root, inside));
        QVERIFY(Backend::isPathInsideDirectory(root, nativeInside));
        QVERIFY(!Backend::isPathInsideDirectory(root, outside));
        QVERIFY(!Backend::isPathInsideDirectory(root, sibling));
    }

    void oneFileDownloadMapping()
    {
        const auto mapping = Backend::buildDownloadMapping({QStringLiteral("addons/ash/lua/weapon.lua")});
        QCOMPARE(mapping.size(), 1);
        QCOMPARE(mapping.value(QStringLiteral("addons/ash/lua/weapon.lua")), QStringLiteral("weapon.lua"));
    }

    void selectedFolderDownloadMapping()
    {
        const QStringList files{
            QStringLiteral("addons/ash/lua/weapon.lua"),
            QStringLiteral("addons/ash/materials/flame.vmt")
        };
        const auto mapping = Backend::buildDownloadMapping(files, {QStringLiteral("addons/ash")});
        QCOMPARE(mapping.size(), 2);
        QCOMPARE(mapping.value(QStringLiteral("addons/ash/lua/weapon.lua")), QStringLiteral("ash/lua/weapon.lua"));
        QCOMPARE(mapping.value(QStringLiteral("addons/ash/materials/flame.vmt")), QStringLiteral("ash/materials/flame.vmt"));
    }

    void commonFolderDownloadMapping()
    {
        const QStringList files{
            QStringLiteral("src/main.cpp"),
            QStringLiteral("src/ui/window.cpp")
        };
        const auto mapping = Backend::buildDownloadMapping(files);
        QCOMPARE(mapping.size(), 2);
        QCOMPARE(mapping.value(QStringLiteral("src/main.cpp")), QStringLiteral("main.cpp"));
        QCOMPARE(mapping.value(QStringLiteral("src/ui/window.cpp")), QStringLiteral("ui/window.cpp"));
    }


    void multipleSelectedFoldersKeepTheirNames()
    {
        const QStringList files{
            QStringLiteral("addons/ash/lua/weapon.lua"),
            QStringLiteral("effects/heat/heat.pcf")
        };
        const auto mapping = Backend::buildDownloadMapping(
            files,
            {QStringLiteral("addons/ash"), QStringLiteral("effects/heat")}
        );
        QCOMPARE(mapping.value(QStringLiteral("addons/ash/lua/weapon.lua")), QStringLiteral("addons/ash/lua/weapon.lua"));
        QCOMPARE(mapping.value(QStringLiteral("effects/heat/heat.pcf")), QStringLiteral("effects/heat/heat.pcf"));
    }

    void compareSnapshots()
    {
        const QMap<QString, QString> previous{
            {QStringLiteral("old.lua"), QStringLiteral("a")},
            {QStringLiteral("same.lua"), QStringLiteral("b")},
            {QStringLiteral("changed.lua"), QStringLiteral("c")}
        };
        const QMap<QString, QString> current{
            {QStringLiteral("same.lua"), QStringLiteral("b")},
            {QStringLiteral("changed.lua"), QStringLiteral("new")},
            {QStringLiteral("added.lua"), QStringLiteral("d")}
        };
        const QVariantMap diff = Backend::compareSnapshots(previous, current);
        QCOMPARE(diff.value(QStringLiteral("added")).toList(), QVariantList{QStringLiteral("added.lua")});
        QCOMPARE(diff.value(QStringLiteral("modified")).toList(), QVariantList{QStringLiteral("changed.lua")});
        QCOMPARE(diff.value(QStringLiteral("removed")).toList(), QVariantList{QStringLiteral("old.lua")});
    }

    void localChangesNeverDeleteRemoteFiles()
    {
        const QMap<QString, QString> remote{
            {QStringLiteral("one.lua"), QStringLiteral("a")},
            {QStringLiteral("two.lua"), QStringLiteral("b")}
        };
        const QMap<QString, QString> local{
            {QStringLiteral("one.lua"), QStringLiteral("changed")},
            {QStringLiteral("extra.lua"), QStringLiteral("c")}
        };
        const QVariantMap diff = Backend::compareLocalToRemote(remote, local);
        QCOMPARE(diff.value(QStringLiteral("added")).toList(), QVariantList{QStringLiteral("two.lua")});
        QCOMPARE(diff.value(QStringLiteral("modified")).toList(), QVariantList{QStringLiteral("one.lua")});
        QVERIFY(diff.value(QStringLiteral("removed")).toList().isEmpty());
    }

    void trackedRemotePathsStripFolderPrefix()
    {
        const auto mapping = Backend::trackedRemotePaths(
            QStringLiteral("garland_swep"),
            {
                QStringLiteral("addon.json"),
                QStringLiteral("lua/entities/init.lua"),
                QStringLiteral("garland_swep/addon.json"),
                QStringLiteral("garland_swep/lua/entities/init.lua")
            }
        );

        QCOMPARE(mapping.size(), 2);
        QCOMPARE(mapping.value(QStringLiteral("garland_swep/addon.json")), QStringLiteral("addon.json"));
        QCOMPARE(mapping.value(QStringLiteral("garland_swep/lua/entities/init.lua")), QStringLiteral("lua/entities/init.lua"));
    }

    void trackedRemotePathsRejectTraversal()
    {
        QVERIFY_EXCEPTION_THROWN(
            Backend::trackedRemotePaths(QStringLiteral("addons/ash"), {QStringLiteral("../outside.lua")}),
            std::runtime_error
        );
        QVERIFY_EXCEPTION_THROWN(
            Backend::trackedRemotePaths(QStringLiteral("/addons/ash"), {QStringLiteral("file.lua")}),
            std::runtime_error
        );
    }


    void githubCliInstallSmoke()
    {
        if (!qEnvironmentVariableIsSet("GIT_UPDATER_CLI_SMOKE"))
            QSKIP("GitHub CLI installation integration test is enabled in Windows CI only.");

        QString executablePath;
        qputenv("GIT_UPDATER_FORCE_CLI_INSTALL", "1");
        try {
            executablePath = Backend::ensureGitHubCli();
        } catch (const std::exception& error) {
            qunsetenv("GIT_UPDATER_FORCE_CLI_INSTALL");
            QFAIL(qPrintable(QStringLiteral("GitHub CLI installation failed: %1").arg(QString::fromUtf8(error.what()))));
            return;
        } catch (...) {
            qunsetenv("GIT_UPDATER_FORCE_CLI_INSTALL");
            QFAIL("GitHub CLI installation failed with an unknown exception.");
            return;
        }
        qunsetenv("GIT_UPDATER_FORCE_CLI_INSTALL");

        QVERIFY(QFileInfo(executablePath).isFile());
        QFile executable(executablePath);
        QVERIFY(executable.open(QIODevice::ReadOnly));
        QCOMPARE(executable.read(2), QByteArray("MZ"));
        executable.close();

        QProcess process;
        process.start(executablePath, {QStringLiteral("--version")});
        QVERIFY2(process.waitForStarted(10000), qPrintable(process.errorString()));
        QVERIFY(process.waitForFinished(15000));
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 0);
        const QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
        QVERIFY2(output.contains(QStringLiteral("gh version"), Qt::CaseInsensitive), qPrintable(output));
    }

    void releaseDownloadSmoke()
    {
        if (!qEnvironmentVariableIsSet("GIT_UPDATER_UPDATE_SMOKE"))
            QSKIP("Release download integration test is enabled in Windows CI only.");

        try {
            const QVariantMap release = Backend::checkLatestRelease(QStringLiteral("0.0.0"));
            QVERIFY(!release.value(QStringLiteral("asset_url")).toString().isEmpty());
            QVERIFY(!release.value(QStringLiteral("digest")).toString().isEmpty());

            const QString path = Backend::downloadUpdate(
                release.value(QStringLiteral("asset_url")).toString(),
                release.value(QStringLiteral("digest")).toString()
            );
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.read(2), QByteArray("MZ"));
            QVERIFY(file.size() > 100000);
            file.close();
            QVERIFY(QFile::remove(path));
        } catch (const std::exception& error) {
            QFAIL(qPrintable(QStringLiteral("Qt downloader smoke test failed: %1").arg(QString::fromUtf8(error.what()))));
        } catch (...) {
            QFAIL("Qt downloader smoke test failed with an unknown exception.");
        }
    }

    void releaseDownloadSystemCurlSmoke()
    {
        if (!qEnvironmentVariableIsSet("GIT_UPDATER_UPDATE_SMOKE"))
            QSKIP("Release download integration test is enabled in Windows CI only.");

        try {
            const QVariantMap release = Backend::checkLatestRelease(QStringLiteral("0.0.0"));
            QVERIFY(!release.value(QStringLiteral("asset_url")).toString().isEmpty());
            QVERIFY(!release.value(QStringLiteral("digest")).toString().isEmpty());

            qputenv("GIT_UPDATER_FORCE_CURL", "1");
            QString path;
            try {
                path = Backend::downloadUpdate(
                    release.value(QStringLiteral("asset_url")).toString(),
                    release.value(QStringLiteral("digest")).toString()
                );
            } catch (...) {
                qunsetenv("GIT_UPDATER_FORCE_CURL");
                throw;
            }
            qunsetenv("GIT_UPDATER_FORCE_CURL");

            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.read(2), QByteArray("MZ"));
            QVERIFY(file.size() > 100000);
            file.close();
            QVERIFY(QFile::remove(path));
        } catch (const std::exception& error) {
            QFAIL(qPrintable(QStringLiteral("System curl smoke test failed: %1").arg(QString::fromUtf8(error.what()))));
        } catch (...) {
            QFAIL("System curl smoke test failed with an unknown exception.");
        }
    }

    void gameFolderValidationErrorDoesNotShowGenericExample()
    {
        QTemporaryDir temporaryDirectory;
        QVERIFY(temporaryDirectory.isValid());
        const QString wrongFolder = QDir(temporaryDirectory.path()).filePath(QStringLiteral("wrong-folder"));
        QVERIFY(QDir().mkpath(wrongFolder));

        try {
            GameManager::findInstallation(wrongFolder);
            QFAIL("An invalid addons folder should be rejected.");
        } catch (const std::runtime_error& error) {
            const QString message = QString::fromUtf8(error.what());
            QVERIFY(message.contains(QStringLiteral("addons")));
            QVERIFY(message.contains(QStringLiteral("garrysmod")));
            QVERIFY(!message.contains(QStringLiteral("GarrysMod/garrysmod/addons")));
        }
    }

    void gameLaunchArguments()
    {
        const auto args = GameManager::buildArguments(
            QStringLiteral("C:/Steam/steamapps/common/GarrysMod/bin/hl2.exe"),
            QStringLiteral("gm_construct"),
            QStringLiteral("windowed"),
            QStringLiteral("1920x1080")
        );
        QVERIFY(args.contains(QStringLiteral("-steam")));
        QVERIFY(args.contains(QStringLiteral("-game")));
        QVERIFY(args.contains(QStringLiteral("garrysmod")));
        QVERIFY(args.contains(QStringLiteral("-windowed")));
        QVERIFY(args.contains(QStringLiteral("-w")));
        QVERIFY(args.contains(QStringLiteral("1920")));
        QVERIFY(args.contains(QStringLiteral("+map")));
        QVERIFY(args.contains(QStringLiteral("gm_construct")));
    }

    void gameLaunchRejectsInvalidMap()
    {
        QVERIFY_EXCEPTION_THROWN(
            GameManager::buildArguments(QStringLiteral("gmod.exe"), QStringLiteral("../escape"), QStringLiteral("fullscreen"), QString()),
            std::runtime_error
        );
    }

    void gameLaunchRejectsInvalidResolution()
    {
        QVERIFY_EXCEPTION_THROWN(
            GameManager::buildArguments(QStringLiteral("gmod.exe"), QStringLiteral("gm_construct"), QStringLiteral("fullscreen"), QStringLiteral("0x0")),
            std::runtime_error
        );
    }
};

QTEST_GUILESS_MAIN(BackendTests)
#include "test_backend.moc"
