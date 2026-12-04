#pragma once

#include <QMainWindow>
#include <QColor>
#include <QList>
#include <QPair>
#include <QByteArray>
#include <QStringList>
#include <QSettings>
#include <QTimer>
#include <QProcess>
#include <QVariant>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QFutureWatcher>
#include <QPointer>

#include <functional>

class QStackedWidget;
class QFrame;
class QLabel;
class QPushButton;
class QLineEdit;
class QListWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QProgressBar;
class QComboBox;
class QCompleter;
class QVBoxLayout;
class QHBoxLayout;
class QTimerEvent;
class QShowEvent;
class QEvent;

class AppWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit AppWindow(QWidget* parent = nullptr);
    ~AppWindow() override;

#ifdef GIT_UPDATER_SCREENSHOT_MODE
    void prepareDocumentationPreview();
#endif

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    using Task = std::function<QVariantMap()>;
    using Success = std::function<void(const QVariantMap&)>;
    using Failure = std::function<void(const QString&)>;

    void buildUi();
    QWidget* buildSidebar();
    QWidget* buildGamePage();
    QWidget* buildTrackedPage();
    QWidget* buildRepositoryPage();
    QWidget* buildSettingsPage();
    void showModal(const QString& title, const QString& message, const QList<QPair<QString, std::function<void()>>>& actions);
    void showNotice(const QString& title, const QString& message);
    void showConfirm(const QString& title, const QString& message, const std::function<void()>& callback, const QString& acceptText = QStringLiteral("Подтвердить"));
    void hideModal();
    void setLoading(bool visible, const QString& detail = {}, const QString& title = {});
    void syncOverlays();
    void updateWelcomePathDisplay();
    void navigate(int page);
    QPushButton* makeButton(const QString& text, const QString& objectName, const QString& iconName = {}, const QColor& iconColor = QColor("#c9d1d9"), int iconSize = 16);
    QLabel* makeLabel(const QString& text = {}, const QString& objectName = {}, bool wrap = false);
    QFrame* makePanel(const QString& objectName = QStringLiteral("panel"));
    void runAsync(Task task, Success success, Failure failure = {});
    void initializeAuth();
    void updateWelcomeFlow();
    void startLogin();
    void readLoginOutput();
    void checkLoginStatus();
    void finishLogin();
    void cancelLogin();
    void setStatus(bool connected, const QString& detail = {});
    void loadProfile();
    void populateRepositories();
    void refreshRepositories();
    void selectRepository(const QJsonObject& repository);
    void loadRepositoryTree(const QJsonObject& repository);
    void populateTree();
    void onTreeItemChanged(QTreeWidgetItem* item, int column);
    void syncTreeChecks();
    QStringList selectedFilePaths();
    void updateSelectionCount();
    void selectAllFiles();
    void clearSelection();
    void filterTree(const QString& query);
    void downloadSelected();
    void startDownload(const QMap<QString, QString>& fileMap,
                       const QJsonObject& repository,
                       const QString& branch,
                       const QString& destination,
                       const QSet<QString>& allowedPaths);
    void loadTrackedAddons();
    void saveTrackedAddons();
    void refreshTrackedList();
    QVariantMap selectedTracker() const;
    void trackSelectedFolder();
    void checkTrackedUpdates();
    void trackedSnapshotReceived(const QString& id, const QVariantMap& snapshot, const QVariantMap& localChanges);
    void promptTrackerUpdate(const QString& id);
    void applyTrackedUpdate(const QString& id);
    void deferTrackedUpdate(const QString& id);
    void removeSelectedTracker();
    void updateTrackerActions();
    void chooseDownloadFolder();
    void setDownloadFolder(const QString& path);
    void chooseGmodFolder();
    void refreshGmodInstallation();
    void applyGmodInstallation(const QVariantMap& result);
    void applyGmodMaps(const QStringList& maps);
    void saveGmodPreferences();
    void launchGmod();
    void pollGmodState();
    void sendGmodSteamCommand();
    void setGmodPhase(const QString& phase, const QString& status);
    void setGmodIdle(const QString& status = {});
    void setGmodRunning();
    void checkForUpdates();
    void updateCheckFinished(const QVariantMap& result);
    void downloadAppUpdate();
    void updateDownloadFinished(const QString& path);
    void applyAppUpdate();
    void updateProgress(qint64 current, qint64 total, const QString& detail = {});

    QSettings settings_;
    QTimer loginTimer_;
    QTimer trackerTimer_;
    QTimer gameTimer_;
    QProcess loginProcess_;
    QString loginOutput_;
    QString loginCode_;
    bool loginCheckInProgress_ = false;
    bool loginBrowserOpened_ = false;
    bool loginEnterSent_ = false;
    int loginAttemptId_ = 0;
    QString token_;
    QJsonObject user_;
    QByteArray avatarData_;
    QJsonArray repositories_;
    QJsonObject selectedRepository_;
    QJsonArray treeEntries_;
    QMap<QString, QJsonObject> treeEntryMap_;
    QSet<QString> selectedFiles_;
    QSet<QString> selectedFolders_;
    bool treeUpdating_ = false;
    QString downloadPath_;
    QString addonsPath_;
    QVariantList trackedAddons_;
    QSet<QString> trackerChecks_;
    QVariantMap updateRelease_;
    QString updateFile_;
    QString updatePhase_ = QStringLiteral("idle");
    QString gamePhase_ = QStringLiteral("idle");
    QString gameLaunchUrl_;
    QString gameRoot_;
    QString gameExecutable_;
    QStringList gameProcessNames_;
    QString gameMap_;
    QString gameMode_ = QStringLiteral("fullscreen");
    QString gameResolution_;
    qint64 gameLaunchStartedAt_ = 0;
    qint64 steamSeenAt_ = 0;
    qint64 gameLaunchLastAttempt_ = 0;
    int gameLaunchAttempts_ = 0;
    bool gamePollInProgress_ = false;
    int gameRequestId_ = 0;
    bool tutorialSeen_ = false;
    bool initialPlacementDone_ = false;
    bool githubCliPreparing_ = false;
    bool startupInitializing_ = true;

    QFrame* shell_ = nullptr;
    QFrame* titleBar_ = nullptr;
    QFrame* contentArea_ = nullptr;
    QWidget* sidebar_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QList<QPushButton*> navigation_;
    QPushButton* updateTitleButton_ = nullptr;
    QPushButton* minimizeButton_ = nullptr;
    QPushButton* maximizeButton_ = nullptr;
    QPushButton* closeButton_ = nullptr;
    QLabel* sidebarAvatar_ = nullptr;
    QLabel* sidebarUsername_ = nullptr;
    QLabel* sidebarAccountDetail_ = nullptr;
    QLabel* sidebarPath_ = nullptr;
    QLabel* mainStatus_ = nullptr;

    QFrame* welcomeOverlay_ = nullptr;
    QFrame* welcomeCard_ = nullptr;
    QLabel* welcomeTitle_ = nullptr;
    QLabel* welcomeStatus_ = nullptr;
    QFrame* welcomeSelectedPanel_ = nullptr;
    QLabel* welcomeSelectedCaption_ = nullptr;
    QLabel* welcomeSelectedPath_ = nullptr;
    QFrame* welcomeExpectedPanel_ = nullptr;
    QLabel* welcomeExpectedCaption_ = nullptr;
    QLabel* welcomeExpectedPath_ = nullptr;
    QPushButton* welcomeAddonsButton_ = nullptr;
    QPushButton* welcomeLoginButton_ = nullptr;
    QFrame* loadingOverlay_ = nullptr;
    QFrame* modalOverlay_ = nullptr;
    QLabel* loadingTitle_ = nullptr;
    QLabel* loadingDetail_ = nullptr;
    QProgressBar* loadingBar_ = nullptr;
    QLabel* modalTitle_ = nullptr;
    QLabel* modalMessage_ = nullptr;
    QLabel* modalCode_ = nullptr;
    QLabel* modalStatus_ = nullptr;
    QLabel* modalStep_ = nullptr;
    QVBoxLayout* modalActions_ = nullptr;
    QWidget* modalExtra_ = nullptr;

    QListWidget* repositoryList_ = nullptr;
    QLabel* repositoryCount_ = nullptr;
    QLabel* repositoryTitle_ = nullptr;
    QLabel* repositoryDescription_ = nullptr;
    QLabel* branchBadge_ = nullptr;
    QLineEdit* treeSearch_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QLabel* selectionCount_ = nullptr;
    QLabel* selectionDetail_ = nullptr;
    QPushButton* downloadButton_ = nullptr;
    QPushButton* trackButton_ = nullptr;
    QPushButton* repoRefreshButton_ = nullptr;
    QPushButton* selectAllButton_ = nullptr;
    QPushButton* clearSelectionButton_ = nullptr;
    QProgressBar* downloadProgress_ = nullptr;

    QListWidget* trackedList_ = nullptr;
    QLabel* trackedStatus_ = nullptr;
    QPushButton* trackedCheckButton_ = nullptr;
    QPushButton* trackedUpdateButton_ = nullptr;
    QPushButton* trackedRemoveButton_ = nullptr;

    QLineEdit* gamePathEdit_ = nullptr;
    QComboBox* gameModeCombo_ = nullptr;
    QComboBox* gameResolutionCombo_ = nullptr;
    QLineEdit* gameMapEdit_ = nullptr;
    QLabel* gameInstallStatus_ = nullptr;
    QLabel* gameMapHint_ = nullptr;
    QLabel* gameStatus_ = nullptr;
    QPushButton* gameLaunchButton_ = nullptr;
    QCompleter* gameMapCompleter_ = nullptr;

    QLineEdit* settingsPathEdit_ = nullptr;
    QLabel* settingsAccount_ = nullptr;
    QPushButton* settingsLoginButton_ = nullptr;
    QPushButton* settingsLogoutButton_ = nullptr;
    QLabel* updateVersionLabel_ = nullptr;
    QLabel* updateStatusLabel_ = nullptr;
    QLabel* updateDetailLabel_ = nullptr;
    QProgressBar* updateProgressBar_ = nullptr;
    QPushButton* updateCheckButton_ = nullptr;
    QPushButton* updateActionButton_ = nullptr;
};
