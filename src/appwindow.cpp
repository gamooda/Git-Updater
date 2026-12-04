#include "appwindow.h"

#include "backend.h"
#include "gamemanager.h"
#include "iconfactory.h"
#include "authlog.h"

#include <QApplication>
#include <QByteArray>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColor>
#include <QComboBox>
#include <QCompleter>
#include <QDateTime>
#include <QElapsedTimer>
#include <QSysInfo>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QClipboard>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QScreen>
#include <QMetaObject>
#include <QCoreApplication>
#include <QStringListModel>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyle>
#include <QSizePolicy>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QWidget>
#include <QTimer>
#include <QUrl>
#include <QtMath>
#include <QRegularExpression>
#include <QFile>
#include <QIcon>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <stdexcept>

namespace {

constexpr int PageGame = 0;
constexpr int PageTracked = 1;
constexpr int PageRepository = 2;
constexpr int PageSettings = 3;
constexpr int PathRole = Qt::UserRole;
constexpr int FolderRole = Qt::UserRole + 1;

QColor green()
{
    return QColor(QStringLiteral("#3fb950"));
}

QVariantMap jsonToMap(const QJsonObject& object)
{
    return object.toVariantMap();
}

QVariantMap qmapToVariant(const QMap<QString, QString>& source)
{
    QVariantMap result;
    for (auto it = source.cbegin(); it != source.cend(); ++it)
        result.insert(it.key(), it.value());
    return result;
}

QMap<QString, QString> variantToQMap(const QVariant& source)
{
    QMap<QString, QString> result;
    const QVariantMap map = source.toMap();
    for (auto it = map.cbegin(); it != map.cend(); ++it)
        result.insert(it.key(), it.value().toString());
    return result;
}

QStringList variantStringList(const QVariant& source)
{
    QStringList result;
    for (const QVariant& value : source.toList())
        result.push_back(value.toString());
    return result;
}

QVariantMap makeError(const QString& message)
{
    return {{QStringLiteral("_error"), message}};
}

void appendAuthLog(const QString& message)
{
    AuthLog::write(message);
}

bool isAuthenticationRequiredError(const QString& error)
{
    const QString normalized = error.toLower();
    return normalized.contains(QStringLiteral("not logged in"))
        || normalized.contains(QStringLiteral("not logged into"))
        || normalized.contains(QStringLiteral("not authenticated"))
        || normalized.contains(QStringLiteral("authentication required"))
        || normalized.contains(QStringLiteral("github отклонил авторизацию"))
        || normalized.contains(QStringLiteral("не подтвердил сохранённую авторизацию"))
        || normalized.contains(QStringLiteral("401"));
}

bool isCustomMaximized(const QWidget* window)
{
    return window && window->property("gitUpdaterMaximized").toBool();
}

void updateMaximizeButtonIcon(QWidget* window)
{
    if (!window)
        return;
    QPushButton* button = nullptr;
    const auto buttons = window->findChildren<QPushButton*>();
    for (QPushButton* candidate : buttons) {
        if (candidate->property("gitUpdaterMaximizeControl").toBool()) {
            button = candidate;
            break;
        }
    }
    if (!button)
        return;
    const QString iconName = isCustomMaximized(window) ? QStringLiteral("restore") : QStringLiteral("maximize");
    button->setIcon(IconFactory::icon(iconName, QColor("#8b949e"), 14));
}

void toggleCustomMaximized(QWidget* window)
{
    if (!window)
        return;
    if (isCustomMaximized(window)) {
        QRect normal = window->property("gitUpdaterNormalGeometry").toRect();
        QScreen* screen = normal.isValid() ? QGuiApplication::screenAt(normal.center())
                                           : QGuiApplication::screenAt(window->frameGeometry().center());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        window->setProperty("gitUpdaterMaximized", false);
        if (screen) {
            const QRect available = screen->availableGeometry();
            if (!normal.isValid()) {
                const QSize size(qMin(1140, qMax(360, available.width() - 40)),
                                 qMin(760, qMax(420, available.height() - 60)));
                normal = QRect(QPoint(), size);
                normal.moveCenter(available.center());
            }
            normal.setWidth(qMin(normal.width(), available.width()));
            normal.setHeight(qMin(normal.height(), available.height()));
            normal.moveLeft(qBound(available.left(), normal.left(), available.right() - normal.width() + 1));
            normal.moveTop(qBound(available.top(), normal.top(), available.bottom() - normal.height() + 1));
            window->setGeometry(normal);
        } else if (normal.isValid()) {
            window->setGeometry(normal);
        }
    } else {
        QScreen* screen = QGuiApplication::screenAt(window->frameGeometry().center());
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        if (!screen)
            return;
        window->setProperty("gitUpdaterNormalGeometry", window->geometry());
        window->setProperty("gitUpdaterMaximized", true);
        window->setGeometry(screen->availableGeometry());
    }
    updateMaximizeButtonIcon(window);
}

QString formatSize(qint64 bytes)
{
    if (bytes < 1024)
        return QString::number(bytes) + QStringLiteral(" Б");
    if (bytes < 1024 * 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + QStringLiteral(" КБ");
    if (bytes < 1024LL * 1024LL * 1024LL)
        return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" МБ");
    return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 1) + QStringLiteral(" ГБ");
}

QPixmap avatarPixmap(const QByteArray& data, int size)
{
    QPixmap source;
    if (!data.isEmpty())
        source.loadFromData(data);
    if (source.isNull()) {
        source = QPixmap(size, size);
        source.fill(QColor(QStringLiteral("#21262d")));
        QPainter p(&source);
        p.setPen(QColor(QStringLiteral("#7ee787")));
        p.drawText(source.rect(), Qt::AlignCenter, QStringLiteral("G"));
    }
    source = source.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap result(size, size);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, source);
    return result;
}

class DragTitleBar final : public QFrame
{
public:
    explicit DragTitleBar(QWidget* parent = nullptr)
        : QFrame(parent)
    {
        setObjectName(QStringLiteral("titleBar"));
        setFixedHeight(46);
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && window()) {
            dragStartGlobal_ = event->globalPosition().toPoint();
            dragOffset_ = dragStartGlobal_ - window()->frameGeometry().topLeft();
            dragStartX_ = event->position().x();
            dragStartY_ = event->position().y();
            restoreOnDrag_ = isCustomMaximized(window());
            dragging_ = true;
            event->accept();
            return;
        }
        QFrame::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (dragging_ && window() && (event->buttons() & Qt::LeftButton)) {
            const QPoint global = event->globalPosition().toPoint();
            if (restoreOnDrag_) {
                if ((global - dragStartGlobal_).manhattanLength() < QApplication::startDragDistance()) {
                    event->accept();
                    return;
                }
                QRect normal = window()->property("gitUpdaterNormalGeometry").toRect();
                if (!normal.isValid())
                    normal = QRect(QPoint(), QSize(1140, 760));
                const qreal ratio = width() > 0 ? qBound<qreal>(0.0, dragStartX_ / width(), 1.0) : 0.5;
                const int verticalOffset = qRound(qBound<qreal>(0.0, dragStartY_, 23.0));
                normal.moveTopLeft(QPoint(global.x() - qRound(ratio * normal.width()), global.y() - verticalOffset));
                window()->setProperty("gitUpdaterMaximized", false);
                window()->setGeometry(normal);
                dragOffset_ = global - window()->frameGeometry().topLeft();
                restoreOnDrag_ = false;
                updateMaximizeButtonIcon(window());
                event->accept();
                return;
            }
            if (!isCustomMaximized(window())) {
                window()->move(global - dragOffset_);
                event->accept();
                return;
            }
        }
        QFrame::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        dragging_ = false;
        restoreOnDrag_ = false;
        QFrame::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && window()) {
            toggleCustomMaximized(window());
            event->accept();
            return;
        }
        QFrame::mouseDoubleClickEvent(event);
    }

private:
    QPoint dragOffset_;
    QPoint dragStartGlobal_;
    qreal dragStartX_ = 0.0;
    qreal dragStartY_ = 0.0;
    bool dragging_ = false;
    bool restoreOnDrag_ = false;
};

class PathDisplayEdit final : public QLineEdit
{
public:
    explicit PathDisplayEdit(QWidget* parent = nullptr)
        : QLineEdit(parent)
    {
        setReadOnly(true);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::ArrowCursor);
        setDragEnabled(false);
        setContextMenuPolicy(Qt::NoContextMenu);
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        event->accept();
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        event->accept();
    }
};

}

AppWindow::AppWindow(QWidget* parent)
    : QMainWindow(parent),
      settings_(QStringLiteral("Gamoda"), QStringLiteral("Git-Updater"))
{
    appendAuthLog(QStringLiteral("========== APPLICATION START =========="));
    appendAuthLog(QStringLiteral("Version=%1 | Executable=%2 | ApplicationDir=%3 | WorkingDir=%4 | Qt=%5 | OS=%6 | CPU=%7 | Log=%8")
                      .arg(QCoreApplication::applicationVersion(),
                           QCoreApplication::applicationFilePath(),
                           QCoreApplication::applicationDirPath(),
                           QDir::currentPath(),
                           QString::fromLatin1(qVersion()),
                           QSysInfo::prettyProductName(),
                           QSysInfo::currentCpuArchitecture(),
                           AuthLog::filePath()));
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(QStringLiteral("Git-Updater"));
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    QSize initialSize(1140, 760);
    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        const QSize available = screen->availableGeometry().size();
        initialSize.setWidth(qMin(1140, qMax(360, available.width() - 40)));
        initialSize.setHeight(qMin(760, qMax(420, available.height() - 60)));
    }
    setMinimumSize(qMin(840, initialSize.width()), qMin(560, initialSize.height()));
    resize(initialSize);

    addonsPath_ = settings_.value(QStringLiteral("gmod_addons_path")).toString();
    gameMap_ = settings_.value(QStringLiteral("gmod_map"), QStringLiteral("gm_construct")).toString();
    gameMode_ = settings_.value(QStringLiteral("gmod_display_mode"), QStringLiteral("fullscreen")).toString();
    gameResolution_ = settings_.value(QStringLiteral("gmod_resolution")).toString();
    tutorialSeen_ = settings_.value(QStringLiteral("tutorial_seen"), false).toBool();

    buildUi();
    qApp->installEventFilter(this);

    downloadPath_ = settings_.value(QStringLiteral("download_path")).toString();
    if (downloadPath_.isEmpty() || !QFileInfo(downloadPath_).isDir())
        downloadPath_ = Backend::downloadsDefaultPath();
    QDir().mkpath(downloadPath_);
    setDownloadFolder(downloadPath_);

    loadTrackedAddons();
    loginTimer_.setInterval(1200);
    connect(&loginTimer_, &QTimer::timeout, this, &AppWindow::checkLoginStatus);
    trackerTimer_.setInterval(300000);
    connect(&trackerTimer_, &QTimer::timeout, this, &AppWindow::checkTrackedUpdates);
    gameTimer_.setInterval(2200);
    connect(&gameTimer_, &QTimer::timeout, this, &AppWindow::pollGmodState);

#ifndef GIT_UPDATER_SCREENSHOT_MODE
    QTimer::singleShot(0, this, [this]() {
        initializeAuth();
        refreshGmodInstallation();
    });
    if (QCoreApplication::applicationFilePath().endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive))
        QTimer::singleShot(5000, this, &AppWindow::checkForUpdates);
#endif
}


#ifdef GIT_UPDATER_SCREENSHOT_MODE
void AppWindow::prepareDocumentationPreview()
{
    startupInitializing_ = false;
    token_ = QStringLiteral("documentation-preview-token");
    user_ = QJsonObject{
        {QStringLiteral("login"), QStringLiteral("gamooda")},
        {QStringLiteral("name"), QStringLiteral("Gamoda")}
    };
    sidebarUsername_->setText(QStringLiteral("gamooda"));
    setStatus(true, QStringLiteral("Подключён"));
    settingsAccount_->setText(QStringLiteral("gamooda · Подключено"));
    settingsLoginButton_->setEnabled(false);
    settingsLogoutButton_->setEnabled(true);

    const QString owner = QStringLiteral("gamooda");
    const auto makeRepository = [&owner](const QString& name, const QString& language, bool isPrivate, const QString& description) {
        return QJsonObject{
            {QStringLiteral("name"), name},
            {QStringLiteral("full_name"), owner + QLatin1Char('/') + name},
            {QStringLiteral("owner"), QJsonObject{{QStringLiteral("login"), owner}}},
            {QStringLiteral("language"), language},
            {QStringLiteral("private"), isPrivate},
            {QStringLiteral("description"), description},
            {QStringLiteral("default_branch"), QStringLiteral("main")},
            {QStringLiteral("html_url"), QStringLiteral("https://github.com/") + owner + QLatin1Char('/') + name}
        };
    };
    repositories_ = QJsonArray{
        makeRepository(QStringLiteral("Example-Addon"), QStringLiteral("Lua"), false,
                       QStringLiteral("Example Garry's Mod addon with a structured source tree.")),
        makeRepository(QStringLiteral("Addon-Toolkit"), QStringLiteral("C++"), true,
                       QStringLiteral("Reusable utilities for Garry's Mod addon development.")),
        makeRepository(QStringLiteral("Server-Config"), QStringLiteral("Lua"), true,
                       QStringLiteral("Configuration files for a dedicated server."))
    };
    populateRepositories();
    repositoryList_->blockSignals(true);
    repositoryList_->setCurrentRow(0);
    repositoryList_->blockSignals(false);

    selectedRepository_ = repositories_.at(0).toObject();
    repositoryTitle_->setText(selectedRepository_.value(QStringLiteral("full_name")).toString());
    repositoryDescription_->setText(selectedRepository_.value(QStringLiteral("description")).toString());
    branchBadge_->setText(QStringLiteral("BRANCH · main"));

    treeEntries_ = {};
    const auto addFolder = [this](const QString& path) {
        treeEntries_.append(QJsonObject{
            {QStringLiteral("path"), path},
            {QStringLiteral("type"), QStringLiteral("tree")}
        });
    };
    const auto addFile = [this](const QString& path, qint64 size) {
        treeEntries_.append(QJsonObject{
            {QStringLiteral("path"), path},
            {QStringLiteral("type"), QStringLiteral("blob")},
            {QStringLiteral("size"), size},
            {QStringLiteral("sha"), QStringLiteral("preview")}
        });
    };

    addFolder(QStringLiteral("lua/autorun"));
    addFolder(QStringLiteral("lua/autorun/client"));
    addFolder(QStringLiteral("lua/autorun/server"));
    addFolder(QStringLiteral("lua/entities"));
    addFolder(QStringLiteral("materials/example_addon"));
    addFolder(QStringLiteral("resource/fonts"));
    addFile(QStringLiteral("LICENSE"), 1080);
    addFile(QStringLiteral("README.md"), 3240);
    addFile(QStringLiteral("addon.json"), 860);
    addFile(QStringLiteral("lua/autorun/client/cl_hud.lua"), 4852);
    addFile(QStringLiteral("lua/autorun/client/cl_theme.lua"), 2036);
    addFile(QStringLiteral("lua/autorun/server/sv_core.lua"), 3170);
    addFile(QStringLiteral("lua/entities/sent_energy/cl_init.lua"), 1920);
    addFile(QStringLiteral("lua/entities/sent_energy/init.lua"), 2400);
    addFile(QStringLiteral("lua/entities/sent_energy/shared.lua"), 1170);
    addFile(QStringLiteral("materials/example_addon/beam.vmt"), 422);
    addFile(QStringLiteral("resource/fonts/Roboto.ttf"), 184320);

    treeEntryMap_.clear();
    for (const QJsonValue& value : treeEntries_) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("type")).toString() == QStringLiteral("blob"))
            treeEntryMap_.insert(entry.value(QStringLiteral("path")).toString(), entry);
    }
    populateTree();
    updateSelectionCount();
    selectionCount_->setText(QStringLiteral("Файлов в репозитории: %1").arg(treeEntryMap_.size()));
    selectionDetail_->setText(QStringLiteral("Выбери папку целиком или отдельные файлы"));
    mainStatus_->setText(QStringLiteral("GitHub: gamooda · Репозиториев: 3"));

    downloadPath_ = QStringLiteral("C:/Users/Gamoda/Downloads/Git-Updater");
    sidebarPath_->setText(downloadPath_);
    settingsPathEdit_->setText(downloadPath_);

    addonsPath_ = QStringLiteral("D:/SteamLibrary/steamapps/common/GarrysMod/garrysmod/addons");
    gamePathEdit_->setText(addonsPath_);
    gameExecutable_ = QStringLiteral("D:/SteamLibrary/steamapps/common/GarrysMod/hl2.exe");
    gameRoot_ = QStringLiteral("D:/SteamLibrary/steamapps/common/GarrysMod");
    gameInstallStatus_->setText(QStringLiteral("Установка Garry's Mod найдена."));
    gameStatus_->setText(QStringLiteral("Steam готов · Игра не запущена."));
    gameLaunchButton_->setEnabled(true);
    gameMapEdit_->setText(QStringLiteral("gm_construct"));
    gameMapCompleter_->setModel(new QStringListModel(
        QStringList{QStringLiteral("gm_construct"), QStringLiteral("gm_flatgrass"), QStringLiteral("gm_bigcity")},
        gameMapCompleter_));

    trackedAddons_.clear();
    trackedAddons_.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("example-addon|main|lua/autorun")},
        {QStringLiteral("repository"), QStringLiteral("gamooda/Example-Addon")},
        {QStringLiteral("branch"), QStringLiteral("main")},
        {QStringLiteral("folder"), QStringLiteral("lua/autorun")},
        {QStringLiteral("local_path"), QStringLiteral("D:/Games/GarrysMod/garrysmod/addons/Example-Addon")},
        {QStringLiteral("status"), QStringLiteral("Отслеживается")}
    });
    const QVariantMap pendingChanges{
        {QStringLiteral("added"), QStringList{QStringLiteral("cl_notifications.lua")}},
        {QStringLiteral("modified"), QStringList{QStringLiteral("sv_core.lua")}},
        {QStringLiteral("removed"), QStringList{}}
    };
    trackedAddons_.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("server-config|main|lua/")},
        {QStringLiteral("repository"), QStringLiteral("gamooda/Server-Config")},
        {QStringLiteral("branch"), QStringLiteral("main")},
        {QStringLiteral("folder"), QStringLiteral("lua")},
        {QStringLiteral("local_path"), QStringLiteral("D:/Games/GarrysMod/garrysmod/addons/Server-Config")},
        {QStringLiteral("pending"), QVariantMap{{QStringLiteral("changes"), pendingChanges}}}
    });
    refreshTrackedList();

    welcomeOverlay_->hide();
    loadingOverlay_->hide();
    modalOverlay_->hide();
    navigate(PageRepository);
    syncOverlays();
}
#endif

AppWindow::~AppWindow()
{
    qApp->removeEventFilter(this);
    loginTimer_.stop();
    trackerTimer_.stop();
    gameTimer_.stop();
    if (loginProcess_.state() != QProcess::NotRunning) {
        loginProcess_.terminate();
        if (!loginProcess_.waitForFinished(700))
            loginProcess_.kill();
    }
}

QLabel* AppWindow::makeLabel(const QString& text, const QString& objectName, bool wrap)
{
    auto* label = new QLabel(text);
    if (!objectName.isEmpty())
        label->setObjectName(objectName);
    label->setWordWrap(wrap);
    return label;
}

QPushButton* AppWindow::makeButton(const QString& text,
                                   const QString& objectName,
                                   const QString& iconName,
                                   const QColor& iconColor,
                                   int iconSize)
{
    auto* button = new QPushButton(text);
    button->setObjectName(objectName);
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::NoFocus);
    if (!iconName.isEmpty()) {
        button->setIcon(IconFactory::icon(iconName, iconColor, iconSize));
        button->setIconSize(QSize(iconSize, iconSize));
    }
    return button;
}

QFrame* AppWindow::makePanel(const QString& objectName)
{
    auto* panel = new QFrame;
    panel->setObjectName(objectName);
    return panel;
}


QWidget* AppWindow::buildSidebar()
{
    auto* sidebar = makePanel(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(238);
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(10, 12, 10, 12);
    layout->setSpacing(6);

    auto* brandIcon = makeLabel({}, QStringLiteral("brandIcon"));
    brandIcon->setFixedSize(52, 52);
    brandIcon->setAlignment(Qt::AlignCenter);
    brandIcon->setPixmap(IconFactory::pixmap(QStringLiteral("github"), Qt::white, 31));
    layout->addWidget(brandIcon, 0, Qt::AlignHCenter);
    auto* title = makeLabel(QStringLiteral("GIT-UPDATER"), QStringLiteral("brandTitle"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    auto* subtitle = makeLabel(QStringLiteral("GITHUB DOWNLOADER"), QStringLiteral("brandVersion"));
    subtitle->setAlignment(Qt::AlignCenter);
    layout->addWidget(subtitle);
    layout->addSpacing(12);
    layout->addWidget(makeLabel(QStringLiteral("РАБОЧЕЕ ПРОСТРАНСТВО"), QStringLiteral("sidebarCaption")));

    struct Nav { QString title; QString icon; int page; };
    const QList<Nav> items{
        {QStringLiteral("Запустить GMod"), QStringLiteral("play"), PageGame},
        {QStringLiteral("Отслеживаемые аддоны"), QStringLiteral("folder-check"), PageTracked},
        {QStringLiteral("Скачать из GitHub"), QStringLiteral("download"), PageRepository},
        {QStringLiteral("Настройки"), QStringLiteral("settings"), PageSettings}
    };
    for (const Nav& nav : items) {
        auto* item = makeButton(nav.title, QStringLiteral("navButton"), nav.icon, QColor("#8b949e"), 19);
        item->setCheckable(true);
        item->setFixedHeight(44);
        connect(item, &QPushButton::clicked, this, [this, page = nav.page]() { navigate(page); });
        layout->addWidget(item);
        navigation_.push_back(item);
    }
    layout->addStretch(1);

    auto* pathCard = makePanel(QStringLiteral("panel"));
    auto* pathLayout = new QVBoxLayout(pathCard);
    pathLayout->setContentsMargins(10, 9, 10, 9);
    pathLayout->setSpacing(5);
    pathLayout->addWidget(makeLabel(QStringLiteral("ПАПКА ЗАГРУЗОК"), QStringLiteral("sidebarCaption")));
    sidebarPath_ = makeLabel(QStringLiteral("Путь не выбран"), QStringLiteral("tinyMuted"), true);
    sidebarPath_->setMaximumHeight(34);
    pathLayout->addWidget(sidebarPath_);
    auto* changePath = makeButton(QStringLiteral("Изменить"), QStringLiteral("flatButton"), QStringLiteral("folder"), QColor("#8b949e"), 14);
    changePath->setFixedHeight(29);
    connect(changePath, &QPushButton::clicked, this, &AppWindow::chooseDownloadFolder);
    pathLayout->addWidget(changePath);
    layout->addWidget(pathCard);

    auto* account = makePanel(QStringLiteral("sidebarAccount"));
    auto* accountRow = new QHBoxLayout(account);
    accountRow->setContentsMargins(7, 6, 7, 6);
    accountRow->setSpacing(7);
    sidebarAvatar_ = makeLabel();
    sidebarAvatar_->setFixedSize(34, 34);
    sidebarAvatar_->setPixmap(avatarPixmap({}, 34));
    accountRow->addWidget(sidebarAvatar_);
    auto* accountText = new QVBoxLayout;
    accountText->setSpacing(2);
    sidebarUsername_ = makeLabel(QStringLiteral("Не подключён"), QStringLiteral("accountName"));
    sidebarAccountDetail_ = makeLabel(QStringLiteral("Не подключён"), QStringLiteral("accountDetail"));
    sidebarAccountDetail_->setProperty("connected", false);
    accountText->addWidget(sidebarUsername_);
    accountText->addWidget(sidebarAccountDetail_);
    accountRow->addLayout(accountText, 1);
    layout->addWidget(account);
    layout->addWidget(makeLabel(QStringLiteral("Git-Updater  v%1").arg(QCoreApplication::applicationVersion()), QStringLiteral("sidebarVersion")), 0, Qt::AlignCenter);
    return sidebar;
}

QWidget* AppWindow::buildGamePage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 17, 20, 17);
    layout->setSpacing(13);
    auto* heading = new QVBoxLayout;
    heading->setSpacing(4);
    heading->addWidget(makeLabel(QStringLiteral("Запуск Garry's Mod"), QStringLiteral("pageTitle")));
    heading->addWidget(makeLabel(QStringLiteral("Настрой параметры запуска и открывай карту сразу из Git-Updater."), QStringLiteral("pageSubtitle"), true));
    layout->addLayout(heading);

    auto* install = makePanel();
    auto* installBox = new QVBoxLayout(install);
    installBox->setContentsMargins(14, 13, 14, 13);
    installBox->setSpacing(8);
    installBox->addWidget(makeLabel(QStringLiteral("ПАПКА ИГРЫ"), QStringLiteral("sectionTitle")));
    auto* addonsHint = makeLabel(QStringLiteral("Путь к папке: GarrysMod/garrysmod/<span style='color:#7ee787;font-weight:800;'>addons</span>. Выбирай именно конечную папку addons."), QStringLiteral("pageSubtitle"), true);
    installBox->addWidget(addonsHint);
    auto* pathRow = new QHBoxLayout;
    gamePathEdit_ = new PathDisplayEdit;
    gamePathEdit_->setReadOnly(true);
    gamePathEdit_->setPlaceholderText(QStringLiteral("Путь к .../garrysmod/addons"));
    pathRow->addWidget(gamePathEdit_, 1);
    auto* choose = makeButton(QStringLiteral("Выбрать addons"), QStringLiteral("softButton"), QStringLiteral("folder"), QColor("#c9d1d9"), 14);
    connect(choose, &QPushButton::clicked, this, &AppWindow::chooseGmodFolder);
    pathRow->addWidget(choose);
    installBox->addLayout(pathRow);
    gameInstallStatus_ = makeLabel(QStringLiteral("Папка игры не выбрана."), QStringLiteral("tinyMuted"), true);
    installBox->addWidget(gameInstallStatus_);
    layout->addWidget(install);

    auto* options = makePanel();
    auto* optionsBox = new QVBoxLayout(options);
    optionsBox->setContentsMargins(14, 13, 14, 13);
    optionsBox->setSpacing(10);
    optionsBox->addWidget(makeLabel(QStringLiteral("ПАРАМЕТРЫ ЗАПУСКА"), QStringLiteral("sectionTitle")));
    auto* optionsRow = new QHBoxLayout;
    auto* modeBox = new QVBoxLayout;
    modeBox->setSpacing(5);
    modeBox->addWidget(makeLabel(QStringLiteral("РЕЖИМ ОКНА"), QStringLiteral("tinyMuted")));
    gameModeCombo_ = new QComboBox;
    gameModeCombo_->setObjectName(QStringLiteral("gmodCombo"));
    gameModeCombo_->addItem(QStringLiteral("Полноэкранный"), QStringLiteral("fullscreen"));
    gameModeCombo_->addItem(QStringLiteral("Оконный"), QStringLiteral("windowed"));
    gameModeCombo_->setCurrentIndex(qMax(0, gameModeCombo_->findData(gameMode_)));
    modeBox->addWidget(gameModeCombo_);
    optionsRow->addLayout(modeBox, 1);
    auto* resolutionBox = new QVBoxLayout;
    resolutionBox->setSpacing(5);
    resolutionBox->addWidget(makeLabel(QStringLiteral("РАЗРЕШЕНИЕ"), QStringLiteral("tinyMuted")));
    gameResolutionCombo_ = new QComboBox;
    gameResolutionCombo_->setObjectName(QStringLiteral("gmodCombo"));
    gameResolutionCombo_->addItem(QStringLiteral("Автоматически"), QString());
    const QStringList resolutions{QStringLiteral("1280x720"), QStringLiteral("1366x768"), QStringLiteral("1600x900"), QStringLiteral("1920x1080"), QStringLiteral("2560x1440")};
    for (const QString& value : resolutions)
        gameResolutionCombo_->addItem(value, value);
    gameResolutionCombo_->setCurrentIndex(qMax(0, gameResolutionCombo_->findData(gameResolution_)));
    resolutionBox->addWidget(gameResolutionCombo_);
    optionsRow->addLayout(resolutionBox, 1);
    optionsBox->addLayout(optionsRow);

    auto* mapBox = new QVBoxLayout;
    mapBox->setSpacing(5);
    mapBox->addWidget(makeLabel(QStringLiteral("КАРТА"), QStringLiteral("tinyMuted")));
    gameMapEdit_ = new QLineEdit;
    gameMapEdit_->setObjectName(QStringLiteral("gmodMapEdit"));
    gameMapEdit_->setPlaceholderText(QStringLiteral("Начни вводить название карты..."));
    gameMapEdit_->setText(gameMap_);
    mapBox->addWidget(gameMapEdit_);
    gameMapHint_ = makeLabel(QStringLiteral("Список .bsp появится после выбора папки addons."), QStringLiteral("tinyMuted"));
    mapBox->addWidget(gameMapHint_);
    gameMapCompleter_ = new QCompleter(QStringList{}, this);
    gameMapCompleter_->setCaseSensitivity(Qt::CaseInsensitive);
    gameMapCompleter_->setFilterMode(Qt::MatchStartsWith);
    gameMapCompleter_->setCompletionMode(QCompleter::PopupCompletion);
    gameMapCompleter_->popup()->setObjectName(QStringLiteral("gmodMapSuggestions"));
    gameMapCompleter_->popup()->setStyleSheet(QStringLiteral("QAbstractItemView { color: #e6edf3; background: #161b22; border: 1px solid #3d444d; selection-background-color: #214d36; selection-color: #ffffff; padding: 5px; outline: none; }"));
    gameMapEdit_->setCompleter(gameMapCompleter_);
    optionsBox->addLayout(mapBox);
    layout->addWidget(options);

    layout->addWidget(makeLabel(QStringLiteral("Если Steam закрыт, сначала откроется клиент, затем запустится Garry's Mod. Во время запуска кнопка блокируется; при обнаружении уже работающей игры повторный запуск запрещён."), QStringLiteral("pageSubtitle"), true));
    auto* actions = new QHBoxLayout;
    actions->addStretch(1);
    gameLaunchButton_ = makeButton(QStringLiteral("ЗАПУСТИТЬ GARRY'S MOD"), QStringLiteral("gameLaunchButton"));
    gameLaunchButton_->setMinimumWidth(265);
    gameLaunchButton_->setMinimumHeight(44);
    gameLaunchButton_->setEnabled(false);
    connect(gameLaunchButton_, &QPushButton::clicked, this, &AppWindow::launchGmod);
    actions->addWidget(gameLaunchButton_);
    layout->addLayout(actions);
    gameStatus_ = makeLabel(QStringLiteral("Сначала укажи папку addons установленной игры."), QStringLiteral("tinyMuted"), true);
    layout->addWidget(gameStatus_);
    layout->addStretch(1);
    connect(gameMapEdit_, &QLineEdit::textChanged, this, &AppWindow::saveGmodPreferences);
    connect(gameModeCombo_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() { saveGmodPreferences(); });
    connect(gameResolutionCombo_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() { saveGmodPreferences(); });
    return page;
}

QWidget* AppWindow::buildTrackedPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 17, 20, 17);
    layout->setSpacing(13);
    auto* heading = new QVBoxLayout;
    heading->setSpacing(4);
    heading->addWidget(makeLabel(QStringLiteral("Отслеживаемые аддоны"), QStringLiteral("pageTitle")));
    heading->addWidget(makeLabel(QStringLiteral("Закрепи папку из репозитория. Git-Updater будет проверять её изменения и спрашивать разрешение перед обновлением."), QStringLiteral("pageSubtitle"), true));
    layout->addLayout(heading);

    auto* panel = makePanel();
    auto* box = new QVBoxLayout(panel);
    box->setContentsMargins(13, 13, 13, 13);
    box->setSpacing(10);
    auto* toolbar = new QHBoxLayout;
    toolbar->addWidget(makeLabel(QStringLiteral("ЗАКРЕПЛЁННЫЕ ПАПКИ"), QStringLiteral("sectionTitle")));
    toolbar->addStretch(1);
    trackedCheckButton_ = makeButton(QStringLiteral("Проверить сейчас"), QStringLiteral("softButton"), QStringLiteral("refresh"), QColor("#c9d1d9"), 14);
    connect(trackedCheckButton_, &QPushButton::clicked, this, &AppWindow::checkTrackedUpdates);
    toolbar->addWidget(trackedCheckButton_);
    trackedUpdateButton_ = makeButton(QStringLiteral("Подтвердить обновление"), QStringLiteral("primaryButton"), QStringLiteral("download"), Qt::white, 14);
    trackedUpdateButton_->setEnabled(false);
    connect(trackedUpdateButton_, &QPushButton::clicked, this, [this]() { const auto tracker = selectedTracker(); applyTrackedUpdate(tracker.value(QStringLiteral("id")).toString()); });
    toolbar->addWidget(trackedUpdateButton_);
    trackedRemoveButton_ = makeButton(QStringLiteral("Открепить"), QStringLiteral("flatButton"), QStringLiteral("close"), QColor("#8b949e"), 14);
    trackedRemoveButton_->setEnabled(false);
    connect(trackedRemoveButton_, &QPushButton::clicked, this, &AppWindow::removeSelectedTracker);
    toolbar->addWidget(trackedRemoveButton_);
    box->addLayout(toolbar);
    trackedList_ = new QListWidget;
    trackedList_->setSelectionMode(QAbstractItemView::SingleSelection);
    trackedList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    trackedList_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    trackedList_->verticalScrollBar()->setSingleStep(20);
    trackedList_->horizontalScrollBar()->setSingleStep(24);
    connect(trackedList_, &QListWidget::currentRowChanged, this, [this]() { updateTrackerActions(); });
    box->addWidget(trackedList_, 1);
    trackedStatus_ = makeLabel(QStringLiteral("Пока нет отслеживаемых папок. Выбери папку в режиме скачивания и нажми «Отслеживать папку»."), QStringLiteral("tinyMuted"), true);
    box->addWidget(trackedStatus_);
    box->addWidget(makeLabel(QStringLiteral("Проверка выполняется раз в 5 минут. Новые и изменённые файлы загружаются только после подтверждения. Удалённые в GitHub файлы автоматически не удаляются с компьютера."), QStringLiteral("pageSubtitle"), true));
    layout->addWidget(panel, 1);
    return page;
}

QWidget* AppWindow::buildRepositoryPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 17, 20, 17);
    layout->setSpacing(13);
    auto* heading = new QVBoxLayout;
    heading->setSpacing(4);
    heading->addWidget(makeLabel(QStringLiteral("Скачать из GitHub"), QStringLiteral("pageTitle")));
    heading->addWidget(makeLabel(QStringLiteral("Выбирай любые файлы или папки из доступных репозиториев и сохраняй их на компьютер."), QStringLiteral("pageSubtitle"), true));
    layout->addLayout(heading);

    auto* content = new QHBoxLayout;
    content->setSpacing(12);
    auto* repoPanel = makePanel();
    repoPanel->setFixedWidth(302);
    auto* repoLayout = new QVBoxLayout(repoPanel);
    repoLayout->setContentsMargins(12, 12, 12, 12);
    repoLayout->setSpacing(9);
    auto* repoTop = new QHBoxLayout;
    repoTop->addWidget(makeLabel(QStringLiteral("РЕПОЗИТОРИИ"), QStringLiteral("sectionTitle")));
    repoTop->addStretch(1);
    repositoryCount_ = makeLabel(QStringLiteral("0"), QStringLiteral("greenBadge"));
    repoTop->addWidget(repositoryCount_);
    repoRefreshButton_ = makeButton({}, QStringLiteral("flatButton"), QStringLiteral("refresh"), QColor("#8b949e"), 16);
    repoRefreshButton_->setFixedSize(30, 29);
    repoRefreshButton_->setToolTip(QStringLiteral("Обновить список репозиториев"));
    connect(repoRefreshButton_, &QPushButton::clicked, this, &AppWindow::refreshRepositories);
    repoTop->addWidget(repoRefreshButton_);
    repoLayout->addLayout(repoTop);
    repositoryList_ = new QListWidget;
    repositoryList_->setSelectionMode(QAbstractItemView::SingleSelection);
    repositoryList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    repositoryList_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    repositoryList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    repositoryList_->setTextElideMode(Qt::ElideRight);
    repositoryList_->verticalScrollBar()->setSingleStep(20);
    connect(repositoryList_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0 || row >= repositories_.size())
            return;
        selectRepository(repositories_[row].toObject());
    });
    repoLayout->addWidget(repositoryList_, 1);
    repoLayout->addWidget(makeLabel(QStringLiteral("Только доступные аккаунту проекты"), QStringLiteral("tinyMuted")));
    content->addWidget(repoPanel);

    auto* filePanel = makePanel();
    auto* fileLayout = new QVBoxLayout(filePanel);
    fileLayout->setContentsMargins(13, 12, 13, 12);
    fileLayout->setSpacing(9);
    auto* fileHeader = new QHBoxLayout;
    auto* repoNameBox = new QVBoxLayout;
    repoNameBox->setSpacing(3);
    repositoryTitle_ = makeLabel(QStringLiteral("Выбери репозиторий"), QStringLiteral("sectionTitle"));
    repositoryDescription_ = makeLabel(QStringLiteral("Структура выбранного проекта появится здесь."), QStringLiteral("pageSubtitle"), true);
    repositoryDescription_->setMaximumHeight(34);
    repoNameBox->addWidget(repositoryTitle_);
    repoNameBox->addWidget(repositoryDescription_);
    fileHeader->addLayout(repoNameBox, 1);
    branchBadge_ = makeLabel(QStringLiteral("BRANCH —"), QStringLiteral("greenBadge"));
    fileHeader->addWidget(branchBadge_, 0, Qt::AlignTop);
    auto* openRepo = makeButton({}, QStringLiteral("flatButton"), QStringLiteral("external"), QColor("#8b949e"), 16);
    openRepo->setFixedSize(30, 29);
    openRepo->setToolTip(QStringLiteral("Открыть репозиторий на GitHub"));
    connect(openRepo, &QPushButton::clicked, this, [this]() {
        const QString url = selectedRepository_.value(QStringLiteral("html_url")).toString();
        if (!url.isEmpty())
            QDesktopServices::openUrl(QUrl(url));
    });
    fileHeader->addWidget(openRepo);
    fileLayout->addLayout(fileHeader);

    auto* toolbar = new QHBoxLayout;
    treeSearch_ = new QLineEdit;
    treeSearch_->setPlaceholderText(QStringLiteral("Поиск файлов и папок..."));
    treeSearch_->setClearButtonEnabled(true);
    connect(treeSearch_, &QLineEdit::textChanged, this, &AppWindow::filterTree);
    toolbar->addWidget(treeSearch_, 1);
    selectAllButton_ = makeButton(QStringLiteral("Выбрать всё"), QStringLiteral("flatButton"), QStringLiteral("check-all"), QColor("#8b949e"), 14);
    connect(selectAllButton_, &QPushButton::clicked, this, &AppWindow::selectAllFiles);
    toolbar->addWidget(selectAllButton_);
    clearSelectionButton_ = makeButton(QStringLiteral("Сбросить"), QStringLiteral("flatButton"), QStringLiteral("close"), QColor("#8b949e"), 14);
    connect(clearSelectionButton_, &QPushButton::clicked, this, &AppWindow::clearSelection);
    toolbar->addWidget(clearSelectionButton_);
    fileLayout->addLayout(toolbar);

    tree_ = new QTreeWidget;
    tree_->setObjectName(QStringLiteral("repositoryTree"));
    tree_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    tree_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    tree_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tree_->setTextElideMode(Qt::ElideRight);
    tree_->verticalScrollBar()->setSingleStep(20);
    tree_->setColumnCount(3);
    tree_->setHeaderLabels({QStringLiteral("ФАЙЛЫ И ПАПКИ"), QStringLiteral("ТИП"), QStringLiteral("РАЗМЕР")});
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tree_->setAlternatingRowColors(true);
    tree_->setUniformRowHeights(true);
    connect(tree_, &QTreeWidget::itemChanged, this, &AppWindow::onTreeItemChanged);
    fileLayout->addWidget(tree_, 1);
    content->addWidget(filePanel, 1);
    layout->addLayout(content, 1);

    auto* installBar = makePanel(QStringLiteral("installBar"));
    auto* installLayout = new QHBoxLayout(installBar);
    installLayout->setContentsMargins(13, 9, 13, 9);
    installLayout->setSpacing(10);
    auto* selection = new QVBoxLayout;
    selection->setSpacing(2);
    selectionCount_ = makeLabel(QStringLiteral("Файлы не выбраны"), QStringLiteral("sectionTitle"));
    selectionDetail_ = makeLabel(QStringLiteral("Отметь папку или отдельные файлы в дереве"), QStringLiteral("tinyMuted"));
    selection->addWidget(selectionCount_);
    selection->addWidget(selectionDetail_);
    installLayout->addLayout(selection, 1);
    downloadProgress_ = new QProgressBar;
    downloadProgress_->setFixedWidth(150);
    downloadProgress_->setTextVisible(false);
    downloadProgress_->hide();
    installLayout->addWidget(downloadProgress_);
    trackButton_ = makeButton(QStringLiteral("Отслеживать папку"), QStringLiteral("softButton"), QStringLiteral("folder-check"), QColor("#c9d1d9"), 15);
    trackButton_->setEnabled(false);
    connect(trackButton_, &QPushButton::clicked, this, &AppWindow::trackSelectedFolder);
    installLayout->addWidget(trackButton_);
    downloadButton_ = makeButton(QStringLiteral("Скачать выбранное"), QStringLiteral("primaryButton"), QStringLiteral("download"), Qt::white, 16);
    downloadButton_->setMinimumWidth(190);
    downloadButton_->setEnabled(false);
    connect(downloadButton_, &QPushButton::clicked, this, &AppWindow::downloadSelected);
    installLayout->addWidget(downloadButton_);
    layout->addWidget(installBar);
    mainStatus_ = makeLabel(QStringLiteral("Подключи GitHub, чтобы загрузить список репозиториев."), QStringLiteral("tinyMuted"), true);
    layout->addWidget(mainStatus_);
    return page;
}

QWidget* AppWindow::buildSettingsPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 17, 20, 17);
    layout->setSpacing(14);
    auto* heading = new QVBoxLayout;
    heading->setSpacing(4);
    heading->addWidget(makeLabel(QStringLiteral("Настройки"), QStringLiteral("pageTitle")));
    heading->addWidget(makeLabel(QStringLiteral("Основные параметры Git-Updater."), QStringLiteral("pageSubtitle"), true));
    layout->addLayout(heading);

    auto* pathPanel = makePanel();
    auto* pathBox = new QVBoxLayout(pathPanel);
    pathBox->setContentsMargins(15, 14, 15, 14);
    pathBox->setSpacing(9);
    pathBox->addWidget(makeLabel(QStringLiteral("ПАПКА ЗАГРУЗОК"), QStringLiteral("sectionTitle")));
    pathBox->addWidget(makeLabel(QStringLiteral("Папка, в которую сохраняются выбранные файлы и папки из GitHub."), QStringLiteral("pageSubtitle"), true));
    settingsPathEdit_ = new PathDisplayEdit;
    settingsPathEdit_->setReadOnly(true);
    pathBox->addWidget(settingsPathEdit_);
    auto* pathActions = new QHBoxLayout;
    pathActions->addStretch(1);
    auto* choose = makeButton(QStringLiteral("Выбрать папку"), QStringLiteral("softButton"), QStringLiteral("folder"), QColor("#c9d1d9"), 15);
    connect(choose, &QPushButton::clicked, this, &AppWindow::chooseDownloadFolder);
    pathActions->addWidget(choose);
    pathBox->addLayout(pathActions);
    layout->addWidget(pathPanel);

    auto* authPanel = makePanel();
    auto* authBox = new QVBoxLayout(authPanel);
    authBox->setContentsMargins(15, 14, 15, 14);
    authBox->setSpacing(9);
    authBox->addWidget(makeLabel(QStringLiteral("АККАУНТ GITHUB"), QStringLiteral("sectionTitle")));
    authBox->addWidget(makeLabel(QStringLiteral("Авторизация выполняется официальным GitHub CLI через браузер. При первом подключении он скачивается автоматически; учётные данные хранятся CLI."), QStringLiteral("pageSubtitle"), true));
    settingsAccount_ = makeLabel(QStringLiteral("Не подключён"), QStringLiteral("muted"));
    authBox->addWidget(settingsAccount_);
    auto* authActions = new QHBoxLayout;
    authActions->addStretch(1);
    settingsLoginButton_ = makeButton(QStringLiteral("Подключить GitHub"), QStringLiteral("primaryButton"), QStringLiteral("login"), Qt::white, 15);
    connect(settingsLoginButton_, &QPushButton::clicked, this, &AppWindow::startLogin);
    authActions->addWidget(settingsLoginButton_);
    settingsLogoutButton_ = makeButton(QStringLiteral("Отключить"), QStringLiteral("flatButton"), QStringLiteral("logout"), QColor("#8b949e"), 15);
    connect(settingsLogoutButton_, &QPushButton::clicked, this, [this]() {
        if (user_.isEmpty())
            return;
        showConfirm(QStringLiteral("Отключить GitHub"), QStringLiteral("Завершить сохранённую авторизацию GitHub на этом компьютере?"), [this]() {
            QString error;
            if (!Backend::githubLogout(user_.value(QStringLiteral("login")).toString(), &error)) {
                showNotice(QStringLiteral("Ошибка отключения"), error);
                return;
            }
            user_ = {};
            token_.clear();
            repositories_ = {};
            selectedRepository_ = {};
            repositoryList_->clear();
            tree_->clear();
            trackerTimer_.stop();
            setStatus(false);
            sidebarUsername_->setText(QStringLiteral("Не подключён"));
            sidebarAvatar_->setPixmap(avatarPixmap({}, 34));
            settingsAccount_->setText(QStringLiteral("Не подключён"));
            settingsLoginButton_->setEnabled(true);
            settingsLogoutButton_->setEnabled(false);
            updateWelcomeFlow();
            showNotice(QStringLiteral("GitHub отключён"), QStringLiteral("Сеанс завершён. Локальные настройки и отслеживаемые папки сохранены."));
        }, QStringLiteral("Отключить"));
    });
    settingsLogoutButton_->setEnabled(false);
    authActions->addWidget(settingsLogoutButton_);
    authBox->addLayout(authActions);
    layout->addWidget(authPanel);

    auto* updatePanel = makePanel();
    auto* updateBox = new QVBoxLayout(updatePanel);
    updateBox->setContentsMargins(15, 14, 15, 14);
    updateBox->setSpacing(9);
    updateBox->addWidget(makeLabel(QStringLiteral("ОБНОВЛЕНИЕ ПРИЛОЖЕНИЯ"), QStringLiteral("sectionTitle")));
    updateVersionLabel_ = makeLabel(
        QStringLiteral("Установлена версия v%1").arg(QCoreApplication::applicationVersion()),
        QStringLiteral("pageSubtitle"));
    updateBox->addWidget(updateVersionLabel_);
    updateStatusLabel_ = makeLabel(QStringLiteral("Проверяй обновления GitHub одной кнопкой."), QStringLiteral("muted"), true);
    updateBox->addWidget(updateStatusLabel_);
    updateProgressBar_ = new QProgressBar;
    updateProgressBar_->setRange(0, 100);
    updateProgressBar_->setTextVisible(false);
    updateProgressBar_->hide();
    updateBox->addWidget(updateProgressBar_);
    updateDetailLabel_ = makeLabel({}, QStringLiteral("tinyMuted"), true);
    updateBox->addWidget(updateDetailLabel_);
    auto* updateActions = new QHBoxLayout;
    updateActions->addStretch(1);
    updateCheckButton_ = makeButton(QStringLiteral("Проверить обновления"), QStringLiteral("softButton"), QStringLiteral("refresh"), QColor("#c9d1d9"), 15);
    connect(updateCheckButton_, &QPushButton::clicked, this, &AppWindow::checkForUpdates);
    updateActions->addWidget(updateCheckButton_);
    updateActionButton_ = makeButton(QStringLiteral("Скачать обновление"), QStringLiteral("primaryButton"), QStringLiteral("download"), Qt::white, 15);
    updateActionButton_->setEnabled(false);
    connect(updateActionButton_, &QPushButton::clicked, this, [this]() {
        if (updatePhase_ == QStringLiteral("available"))
            downloadAppUpdate();
        else if (updatePhase_ == QStringLiteral("downloaded"))
            applyAppUpdate();
    });
    updateActions->addWidget(updateActionButton_);
    updateBox->addLayout(updateActions);
    layout->addWidget(updatePanel);
    layout->addStretch(1);
    return page;
}

void AppWindow::buildUi()
{
    auto* shell = makePanel(QStringLiteral("shell"));
    shell_ = shell;
    setCentralWidget(shell_);
    auto* outer = new QVBoxLayout(shell);
    outer->setContentsMargins(1, 1, 1, 1);
    outer->setSpacing(0);
    auto* title = new DragTitleBar;
    titleBar_ = title;
    title->setFixedHeight(46);
    auto* titleRow = new QHBoxLayout(title);
    titleRow->setContentsMargins(14, 0, 8, 0);
    titleRow->setSpacing(9);
    titleRow->addStretch(1);
    updateTitleButton_ = makeButton(QStringLiteral("Обновление"), QStringLiteral("updateButton"), QStringLiteral("download"), Qt::white, 14);
    updateTitleButton_->hide();
    connect(updateTitleButton_, &QPushButton::clicked, this, [this]() { navigate(PageSettings); checkForUpdates(); });
    titleRow->addWidget(updateTitleButton_);
    minimizeButton_ = makeButton({}, QStringLiteral("windowControl"), QStringLiteral("minimize"), QColor("#8b949e"), 15);
    minimizeButton_->setFixedSize(31, 29);
    connect(minimizeButton_, &QPushButton::clicked, this, &QWidget::showMinimized);
    titleRow->addWidget(minimizeButton_);
    maximizeButton_ = makeButton({}, QStringLiteral("windowControl"), QStringLiteral("maximize"), QColor("#8b949e"), 14);
    maximizeButton_->setProperty("gitUpdaterMaximizeControl", true);
    maximizeButton_->setFixedSize(31, 29);
    connect(maximizeButton_, &QPushButton::clicked, this, [this]() {
        toggleCustomMaximized(this);
    });
    titleRow->addWidget(maximizeButton_);
    closeButton_ = makeButton({}, QStringLiteral("windowClose"), QStringLiteral("close"), QColor("#8b949e"), 15);
    closeButton_->setFixedSize(31, 29);
    connect(closeButton_, &QPushButton::clicked, this, &QWidget::close);
    titleRow->addWidget(closeButton_);
    outer->addWidget(title);

    auto* content = makePanel(QStringLiteral("contentArea"));
    contentArea_ = content;
    auto* body = new QHBoxLayout(content);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    outer->addWidget(content, 1);
    body->addWidget(buildSidebar());
    pages_ = new QStackedWidget;
    pages_->addWidget(buildGamePage());
    pages_->addWidget(buildTrackedPage());
    pages_->addWidget(buildRepositoryPage());
    pages_->addWidget(buildSettingsPage());
    body->addWidget(pages_, 1);

    welcomeOverlay_ = new QFrame(shell_);
    welcomeOverlay_->setObjectName(QStringLiteral("welcomeOverlay"));
    auto* welcomeLayout = new QVBoxLayout(welcomeOverlay_);
    welcomeLayout->setContentsMargins(18, 18, 18, 18);
    welcomeLayout->setSpacing(0);
    welcomeLayout->addStretch(1);
    welcomeCard_ = makePanel(QStringLiteral("welcomeCard"));
    welcomeCard_->setMaximumWidth(700);
    auto* welcomeBox = new QVBoxLayout(welcomeCard_);
    welcomeBox->setContentsMargins(26, 24, 26, 24);
    welcomeBox->setSpacing(13);
    welcomeTitle_ = makeLabel(QStringLiteral("Добро пожаловать в Git-Updater"), QStringLiteral("welcomeTitle"));
    welcomeTitle_->setAlignment(Qt::AlignCenter);
    welcomeBox->addWidget(welcomeTitle_);
    welcomeStatus_ = makeLabel(QStringLiteral("Подключи GitHub, чтобы открыть рабочее пространство."), QStringLiteral("welcomeText"), true);
    welcomeStatus_->setTextFormat(Qt::PlainText);
    welcomeStatus_->setAlignment(Qt::AlignCenter);
    welcomeBox->addWidget(welcomeStatus_);

    welcomeSelectedPanel_ = makePanel(QStringLiteral("welcomeSelectedPanel"));
    auto* selectedPathLayout = new QVBoxLayout(welcomeSelectedPanel_);
    selectedPathLayout->setContentsMargins(14, 11, 14, 11);
    selectedPathLayout->setSpacing(7);
    auto* selectedCaptionRow = new QHBoxLayout;
    selectedCaptionRow->setContentsMargins(0, 0, 0, 0);
    selectedCaptionRow->setSpacing(7);
    auto* selectedIcon = makeLabel();
    selectedIcon->setFixedSize(16, 16);
    selectedIcon->setAlignment(Qt::AlignCenter);
    selectedIcon->setPixmap(IconFactory::pixmap(QStringLiteral("close"), QColor("#8b949e"), 16));
    selectedCaptionRow->addWidget(selectedIcon);
    welcomeSelectedCaption_ = makeLabel(QStringLiteral("Сейчас выбрано:"), QStringLiteral("welcomePathCaption"));
    selectedCaptionRow->addWidget(welcomeSelectedCaption_);
    selectedCaptionRow->addStretch(1);
    selectedPathLayout->addLayout(selectedCaptionRow);
    welcomeSelectedPath_ = makeLabel({}, QStringLiteral("welcomeErrorPath"));
    welcomeSelectedPath_->setTextFormat(Qt::PlainText);
    welcomeSelectedPath_->setWordWrap(false);
    welcomeSelectedPath_->setMinimumWidth(0);
    welcomeSelectedPath_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    welcomeSelectedPath_->setTextInteractionFlags(Qt::NoTextInteraction);
    selectedPathLayout->addWidget(welcomeSelectedPath_);
    welcomeBox->addWidget(welcomeSelectedPanel_);

    welcomeExpectedPanel_ = makePanel(QStringLiteral("welcomeExpectedPanel"));
    auto* expectedPathLayout = new QVBoxLayout(welcomeExpectedPanel_);
    expectedPathLayout->setContentsMargins(14, 11, 14, 11);
    expectedPathLayout->setSpacing(7);
    auto* expectedCaptionRow = new QHBoxLayout;
    expectedCaptionRow->setContentsMargins(0, 0, 0, 0);
    expectedCaptionRow->setSpacing(7);
    auto* expectedIcon = makeLabel();
    expectedIcon->setFixedSize(16, 16);
    expectedIcon->setAlignment(Qt::AlignCenter);
    expectedIcon->setPixmap(IconFactory::pixmap(QStringLiteral("check"), QColor("#8b949e"), 16));
    expectedCaptionRow->addWidget(expectedIcon);
    welcomeExpectedCaption_ = makeLabel(QStringLiteral("Нужно указать папку addons внутри игры:"), QStringLiteral("welcomePathCaption"));
    expectedCaptionRow->addWidget(welcomeExpectedCaption_);
    expectedCaptionRow->addStretch(1);
    expectedPathLayout->addLayout(expectedCaptionRow);
    welcomeExpectedPath_ = makeLabel(QStringLiteral("...\\GarrysMod\\garrysmod\\addons"), QStringLiteral("welcomeExpectedPath"));
    welcomeExpectedPath_->setTextFormat(Qt::PlainText);
    welcomeExpectedPath_->setWordWrap(false);
    welcomeExpectedPath_->setTextInteractionFlags(Qt::NoTextInteraction);
    expectedPathLayout->addWidget(welcomeExpectedPath_);
    welcomeBox->addWidget(welcomeExpectedPanel_);

    auto* welcomeButtons = new QHBoxLayout;
    welcomeButtons->setSpacing(10);
    welcomeAddonsButton_ = makeButton(QStringLiteral("Выбрать папку addons"), QStringLiteral("softButton"), QStringLiteral("folder"), QColor("#c9d1d9"), 15);
    connect(welcomeAddonsButton_, &QPushButton::clicked, this, &AppWindow::chooseGmodFolder);
    welcomeButtons->addWidget(welcomeAddonsButton_);
    welcomeLoginButton_ = makeButton(QStringLiteral("Подключить GitHub"), QStringLiteral("primaryButton"), QStringLiteral("github"), Qt::white, 15);
    connect(welcomeLoginButton_, &QPushButton::clicked, this, &AppWindow::startLogin);
    welcomeButtons->addWidget(welcomeLoginButton_);
    welcomeBox->addLayout(welcomeButtons);
    welcomeSelectedPanel_->hide();
    welcomeExpectedPanel_->hide();
    welcomeLayout->addWidget(welcomeCard_, 0, Qt::AlignHCenter);
    welcomeLayout->addStretch(1);
    welcomeOverlay_->hide();

    loadingOverlay_ = new QFrame(shell_);
    loadingOverlay_->setObjectName(QStringLiteral("loadingOverlay"));
    auto* loadingLayout = new QVBoxLayout(loadingOverlay_);
    loadingLayout->setContentsMargins(18, 18, 18, 18);
    loadingLayout->setSpacing(0);
    loadingLayout->addStretch(1);
    auto* loadingCard = makePanel(QStringLiteral("loadingCard"));
    loadingCard->setFixedWidth(440);
    loadingCard->setMinimumHeight(178);
    auto* loadingBox = new QVBoxLayout(loadingCard);
    loadingBox->setContentsMargins(28, 26, 28, 26);
    loadingBox->setSpacing(15);
    loadingTitle_ = makeLabel(QStringLiteral("ИНИЦИАЛИЗАЦИЯ"), QStringLiteral("loadingTitle"));
    loadingTitle_->setAlignment(Qt::AlignCenter);
    loadingTitle_->setMinimumHeight(30);
    loadingBox->addWidget(loadingTitle_);
    loadingDetail_ = makeLabel(QStringLiteral("Проверяю сохранённую авторизацию..."), QStringLiteral("loadingDetail"), true);
    loadingDetail_->setAlignment(Qt::AlignCenter);
    loadingDetail_->setMinimumHeight(52);
    loadingDetail_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    loadingBox->addWidget(loadingDetail_);
    loadingBar_ = new QProgressBar;
    loadingBar_->setRange(0, 0);
    loadingBar_->setTextVisible(false);
    loadingBar_->setFixedHeight(7);
    loadingBox->addWidget(loadingBar_);
    loadingLayout->addWidget(loadingCard, 0, Qt::AlignHCenter);
    loadingLayout->addStretch(1);
    loadingOverlay_->hide();

    modalOverlay_ = new QFrame(shell_);
    modalOverlay_->setObjectName(QStringLiteral("modalOverlay"));
    auto* modalOuter = new QVBoxLayout(modalOverlay_);
    modalOuter->setContentsMargins(18, 18, 18, 18);
    modalOuter->setSpacing(0);
    modalOuter->addStretch(1);
    auto* modalCard = makePanel(QStringLiteral("modalCard"));
    modalCard->setMinimumWidth(440);
    modalCard->setMaximumWidth(590);
    auto* modalBox = new QVBoxLayout(modalCard);
    modalBox->setContentsMargins(28, 26, 28, 24);
    modalBox->setSpacing(14);
    modalTitle_ = makeLabel({}, QStringLiteral("modalTitle"));
    modalTitle_->setAlignment(Qt::AlignCenter);
    modalTitle_->setMinimumHeight(30);
    modalBox->addWidget(modalTitle_);
    modalMessage_ = makeLabel({}, QStringLiteral("modalMessage"), true);
    modalMessage_->setAlignment(Qt::AlignCenter);
    modalMessage_->setMinimumHeight(50);
    modalMessage_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    modalBox->addWidget(modalMessage_);
    modalStep_ = makeLabel({}, QStringLiteral("modalStep"));
    modalBox->addWidget(modalStep_);
    modalCode_ = makeLabel({}, QStringLiteral("modalCode"));
    modalCode_->setAlignment(Qt::AlignCenter);
    modalBox->addWidget(modalCode_);
    modalStatus_ = makeLabel({}, QStringLiteral("modalStatus"), true);
    modalStatus_->setMinimumHeight(34);
    modalStatus_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    modalBox->addWidget(modalStatus_);
    modalExtra_ = new QWidget;
    modalBox->addWidget(modalExtra_);
    auto* actionHost = new QWidget;
    modalActions_ = new QVBoxLayout(actionHost);
    modalActions_->setContentsMargins(0, 0, 0, 0);
    modalBox->addWidget(actionHost);
    modalOuter->addWidget(modalCard, 0, Qt::AlignHCenter);
    modalOuter->addStretch(1);
    modalOverlay_->hide();
    syncOverlays();
    welcomeOverlay_->hide();
    loadingTitle_->setText(QStringLiteral("ИНИЦИАЛИЗАЦИЯ"));
    loadingDetail_->setText(QStringLiteral("Проверка авторизации GitHub..."));
    loadingOverlay_->show();
    loadingOverlay_->raise();
    QTimer::singleShot(0, this, [this]() { updateWelcomePathDisplay(); });
}

void AppWindow::showModal(const QString& title, const QString& message, const QList<QPair<QString, std::function<void()>>>& actions)
{
    if (loadingOverlay_)
        loadingOverlay_->hide();
    modalTitle_->setText(title);
    modalMessage_->setText(message);
    modalCode_->hide();
    modalStatus_->hide();
    modalStep_->hide();
    while (QLayoutItem* item = modalActions_->takeAt(0)) {
        if (QWidget* widget = item->widget())
            widget->deleteLater();
        delete item;
    }
    for (const auto& action : actions) {
        const bool primary = action.first.contains(QStringLiteral("Подтвердить"), Qt::CaseInsensitive)
            || action.first.contains(QStringLiteral("Заменить"), Qt::CaseInsensitive)
            || action.first.contains(QStringLiteral("Отключить"), Qt::CaseInsensitive)
            || action.first.contains(QStringLiteral("Готово"), Qt::CaseInsensitive);
        auto* button = makeButton(action.first, primary ? QStringLiteral("primaryButton") : QStringLiteral("softButton"),
                                  primary ? QStringLiteral("check") : QStringLiteral("chevron"), primary ? Qt::white : QColor("#c9d1d9"), 14);
        button->setMinimumHeight(36);
        connect(button, &QPushButton::clicked, this, [callback = action.second]() { callback(); });
        modalActions_->addWidget(button);
    }
    syncOverlays();
    if (isMinimized())
        showNormal();
    if (!isVisible())
        show();
    modalOverlay_->show();
    modalOverlay_->raise();
    raise();
    activateWindow();
}

void AppWindow::showNotice(const QString& title, const QString& message)
{
    showModal(title, message, {{QStringLiteral("Понятно"), [this]() { hideModal(); }}});
}

void AppWindow::showConfirm(const QString& title, const QString& message, const std::function<void()>& callback, const QString& acceptText)
{
    showModal(title, message, {
        {QStringLiteral("Отмена"), [this]() { hideModal(); }},
        {acceptText, [this, callback]() { hideModal(); callback(); }}
    });
}

void AppWindow::hideModal()
{
    modalOverlay_->hide();
}

void AppWindow::setLoading(bool visible, const QString& detail, const QString& title)
{
    if (!title.isEmpty() && loadingTitle_)
        loadingTitle_->setText(title);
    if (!detail.isEmpty() && loadingDetail_)
        loadingDetail_->setText(detail);
    if (visible) {
        if (modalOverlay_)
            modalOverlay_->hide();
    }
    syncOverlays();
    loadingOverlay_->setVisible(visible);
    if (visible) {
        if (isMinimized())
            showNormal();
        if (!isVisible())
            show();
        loadingOverlay_->raise();
        raise();
        activateWindow();
    }
}

void AppWindow::syncOverlays()
{
    if (!shell_)
        return;
    const QRect rect = contentArea_ ? contentArea_->geometry() : shell_->rect();
    if (welcomeOverlay_) welcomeOverlay_->setGeometry(rect);
    if (loadingOverlay_) loadingOverlay_->setGeometry(rect);
    if (modalOverlay_) modalOverlay_->setGeometry(rect);
}

void AppWindow::updateWelcomePathDisplay()
{
    if (!welcomeSelectedPath_ || addonsPath_.trimmed().isEmpty())
        return;

    const QString selectedPath = QDir::toNativeSeparators(
        QDir::cleanPath(QFileInfo(addonsPath_).absoluteFilePath()));
    const int availableWidth = welcomeSelectedPath_->contentsRect().width();
    const int targetWidth = availableWidth > 80 ? availableWidth : 580;
    welcomeSelectedPath_->setText(
        QFontMetrics(welcomeSelectedPath_->font()).elidedText(
            selectedPath, Qt::ElideMiddle, targetWidth));
    welcomeSelectedPath_->setToolTip(selectedPath);
}

void AppWindow::updateWelcomeFlow()
{
    if (!welcomeOverlay_ || !welcomeStatus_ || !welcomeTitle_)
        return;
    if (startupInitializing_) {
        welcomeOverlay_->hide();
        return;
    }

    const bool authenticated = !token_.trimmed().isEmpty()
        && !user_.value(QStringLiteral("login")).toString().trimmed().isEmpty();
    const bool pathSelected = !addonsPath_.trimmed().isEmpty();
    const bool folderReady = pathSelected
        && QFileInfo(addonsPath_).isDir()
        && QFileInfo(gameExecutable_).isFile();
    const bool checkingFolder = pathSelected && gameInstallStatus_
        && gameInstallStatus_->text().startsWith(QStringLiteral("Проверяю"));

    if (welcomeSelectedPanel_)
        welcomeSelectedPanel_->setVisible(authenticated && pathSelected && !folderReady);
    if (welcomeExpectedPanel_)
        welcomeExpectedPanel_->setVisible(authenticated && !folderReady);

    if (welcomeLoginButton_) {
        welcomeLoginButton_->setVisible(!authenticated);
        welcomeLoginButton_->setObjectName(authenticated ? QStringLiteral("softButton") : QStringLiteral("primaryButton"));
        welcomeLoginButton_->style()->unpolish(welcomeLoginButton_);
        welcomeLoginButton_->style()->polish(welcomeLoginButton_);
    }
    if (welcomeAddonsButton_) {
        welcomeAddonsButton_->setVisible(!folderReady && authenticated);
        welcomeAddonsButton_->setObjectName(authenticated ? QStringLiteral("primaryButton") : QStringLiteral("softButton"));
        welcomeAddonsButton_->style()->unpolish(welcomeAddonsButton_);
        welcomeAddonsButton_->style()->polish(welcomeAddonsButton_);
        welcomeAddonsButton_->setText(QStringLiteral("Выбрать папку addons"));
    }

    if (!authenticated) {
        welcomeTitle_->setText(QStringLiteral("Подключение GitHub"));
        welcomeStatus_->setText(QStringLiteral("Подключи аккаунт GitHub. Официальный GitHub CLI установится автоматически при первом входе."));
        welcomeStatus_->setObjectName(QStringLiteral("welcomeText"));
    } else if (!folderReady) {
        if (!pathSelected) {
            welcomeTitle_->setText(QStringLiteral("Выберите папку addons"));
            welcomeStatus_->setText(QStringLiteral("GitHub подключён. Для продолжения укажи конечную папку addons установленной игры."));
            welcomeStatus_->setObjectName(QStringLiteral("welcomeText"));
        } else if (checkingFolder) {
            welcomeTitle_->setText(QStringLiteral("Проверяем выбранную папку"));
            welcomeStatus_->setText(QStringLiteral("Проверяю расположение папки и ищу исполняемый файл Garry's Mod..."));
            welcomeStatus_->setObjectName(QStringLiteral("welcomeText"));
        } else {
            welcomeTitle_->setText(QStringLiteral("Выбрана неверная папка"));
            const QString error = gameInstallStatus_ ? gameInstallStatus_->text() : QString();
            welcomeStatus_->setText(error.isEmpty()
                ? QStringLiteral("Эта папка не подходит для установки Garry's Mod.")
                : error);
            welcomeStatus_->setObjectName(QStringLiteral("welcomeText"));
        }

        welcomeStatus_->style()->unpolish(welcomeStatus_);
        welcomeStatus_->style()->polish(welcomeStatus_);
        if (pathSelected)
            updateWelcomePathDisplay();
    } else {
        welcomeOverlay_->hide();
        if (!tutorialSeen_) {
            tutorialSeen_ = true;
            settings_.setValue(QStringLiteral("tutorial_seen"), true);
            QTimer::singleShot(350, this, [this]() {
                if (!welcomeOverlay_ || !welcomeOverlay_->isVisible())
                    showModal(QStringLiteral("Работа с Git-Updater"),
                              QStringLiteral("1. Выбери репозиторий. 2. Отметь отдельные файлы или папку. 3. Скачай выбранное. Папки можно закрепить для автоматической проверки изменений."),
                              {{QStringLiteral("Пропустить"), [this]() { hideModal(); }},
                               {QStringLiteral("Понятно"), [this]() { hideModal(); }}});
            });
        }
        return;
    }

    welcomeOverlay_->show();
    welcomeOverlay_->raise();
}

void AppWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    if (!initialPlacementDone_) {
        initialPlacementDone_ = true;
        if (QScreen* screen = QGuiApplication::primaryScreen()) {
            const QRect available = screen->availableGeometry();
            move(available.center() - QPoint(width() / 2, height() / 2));
        }
    }
    syncOverlays();
}

void AppWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    syncOverlays();
    QTimer::singleShot(0, this, [this]() {
        syncOverlays();
        updateWelcomePathDisplay();
    });
}

bool AppWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::ContextMenu)
        return true;
    return QMainWindow::eventFilter(watched, event);
}

void AppWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && maximizeButton_)
        updateMaximizeButtonIcon(this);
}

void AppWindow::closeEvent(QCloseEvent* event)
{
    loginTimer_.stop();
    trackerTimer_.stop();
    gameTimer_.stop();
    QMainWindow::closeEvent(event);
}

void AppWindow::navigate(int page)
{
    pages_->setCurrentIndex(page);
    for (int i = 0; i < navigation_.size(); ++i)
        navigation_[i]->setChecked(i == page);
    if (page == PageTracked)
        refreshTrackedList();
    if (page == PageSettings) {
        settingsPathEdit_->setText(downloadPath_);
        settingsAccount_->setText(user_.isEmpty() ? QStringLiteral("Не подключён")
                                                   : user_.value(QStringLiteral("login")).toString() + QStringLiteral(" · Подключено"));
    }
}

void AppWindow::runAsync(Task task, Success success, Failure failure)
{
    auto* watcher = new QFutureWatcher<QVariantMap>(this);
    connect(watcher, &QFutureWatcher<QVariantMap>::finished, this, [this, watcher, success = std::move(success), failure = std::move(failure)]() {
        const QVariantMap result = watcher->result();
        watcher->deleteLater();
        if (result.contains(QStringLiteral("_error"))) {
            if (failure)
                failure(result.value(QStringLiteral("_error")).toString());
            else
                showNotice(QStringLiteral("Ошибка"), result.value(QStringLiteral("_error")).toString());
        } else if (success) {
            success(result);
        }
    });
    watcher->setFuture(QtConcurrent::run([task = std::move(task)]() {
        try {
            return task();
        } catch (const std::exception& exception) {
            return makeError(QString::fromUtf8(exception.what()));
        } catch (...) {
            return makeError(QStringLiteral("Неизвестная ошибка операции."));
        }
    }));
}

void AppWindow::initializeAuth()
{
    const QString cliPath = Backend::githubCliPath();
    appendAuthLog(QStringLiteral("initializeAuth: GitHub CLI path=%1 available=%2")
                      .arg(cliPath.isEmpty() ? QStringLiteral("[not found]") : cliPath,
                           cliPath.isEmpty() ? QStringLiteral("false") : QStringLiteral("true")));
    if (!Backend::githubCliAvailable()) {
        startupInitializing_ = false;
        setLoading(false);
        setStatus(false, QStringLiteral("Не подключён"));
        welcomeStatus_->setText(QStringLiteral("GitHub CLI будет загружен автоматически после нажатия «Подключить GitHub»."));
        updateWelcomeFlow();
        return;
    }
    setStatus(false, QStringLiteral("Проверка GitHub..."));
    setLoading(true, QStringLiteral("Проверяю сохранённую авторизацию GitHub..."), QStringLiteral("ИНИЦИАЛИЗАЦИЯ"));
    runAsync([]() {
        appendAuthLog(QStringLiteral("initializeAuth worker: requesting stored GitHub CLI token."));
        const QString token = Backend::githubToken();
        appendAuthLog(QStringLiteral("initializeAuth worker: token command completed; tokenPresent=%1.")
                          .arg(!token.isEmpty()));
        const QJsonObject user = Backend::currentUser(token);
        const QString login = user.value(QStringLiteral("login")).toString();
        appendAuthLog(QStringLiteral("initializeAuth worker: GitHub /user returned login=%1.")
                          .arg(login.isEmpty() ? QStringLiteral("[empty]") : login));
        if (token.isEmpty() || login.isEmpty())
            throw std::runtime_error("GitHub не подтвердил сохранённую авторизацию.");
        return QVariantMap{{QStringLiteral("authenticated"), true}};
    }, [this](const QVariantMap&) {
        appendAuthLog(QStringLiteral("initializeAuth: stored session verified; loading profile."));
        setLoading(true, QStringLiteral("Авторизация подтверждена. Загружаю профиль и список репозиториев..."),
                   QStringLiteral("ИНИЦИАЛИЗАЦИЯ"));
        loadProfile();
    }, [this](const QString& error) {
        appendAuthLog(QStringLiteral("initializeAuth failed: %1").arg(error));
        startupInitializing_ = false;
        setLoading(false);
        if (isAuthenticationRequiredError(error)) {
            setStatus(false, QStringLiteral("Не подключён"));
            updateWelcomeFlow();
            welcomeStatus_->setText(QStringLiteral("Требуется вход в GitHub. %1").arg(error));
            return;
        }
        setStatus(false, QStringLiteral("Не удалось проверить GitHub"));
        showModal(QStringLiteral("Не удалось проверить GitHub"),
                  QStringLiteral("%1\n\nПроверь подключение к интернету и повтори проверку.").arg(error),
                  {{QStringLiteral("Повторить"), [this]() {
                        hideModal();
                        startupInitializing_ = true;
                        setLoading(true, QStringLiteral("Повторная проверка авторизации GitHub..."),
                                   QStringLiteral("ИНИЦИАЛИЗАЦИЯ"));
                        initializeAuth();
                    }},
                   {QStringLiteral("Закрыть приложение"), []() { QCoreApplication::quit(); }}});
    });
}

void AppWindow::setStatus(bool connected, const QString& detail)
{
    sidebarAccountDetail_->setText(detail.isEmpty() ? (connected ? QStringLiteral("Подключён") : QStringLiteral("Не подключён")) : detail);
    sidebarAccountDetail_->setProperty("connected", connected);
    sidebarAccountDetail_->style()->unpolish(sidebarAccountDetail_);
    sidebarAccountDetail_->style()->polish(sidebarAccountDetail_);
    if (settingsLogoutButton_)
        settingsLogoutButton_->setEnabled(connected);
    if (settingsLoginButton_)
        settingsLoginButton_->setEnabled(!connected);
}

void AppWindow::startLogin()
{
    if (loginProcess_.state() != QProcess::NotRunning) {
        if (loadingOverlay_)
            loadingOverlay_->hide();
        syncOverlays();
        modalOverlay_->show();
        modalOverlay_->raise();
        if (isMinimized())
            showNormal();
        raise();
        activateWindow();
        return;
    }
    const QString cli = Backend::githubCliPath();
    if (cli.isEmpty()) {
        if (githubCliPreparing_)
            return;
        githubCliPreparing_ = true;
        appendAuthLog(QStringLiteral("GitHub CLI is not installed; starting official CLI download and checksum verification."));
        setLoading(true, QStringLiteral("Скачиваю официальный GitHub CLI и проверяю его контрольную сумму... Это требуется только один раз."),
                   QStringLiteral("ПОДГОТОВКА GITHUB CLI"));
        runAsync([]() {
            const QString path = Backend::ensureGitHubCli();
            appendAuthLog(QStringLiteral("GitHub CLI preparation completed: %1").arg(path));
            return QVariantMap{{QStringLiteral("path"), path}};
        }, [this](const QVariantMap& result) {
            githubCliPreparing_ = false;
            appendAuthLog(QStringLiteral("GitHub CLI ready at %1").arg(result.value(QStringLiteral("path")).toString()));
            setLoading(false);
            startLogin();
        }, [this](const QString& error) {
            githubCliPreparing_ = false;
            appendAuthLog(QStringLiteral("GitHub CLI preparation failed: %1").arg(error));
            setLoading(false);
            showNotice(QStringLiteral("Не удалось подготовить GitHub CLI"), error);
        });
        return;
    }
    loginOutput_.clear();
    loginCode_.clear();
    loginBrowserOpened_ = false;
    loginEnterSent_ = false;
    loginCheckInProgress_ = false;
    ++loginAttemptId_;
    const QFileInfo cliInfo(cli);
    appendAuthLog(QStringLiteral("Starting device login: attempt=%1 | CLI=%2 | exists=%3 | size=%4 | modified=%5 | cwd=%6")
                      .arg(loginAttemptId_)
                      .arg(cli)
                      .arg(cliInfo.exists())
                      .arg(cliInfo.exists() ? QString::number(cliInfo.size()) : QStringLiteral("0"))
                      .arg(cliInfo.exists() ? cliInfo.lastModified().toString(Qt::ISODateWithMs) : QStringLiteral("[n/a]"))
                      .arg(QCoreApplication::applicationDirPath()));
    appendAuthLog(QStringLiteral("GitHub CLI arguments: auth login --hostname github.com --git-protocol https --web --clipboard=false"));
    const int attempt = loginAttemptId_;
    welcomeStatus_->setText(QStringLiteral("Запрашиваю подтверждение входа в GitHub..."));
    loginProcess_.setProgram(cli);
    loginProcess_.setArguments({QStringLiteral("auth"), QStringLiteral("login"),
                                QStringLiteral("--hostname"), QStringLiteral("github.com"),
                                QStringLiteral("--git-protocol"), QStringLiteral("https"),
                                QStringLiteral("--web"), QStringLiteral("--clipboard=false")});
    loginProcess_.setProcessChannelMode(QProcess::MergedChannels);
    loginProcess_.setWorkingDirectory(QCoreApplication::applicationDirPath());
    disconnect(&loginProcess_, nullptr, this, nullptr);
    connect(&loginProcess_, &QProcess::started, this, [this]() {
        appendAuthLog(QStringLiteral("GitHub CLI process started: pid=%1 | state=%2 | program=%3 | workingDirectory=%4")
                          .arg(loginProcess_.processId())
                          .arg(static_cast<int>(loginProcess_.state()))
                          .arg(loginProcess_.program())
                          .arg(loginProcess_.workingDirectory()));
    });
    connect(&loginProcess_, &QProcess::readyReadStandardOutput, this, &AppWindow::readLoginOutput);
    connect(&loginProcess_, &QProcess::finished, this, [this, attempt](int exitCode, QProcess::ExitStatus exitStatus) {
        if (attempt != loginAttemptId_)
            return;
        readLoginOutput();
        appendAuthLog(QStringLiteral("GitHub CLI process finished: exitCode=%1 normalExit=%2 | state=%3 | outputChars=%4 | deviceCodeDetected=%5 | enterSent=%6")
                          .arg(exitCode)
                          .arg(exitStatus == QProcess::NormalExit)
                          .arg(static_cast<int>(loginProcess_.state()))
                          .arg(loginOutput_.size())
                          .arg(!loginCode_.isEmpty())
                          .arg(loginEnterSent_));
        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            QString detail = loginOutput_.trimmed();
            if (detail.isEmpty())
                detail = QStringLiteral("Код завершения: %1").arg(exitCode);
            detail = detail.right(500);
            welcomeStatus_->setText(QStringLiteral("Не удалось выполнить вход: %1").arg(detail));
            modalStatus_->setText(QStringLiteral("GitHub CLI завершился с ошибкой. Проверь сообщение ниже и повтори вход."));
            modalStatus_->show();
        }
        QTimer::singleShot(300, this, [this, attempt]() {
            if (attempt == loginAttemptId_)
                checkLoginStatus();
        });
    });
    connect(&loginProcess_, &QProcess::errorOccurred, this, [this, attempt](QProcess::ProcessError processError) {
        if (attempt != loginAttemptId_)
            return;
        appendAuthLog(QStringLiteral("GitHub CLI process error: type=%1 | state=%2 | error=%3")
                          .arg(static_cast<int>(processError))
                          .arg(static_cast<int>(loginProcess_.state()))
                          .arg(loginProcess_.errorString()));
        const QString error = QStringLiteral("Не удалось запустить GitHub CLI: %1").arg(loginProcess_.errorString());
        welcomeStatus_->setText(error);
        modalStatus_->setText(error);
        modalStatus_->show();
        if (!modalOverlay_->isVisible()) {
            syncOverlays();
            modalOverlay_->show();
            modalOverlay_->raise();
        }
    });
    showModal(QStringLiteral("Подключение GitHub"),
              QStringLiteral("Код появится ниже. Он будет скопирован автоматически. Введи его на официальной странице GitHub."),
              {{QStringLiteral("Скопировать код"), [this]() {
                    if (!loginCode_.isEmpty()) {
                        QApplication::clipboard()->setText(loginCode_);
                        modalStatus_->setText(QStringLiteral("Код скопирован. Введи его на странице GitHub."));
                        modalStatus_->show();
                    }
                }},
               {QStringLiteral("Открыть GitHub"), [this]() {
                    QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/login/device")));
                }},
               {QStringLiteral("Отмена"), [this]() { cancelLogin(); }}});
    modalCode_->setText(QStringLiteral("ОЖИДАНИЕ КОДА"));
    modalCode_->show();
    modalStatus_->setText(QStringLiteral("Запрашиваю код подтверждения..."));
    modalStatus_->show();
    appendAuthLog(QStringLiteral("Starting QProcess with ReadWrite channels; processStateBeforeStart=%1.")
                      .arg(static_cast<int>(loginProcess_.state())));
    loginProcess_.start(QIODevice::ReadWrite);
    loginTimer_.start();
    QTimer::singleShot(12000, this, [this, attempt]() {
        if (attempt != loginAttemptId_ || !modalOverlay_->isVisible() || !loginCode_.isEmpty())
            return;
        if (loginProcess_.state() == QProcess::NotRunning) {
            appendAuthLog(QStringLiteral("12-second device-code timeout: CLI is not running; outputChars=%1.")
                              .arg(loginOutput_.size()));
            const QString detail = loginOutput_.trimmed().isEmpty()
                ? QStringLiteral("GitHub CLI завершился, не выдав код подтверждения.")
                : loginOutput_.trimmed().right(500);
            welcomeStatus_->setText(QStringLiteral("Не удалось получить код подтверждения: %1").arg(detail));
            modalStatus_->setText(QStringLiteral("GitHub CLI не выдал код подтверждения. Закрой окно и повтори подключение."));
            modalStatus_->show();
        } else {
            appendAuthLog(QStringLiteral("12-second device-code timeout: CLI still running; state=%1 | outputChars=%2 | codeDetected=%3.")
                              .arg(static_cast<int>(loginProcess_.state()))
                              .arg(loginOutput_.size())
                              .arg(!loginCode_.isEmpty()));
            modalStatus_->setText(QStringLiteral("Ожидаю код от GitHub CLI. После появления он автоматически скопируется, а браузер откроется сам."));
            modalStatus_->show();
        }
    });
}

void AppWindow::readLoginOutput()
{
    const QByteArray data = loginProcess_.readAllStandardOutput();
    if (data.isEmpty())
        return;
    loginOutput_ += QString::fromUtf8(data);
    QString visibleOutput = loginOutput_;
    visibleOutput.remove(QRegularExpression(QStringLiteral("\\x1B\\[[0-?]*[ -/]*[@-~]")));
    appendAuthLog(QStringLiteral("GitHub CLI accumulated output: newBytes=%1 | totalChars=%2 | text=%3")
                      .arg(data.size())
                      .arg(visibleOutput.size())
                      .arg(visibleOutput.trimmed()));

    static const QRegularExpression codePattern(QStringLiteral("\\b[A-Z0-9]{4}-[A-Z0-9]{4}\\b"), QRegularExpression::CaseInsensitiveOption);
    const auto match = codePattern.match(visibleOutput);
    if (match.hasMatch()) {
        const QString detectedCode = match.captured().toUpper();
        if (loginCode_ != detectedCode) {
            loginCode_ = detectedCode;
            QApplication::clipboard()->setText(loginCode_);
            modalCode_->setText(loginCode_);
            modalCode_->show();
            modalStatus_->setText(QStringLiteral("Код скопирован. Подтверди вход в браузере."));
            modalStatus_->show();
            appendAuthLog(QStringLiteral("Device code received and copied."));
        }
    }

    const bool enterPrompt = visibleOutput.contains(QStringLiteral("Press Enter"), Qt::CaseInsensitive);
    const bool deviceUrl = visibleOutput.contains(QStringLiteral("github.com/login/device"), Qt::CaseInsensitive);
    const bool browserFailed = visibleOutput.contains(QStringLiteral("Failed opening a web browser"), Qt::CaseInsensitive);
    appendAuthLog(QStringLiteral("GitHub CLI output markers: deviceCode=%1 | enterPrompt=%2 | deviceUrl=%3 | browserFailed=%4 | processState=%5")
                      .arg(!loginCode_.isEmpty())
                      .arg(enterPrompt)
                      .arg(deviceUrl)
                      .arg(browserFailed)
                      .arg(static_cast<int>(loginProcess_.state())));

    if (enterPrompt && !loginEnterSent_ && loginProcess_.state() != QProcess::NotRunning) {
        const qint64 accepted = loginProcess_.write("\n");
        if (accepted > 0) {
            loginEnterSent_ = true;
            const bool bytesWritten = loginProcess_.waitForBytesWritten(1000);
            appendAuthLog(QStringLiteral("Enter queued for GitHub CLI: acceptedBytes=%1 | waitForBytesWritten=%2 | bytesStillQueued=%3 | processError=%4")
                              .arg(accepted)
                              .arg(bytesWritten)
                              .arg(loginProcess_.bytesToWrite())
                              .arg(loginProcess_.errorString()));
        } else {
            appendAuthLog(QStringLiteral("Could not queue Enter for GitHub CLI: acceptedBytes=%1 | state=%2 | error=%3")
                              .arg(accepted)
                              .arg(static_cast<int>(loginProcess_.state()))
                              .arg(loginProcess_.errorString()));
        }
    } else if (enterPrompt && loginEnterSent_) {
        appendAuthLog(QStringLiteral("GitHub CLI browser prompt detected again; Enter was already sent."));
    } else if (enterPrompt) {
        appendAuthLog(QStringLiteral("GitHub CLI browser prompt detected after process stopped; Enter was not sent."));
    }

    if (enterPrompt && !loginBrowserOpened_) {
        loginBrowserOpened_ = true;
        modalStatus_->setText(QStringLiteral("Открываю страницу подтверждения GitHub..."));
        modalStatus_->show();
    } else if (deviceUrl && (!loginBrowserOpened_ || browserFailed)) {
        loginBrowserOpened_ = true;
        const bool opened = QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/login/device")));
        appendAuthLog(QStringLiteral("Opened GitHub device page manually: success=%1 | processState=%2.")
                          .arg(opened)
                          .arg(static_cast<int>(loginProcess_.state())));
        if (!opened) {
            modalStatus_->setText(QStringLiteral("Не удалось открыть браузер автоматически. Перейди на github.com/login/device вручную."));
            modalStatus_->show();
        }
    }
}

void AppWindow::checkLoginStatus()
{
    if (loginCheckInProgress_)
        return;
    loginCheckInProgress_ = true;
    const int attempt = loginAttemptId_;
    runAsync([]() {
        QElapsedTimer timer;
        timer.start();
        QString diagnostic;
        const bool authenticated = Backend::githubAuthenticated(4000, &diagnostic);
        appendAuthLog(QStringLiteral("gh auth status check completed: authenticated=%1 | elapsedMs=%2 | processDiagnostic=%3")
                          .arg(authenticated)
                          .arg(timer.elapsed())
                          .arg(diagnostic.isEmpty() ? QStringLiteral("[none]") : diagnostic));
        return QVariantMap{
            {QStringLiteral("authenticated"), authenticated},
            {QStringLiteral("diagnostic"), diagnostic}
        };
    }, [this, attempt](const QVariantMap& result) {
        if (attempt != loginAttemptId_)
            return;
        loginCheckInProgress_ = false;
        if (result.value(QStringLiteral("authenticated")).toBool()) {
            appendAuthLog(QStringLiteral("GitHub CLI reports authenticated."));
            finishLogin();
            return;
        }
        if (loginProcess_.state() == QProcess::NotRunning) {
            loginTimer_.stop();
            QString detail = loginOutput_;
            detail.remove(QRegularExpression(QStringLiteral("\\x1B\\[[0-?]*[ -/]*[@-~]")));
            detail = detail.trimmed();
            if (detail.isEmpty())
                detail = QStringLiteral("GitHub CLI завершил вход без подтверждения.");
            modalStatus_->setText(detail.right(420));
            modalStatus_->show();
            welcomeStatus_->setText(QStringLiteral("Авторизация не завершена. Повтори подключение к GitHub."));
            appendAuthLog(QStringLiteral("GitHub CLI exited without a valid authenticated session. Last process output chars=%1.")
                              .arg(loginOutput_.size()));
        }
    }, [this, attempt](const QString& error) {
        if (attempt != loginAttemptId_)
            return;
        loginCheckInProgress_ = false;
        if (loginProcess_.state() == QProcess::NotRunning) {
            loginTimer_.stop();
            QString detail = loginOutput_;
            detail.remove(QRegularExpression(QStringLiteral("\\x1B\\[[0-?]*[ -/]*[@-~]")));
            detail = detail.trimmed();
            if (detail.isEmpty())
                detail = error.trimmed();
            if (detail.isEmpty())
                detail = QStringLiteral("GitHub не подтвердил авторизацию.");
            modalStatus_->setText(detail.right(420));
            modalStatus_->show();
            welcomeStatus_->setText(QStringLiteral("Не удалось проверить авторизацию: %1").arg(error));
            appendAuthLog(QStringLiteral("GitHub auth status async task failed: %1").arg(error));
        }
    });
}

void AppWindow::finishLogin()
{
    loginTimer_.stop();
    appendAuthLog(QStringLiteral("GitHub authentication confirmed; stopping device login process and starting profile load."));
    ++loginAttemptId_;
    if (loginProcess_.state() == QProcess::Running)
        loginProcess_.terminate();
    hideModal();
    loadProfile();
}

void AppWindow::cancelLogin()
{
    loginTimer_.stop();
    appendAuthLog(QStringLiteral("User cancelled GitHub login; processState=%1 | outputChars=%2 | deviceCodeDetected=%3 | enterSent=%4.")
                      .arg(static_cast<int>(loginProcess_.state()))
                      .arg(loginOutput_.size())
                      .arg(!loginCode_.isEmpty())
                      .arg(loginEnterSent_));
    ++loginAttemptId_;
    loginCheckInProgress_ = false;
    if (loginProcess_.state() == QProcess::Running) {
        loginProcess_.terminate();
        QTimer::singleShot(1200, this, [this]() {
            if (loginProcess_.state() == QProcess::Running)
                loginProcess_.kill();
        });
    }
    loginEnterSent_ = false;
    loginBrowserOpened_ = false;
    hideModal();
    setStatus(false);
    welcomeStatus_->setText(QStringLiteral("Подключение не завершено. Войди в GitHub, чтобы открыть рабочее пространство."));
    updateWelcomeFlow();
}

void AppWindow::loadProfile()
{
    setStatus(false, QStringLiteral("Загрузка профиля..."));
    if (mainStatus_)
        mainStatus_->setText(QStringLiteral("Получаю список репозиториев GitHub..."));
    appendAuthLog(QStringLiteral("loadProfile: starting GitHub token, profile and repository requests."));
    runAsync([]() {
        appendAuthLog(QStringLiteral("loadProfile worker: requesting token through GitHub CLI."));
        const QString token = Backend::githubToken();
        appendAuthLog(QStringLiteral("loadProfile worker: token retrieved; tokenPresent=%1.")
                          .arg(!token.isEmpty()));
        appendAuthLog(QStringLiteral("loadProfile worker: requesting GitHub /user."));
        const QJsonObject user = Backend::currentUser(token);
        const QString login = user.value(QStringLiteral("login")).toString();
        appendAuthLog(QStringLiteral("loadProfile worker: /user completed; login=%1.")
                          .arg(login.isEmpty() ? QStringLiteral("[empty]") : login));
        if (token.isEmpty() || login.isEmpty())
            throw std::runtime_error("GitHub не подтвердил сохранённую авторизацию.");
        appendAuthLog(QStringLiteral("loadProfile worker: requesting repository list."));
        const QJsonArray repositories = Backend::repositories(token);
        appendAuthLog(QStringLiteral("loadProfile worker: repository request completed; count=%1.")
                          .arg(repositories.size()));
        return QVariantMap{
            {QStringLiteral("token"), token},
            {QStringLiteral("user"), user.toVariantMap()},
            {QStringLiteral("repositories"), repositories.toVariantList()},
            {QStringLiteral("avatar_url"), user.value(QStringLiteral("avatar_url")).toString()}
        };
    }, [this](const QVariantMap& result) {
        token_ = result.value(QStringLiteral("token")).toString();
        user_ = QJsonObject::fromVariantMap(result.value(QStringLiteral("user")).toMap());
        repositories_ = QJsonArray::fromVariantList(result.value(QStringLiteral("repositories")).toList());
        const QString username = user_.value(QStringLiteral("login")).toString();
        appendAuthLog(QStringLiteral("loadProfile succeeded: account=%1 | repositories=%2.")
                          .arg(username)
                          .arg(repositories_.size()));
        sidebarUsername_->setText(username);
        setStatus(true, QStringLiteral("Аккаунт подключён"));
        settingsAccount_->setText(username + QStringLiteral(" · Подключено"));
        populateRepositories();
        trackerTimer_.start();
        QTimer::singleShot(7000, this, &AppWindow::checkTrackedUpdates);
        const bool wasStartupInitializing = startupInitializing_;
        startupInitializing_ = false;
        updateWelcomeFlow();
        if (wasStartupInitializing)
            setLoading(false);
        if (mainStatus_)
            mainStatus_->setText(QStringLiteral("GitHub: %1 · Репозиториев: %2").arg(username).arg(repositories_.size()));

        const QString avatarUrl = result.value(QStringLiteral("avatar_url")).toString();
        if (!avatarUrl.isEmpty()) {
            runAsync([avatarUrl]() {
                return QVariantMap{{QStringLiteral("avatar"), Backend::downloadAvatar(avatarUrl)}};
            }, [this](const QVariantMap& avatarResult) {
                avatarData_ = avatarResult.value(QStringLiteral("avatar")).toByteArray();
                if (!avatarData_.isEmpty())
                    sidebarAvatar_->setPixmap(avatarPixmap(avatarData_, 34));
            });
        }


    }, [this](const QString& message) {
        appendAuthLog(QStringLiteral("loadProfile failed: %1").arg(message));
        const bool wasStartupInitializing = startupInitializing_;
        token_.clear();
        user_ = {};
        setStatus(false, QStringLiteral("Не подключён"));
        if (wasStartupInitializing) {
            startupInitializing_ = false;
            setLoading(false);
            if (isAuthenticationRequiredError(message)) {
                updateWelcomeFlow();
                welcomeStatus_->setText(QStringLiteral("Требуется вход в GitHub. %1").arg(message));
            } else {
                setStatus(false, QStringLiteral("Не удалось загрузить данные GitHub"));
                showModal(QStringLiteral("Не удалось завершить инициализацию"),
                          QStringLiteral("Авторизация проверена, но данные пользователя не удалось загрузить.\n\n%1").arg(message),
                          {{QStringLiteral("Повторить"), [this]() {
                                hideModal();
                                startupInitializing_ = true;
                                setLoading(true, QStringLiteral("Повторная проверка авторизации и загрузка данных..."),
                                           QStringLiteral("ИНИЦИАЛИЗАЦИЯ"));
                                initializeAuth();
                            }},
                           {QStringLiteral("Закрыть приложение"), []() { QCoreApplication::quit(); }}});
                if (mainStatus_)
                    mainStatus_->setText(QStringLiteral("GitHub: %1").arg(message));
                return;
            }
            if (mainStatus_)
                mainStatus_->setText(QStringLiteral("GitHub: %1").arg(message));
            return;
        }
        updateWelcomeFlow();
        welcomeStatus_->setText(QStringLiteral("Не удалось загрузить профиль GitHub: %1").arg(message));
        if (mainStatus_)
            mainStatus_->setText(QStringLiteral("GitHub не подключён · %1").arg(message));
    });
}

void AppWindow::populateRepositories()
{
    repositoryList_->clear();
    for (const QJsonValue& value : repositories_) {
        const QJsonObject repo = value.toObject();
        const QString name = repo.value(QStringLiteral("name")).toString();
        const QString owner = repo.value(QStringLiteral("owner")).toObject().value(QStringLiteral("login")).toString();
        const QString language = repo.value(QStringLiteral("language")).toString(QStringLiteral("Проект"));
        const QString visibility = repo.value(QStringLiteral("private")).toBool() ? QStringLiteral("Приватный") : QStringLiteral("Публичный");
        auto* item = new QListWidgetItem;
        item->setData(Qt::UserRole, repo.toVariantMap());
        item->setText(QStringLiteral("%1\n%2  ·  %3  ·  %4").arg(name, owner, language, visibility));
        item->setToolTip(repo.value(QStringLiteral("full_name")).toString() + QLatin1Char('\n') + repo.value(QStringLiteral("description")).toString());
        item->setIcon(IconFactory::icon(QStringLiteral("repo"),
                                        repo.value(QStringLiteral("private")).toBool() ? QColor("#e3b341") : QColor("#3fb950"), 16));
        item->setSizeHint(QSize(270, 61));
        repositoryList_->addItem(item);
    }
    repositoryCount_->setText(QString::number(repositories_.size()));
}

void AppWindow::refreshRepositories()
{
    if (token_.isEmpty())
        return;
    repoRefreshButton_->setEnabled(false);
    runAsync([token = token_]() {
        return QVariantMap{{QStringLiteral("repositories"), Backend::repositories(token).toVariantList()}};
    }, [this](const QVariantMap& result) {
        repositories_ = QJsonArray::fromVariantList(result.value(QStringLiteral("repositories")).toList());
        populateRepositories();
        repoRefreshButton_->setEnabled(true);
        if (mainStatus_)
            mainStatus_->setText(QStringLiteral("Список обновлён · Репозиториев: %1").arg(repositories_.size()));
    }, [this](const QString& error) {
        repoRefreshButton_->setEnabled(true);
        if (mainStatus_)
            mainStatus_->setText(error);
    });
}

void AppWindow::selectRepository(const QJsonObject& repository)
{
    selectedRepository_ = repository;
    repositoryTitle_->setText(repository.value(QStringLiteral("full_name")).toString());
    repositoryDescription_->setText(repository.value(QStringLiteral("description")).toString(QStringLiteral("Нет описания")));
    const QString branch = repository.value(QStringLiteral("default_branch")).toString(QStringLiteral("main"));
    branchBadge_->setText(QStringLiteral("BRANCH · ") + branch);
    tree_->clear();
    treeEntries_ = {};
    treeEntryMap_.clear();
    selectedFiles_.clear();
    selectedFolders_.clear();
    updateSelectionCount();
    selectionCount_->setText(QStringLiteral("Загружаю содержимое..."));
    selectionDetail_->setText(QStringLiteral("Получаю дерево файлов из GitHub"));
    loadRepositoryTree(repository);
}

void AppWindow::loadRepositoryTree(const QJsonObject& repository)
{
    const QString repositoryName = repository.value(QStringLiteral("full_name")).toString();
    const QString branch = repository.value(QStringLiteral("default_branch")).toString(QStringLiteral("main"));
    const QString token = token_;
    runAsync([repositoryName, branch, token]() {
        const QJsonArray entries = Backend::repositoryTree(token, repositoryName, branch);
        return QVariantMap{{QStringLiteral("entries"), entries.toVariantList()}};
    }, [this](const QVariantMap& result) {
        treeEntries_ = QJsonArray::fromVariantList(result.value(QStringLiteral("entries")).toList());
        for (const QJsonValue& value : treeEntries_) {
            const QJsonObject entry = value.toObject();
            if (entry.value(QStringLiteral("type")).toString() == QStringLiteral("blob"))
                treeEntryMap_.insert(entry.value(QStringLiteral("path")).toString(), entry);
        }
        populateTree();
        updateSelectionCount();
        selectionCount_->setText(QStringLiteral("Файлов в репозитории: %1").arg(treeEntryMap_.size()));
        selectionDetail_->setText(QStringLiteral("Выбери папку целиком или отдельные файлы"));
        if (mainStatus_)
            mainStatus_->setText(QStringLiteral("Дерево репозитория загружено."));
    }, [this](const QString& error) {
        if (mainStatus_)
            mainStatus_->setText(error);
        selectionCount_->setText(QStringLiteral("Не удалось загрузить содержимое"));
        selectionDetail_->setText(QStringLiteral("Проверь доступ к репозиторию и подключение к интернету"));
    });
}

void AppWindow::populateTree()
{
    treeUpdating_ = true;
    tree_->clear();
    selectedFiles_.clear();
    selectedFolders_.clear();
    QMap<QString, QTreeWidgetItem*> nodes;
    QList<QJsonObject> entries;
    for (const QJsonValue& value : treeEntries_) {
        const QJsonObject entry = value.toObject();
        if (entry.value(QStringLiteral("type")).toString() == QStringLiteral("blob")
            || entry.value(QStringLiteral("type")).toString() == QStringLiteral("tree"))
            entries.push_back(entry);
    }
    std::sort(entries.begin(), entries.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const QString pa = a.value(QStringLiteral("path")).toString();
        const QString pb = b.value(QStringLiteral("path")).toString();
        if (pa.count(QLatin1Char('/')) != pb.count(QLatin1Char('/')))
            return pa.count(QLatin1Char('/')) < pb.count(QLatin1Char('/'));
        return pa.compare(pb, Qt::CaseInsensitive) < 0;
    });

    for (const QJsonObject& entry : entries) {
        const QString path = entry.value(QStringLiteral("path")).toString();
        const QStringList parts = path.split(QLatin1Char('/'));
        QString prefix;
        QTreeWidgetItem* parent = nullptr;
        for (int i = 0; i < parts.size(); ++i) {
            if (!prefix.isEmpty())
                prefix += QLatin1Char('/');
            prefix += parts[i];
            const bool leaf = i == parts.size() - 1;
            const bool folder = !leaf || entry.value(QStringLiteral("type")).toString() == QStringLiteral("tree");
            QTreeWidgetItem* item = nodes.value(prefix, nullptr);
            if (!item) {
                QString size;
                if (!folder)
                    size = formatSize(entry.value(QStringLiteral("size")).toVariant().toLongLong());
                item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree_);
                item->setText(0, parts[i]);
                item->setText(1, folder ? QStringLiteral("Папка") : QStringLiteral("Файл"));
                item->setText(2, size);
                item->setData(0, PathRole, prefix);
                item->setData(0, FolderRole, folder);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                item->setCheckState(0, Qt::Unchecked);
                item->setIcon(0, IconFactory::icon(folder ? QStringLiteral("folder") : QStringLiteral("file"),
                                                   folder ? QColor("#d29922") : QColor("#a5d6ff"), folder ? 16 : 15));
                nodes.insert(prefix, item);
            } else if (!folder) {
                item->setData(0, FolderRole, false);
                item->setText(1, QStringLiteral("Файл"));
                item->setText(2, formatSize(entry.value(QStringLiteral("size")).toVariant().toLongLong()));
                item->setIcon(0, IconFactory::icon(QStringLiteral("file"), QColor("#a5d6ff"), 15));
            }
            parent = item;
        }
    }
    tree_->collapseAll();
    treeUpdating_ = false;
}

QStringList AppWindow::selectedFilePaths()
{
    QStringList result;
    for (const QString& path : selectedFiles_) {
        if (treeEntryMap_.contains(path))
            result.push_back(path);
    }
    std::sort(result.begin(), result.end());
    return result;
}

void AppWindow::onTreeItemChanged(QTreeWidgetItem* item, int column)
{
    if (treeUpdating_ || column != 0 || !item)
        return;
    const QString path = item->data(0, PathRole).toString();
    const bool folder = item->data(0, FolderRole).toBool();
    const bool checked = item->checkState(0) == Qt::Checked;
    if (folder) {
        const QString prefix = path + QLatin1Char('/');
        if (checked) {
            for (auto it = selectedFolders_.begin(); it != selectedFolders_.end();) {
                if (it->startsWith(prefix))
                    it = selectedFolders_.erase(it);
                else
                    ++it;
            }
            selectedFolders_.insert(path);
            std::function<void(QTreeWidgetItem*)> collect = [&](QTreeWidgetItem* parent) {
                for (int i = 0; i < parent->childCount(); ++i) {
                    QTreeWidgetItem* child = parent->child(i);
                    const QString childPath = child->data(0, PathRole).toString();
                    if (child->data(0, FolderRole).toBool())
                        collect(child);
                    else
                        selectedFiles_.insert(childPath);
                }
            };
            collect(item);
        } else {
            for (auto it = selectedFiles_.begin(); it != selectedFiles_.end();) {
                if (*it == path || it->startsWith(prefix))
                    it = selectedFiles_.erase(it);
                else
                    ++it;
            }
            for (auto it = selectedFolders_.begin(); it != selectedFolders_.end();) {
                if (*it == path || it->startsWith(prefix) || path.startsWith(*it + QLatin1Char('/')))
                    it = selectedFolders_.erase(it);
                else
                    ++it;
            }
        }
    } else {
        if (checked) {
            selectedFiles_.insert(path);
        } else {
            selectedFiles_.remove(path);
            for (auto it = selectedFolders_.begin(); it != selectedFolders_.end();) {
                if (path.startsWith(*it + QLatin1Char('/')))
                    it = selectedFolders_.erase(it);
                else
                    ++it;
            }
        }
    }
    syncTreeChecks();
    updateSelectionCount();
}

void AppWindow::syncTreeChecks()
{
    treeUpdating_ = true;
    std::function<QPair<int, int>(QTreeWidgetItem*, bool)> visit = [&](QTreeWidgetItem* item, bool inherited) -> QPair<int, int> {
        const QString path = item->data(0, PathRole).toString();
        const bool folder = item->data(0, FolderRole).toBool();
        if (!folder) {
            const bool selected = inherited || selectedFiles_.contains(path);
            item->setCheckState(0, selected ? Qt::Checked : Qt::Unchecked);
            return {1, selected ? 1 : 0};
        }
        const bool covered = inherited || selectedFolders_.contains(path);
        int total = 0;
        int selected = 0;
        for (int i = 0; i < item->childCount(); ++i) {
            const auto counts = visit(item->child(i), covered);
            total += counts.first;
            selected += counts.second;
        }
        if (covered)
            item->setCheckState(0, Qt::Checked);
        else if (selected == 0)
            item->setCheckState(0, Qt::Unchecked);
        else
            item->setCheckState(0, Qt::PartiallyChecked);
        return {total, selected};
    };
    for (int i = 0; i < tree_->topLevelItemCount(); ++i)
        visit(tree_->topLevelItem(i), false);
    treeUpdating_ = false;
}

void AppWindow::updateSelectionCount()
{
    if (!selectionCount_)
        return;
    const QStringList files = selectedFilePaths();
    selectionCount_->setText(QStringLiteral("Выбрано файлов: %1").arg(files.size()));
    if (files.isEmpty())
        selectionDetail_->setText(treeEntryMap_.isEmpty()
            ? QStringLiteral("Выбери репозиторий слева, чтобы загрузить дерево")
            : QStringLiteral("Отметь папку для выбора её содержимого или отдельный файл"));
    else if (selectedFolders_.size() == 1)
        selectionDetail_->setText(QStringLiteral("Выбрана папка: %1 · файлов: %2").arg(*selectedFolders_.cbegin()).arg(files.size()));
    else if (!selectedFolders_.isEmpty())
        selectionDetail_->setText(QStringLiteral("Выбрано папок: %1 · файлов: %2").arg(selectedFolders_.size()).arg(files.size()));
    else
        selectionDetail_->setText(QStringLiteral("Выбранные файлы: %1").arg(files.size()));

    downloadButton_->setEnabled(!files.isEmpty() && !token_.isEmpty() && !downloadPath_.isEmpty());
    bool trackable = selectedFolders_.size() == 1 && !files.isEmpty();
    if (trackable) {
        const QString prefix = *selectedFolders_.cbegin() + QLatin1Char('/');
        for (const QString& path : files) {
            if (!path.startsWith(prefix)) {
                trackable = false;
                break;
            }
        }
    }
    trackButton_->setEnabled(trackable && !token_.isEmpty());
}

void AppWindow::selectAllFiles()
{
    selectedFiles_.clear();
    for (auto it = treeEntryMap_.cbegin(); it != treeEntryMap_.cend(); ++it)
        selectedFiles_.insert(it.key());
    selectedFolders_.clear();
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = tree_->topLevelItem(i);
        if (item->data(0, FolderRole).toBool())
            selectedFolders_.insert(item->data(0, PathRole).toString());
    }
    syncTreeChecks();
    updateSelectionCount();
}

void AppWindow::clearSelection()
{
    selectedFiles_.clear();
    selectedFolders_.clear();
    syncTreeChecks();
    updateSelectionCount();
}

void AppWindow::filterTree(const QString& query)
{
    const QString needle = query.trimmed();
    std::function<bool(QTreeWidgetItem*)> apply = [&](QTreeWidgetItem* item) {
        bool childMatch = false;
        for (int i = 0; i < item->childCount(); ++i)
            childMatch = apply(item->child(i)) || childMatch;
        const bool own = item->text(0).contains(needle, Qt::CaseInsensitive);
        const bool visible = needle.isEmpty() || own || childMatch;
        item->setHidden(!visible);
        if (!needle.isEmpty() && childMatch)
            item->setExpanded(true);
        return visible;
    };
    for (int i = 0; i < tree_->topLevelItemCount(); ++i)
        apply(tree_->topLevelItem(i));
}

void AppWindow::downloadSelected()
{
    if (token_.isEmpty() || selectedRepository_.isEmpty() || downloadPath_.isEmpty())
        return;
    const QStringList files = selectedFilePaths();
    if (files.isEmpty()) {
        showNotice(QStringLiteral("Ничего не выбрано"), QStringLiteral("Отметь один файл или папку, которую нужно скачать."));
        return;
    }
    QSet<QString> allowed;
    for (auto it = treeEntryMap_.cbegin(); it != treeEntryMap_.cend(); ++it)
        allowed.insert(it.key());
    for (const QString& path : files) {
        if (!allowed.contains(path)) {
            showNotice(QStringLiteral("Выбор изменился"), QStringLiteral("Список файлов не совпадает с текущим деревом репозитория. Обнови дерево и выбери файлы заново."));
            return;
        }
    }
    const QMap<QString, QString> mapping = Backend::buildDownloadMapping(files, selectedFolders_);
    int existing = 0;
    QStringList preview;
    for (auto it = mapping.cbegin(); it != mapping.cend(); ++it) {
        const QString target = QDir(downloadPath_).filePath(it.value());
        if (QFileInfo::exists(target))
            ++existing;
        if (preview.size() < 12)
            preview.push_back(it.key() + QStringLiteral("  →  ") + target);
    }
    if (mapping.size() > preview.size())
        preview.push_back(QStringLiteral("… и ещё %1 файлов").arg(mapping.size() - preview.size()));
    const QJsonObject repo = selectedRepository_;
    const QString branch = repo.value(QStringLiteral("default_branch")).toString(QStringLiteral("main"));
    const auto start = [this, mapping, repo, branch, allowed]() {
        startDownload(mapping, repo, branch, downloadPath_, allowed);
    };
    if (existing == 0) {
        start();
        return;
    }
    const QString message = QStringLiteral("Репозиторий: %1\nВетка: %2\nБудут скачаны только эти файлы (%3):\n\n%4\n\nФайлов для замены: %5\n\nПапка сохранения:\n%6\n\nПродолжить?")
        .arg(repo.value(QStringLiteral("full_name")).toString(), branch)
        .arg(mapping.size())
        .arg(preview.join(QLatin1Char('\n')))
        .arg(existing)
        .arg(downloadPath_);
    showConfirm(QStringLiteral("Подтверждение замены файлов"), message, start, QStringLiteral("Заменить"));
}

void AppWindow::startDownload(const QMap<QString, QString>& fileMap,
                              const QJsonObject& repository,
                              const QString& branch,
                              const QString& destination,
                              const QSet<QString>& allowedPaths)
{
    const QString token = token_;
    const QString repoName = repository.value(QStringLiteral("full_name")).toString();
    downloadButton_->setEnabled(false);
    trackButton_->setEnabled(false);
    repoRefreshButton_->setEnabled(false);
    tree_->setEnabled(false);
    downloadProgress_->setRange(0, qMax(1, fileMap.size()));
    downloadProgress_->setValue(0);
    downloadProgress_->show();
    if (mainStatus_)
        mainStatus_->setText(QStringLiteral("Подготавливаю загрузку..."));
    runAsync([this, token, repoName, branch, fileMap, destination, allowedPaths]() {
        const auto progress = [this](int current, int total, const QString& path) {
            QMetaObject::invokeMethod(this, [this, current, total, path]() {
                if (downloadProgress_) {
                    downloadProgress_->setRange(0, qMax(1, total));
                    downloadProgress_->setValue(current);
                }
                if (mainStatus_)
                    mainStatus_->setText(QStringLiteral("Загрузка %1/%2 · %3").arg(current).arg(total).arg(path));
            }, Qt::QueuedConnection);
        };
        return Backend::downloadFiles(token, repoName, branch, fileMap, destination, allowedPaths, progress);
    }, [this](const QVariantMap& result) {
        tree_->setEnabled(true);
        repoRefreshButton_->setEnabled(true);
        downloadProgress_->hide();
        updateSelectionCount();
        const QStringList failures = variantStringList(result.value(QStringLiteral("failures")));
        const QString message = QStringLiteral("Скачано: %1 из %2 файлов.").arg(result.value(QStringLiteral("completed")).toInt()).arg(result.value(QStringLiteral("total")).toInt());
        if (!failures.isEmpty()) {
            showNotice(QStringLiteral("Загрузка завершена с ошибками"), message + QStringLiteral("\n\n") + failures.mid(0, 10).join(QLatin1Char('\n')));
            if (mainStatus_)
                mainStatus_->setText(message + QStringLiteral(" Ошибок: ") + QString::number(failures.size()));
        } else {
            clearSelection();
            showNotice(QStringLiteral("Загрузка завершена"), message);
            if (mainStatus_)
                mainStatus_->setText(message);
        }
    }, [this](const QString& error) {
        tree_->setEnabled(true);
        repoRefreshButton_->setEnabled(true);
        downloadProgress_->hide();
        updateSelectionCount();
        if (mainStatus_)
            mainStatus_->setText(error);
        showNotice(QStringLiteral("Ошибка загрузки"), error);
    });
}

void AppWindow::loadTrackedAddons()
{
    const QByteArray data = settings_.value(QStringLiteral("tracked_addons")).toString().toUtf8();
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(data, &error);
    trackedAddons_.clear();
    if (error.error != QJsonParseError::NoError || !document.isArray())
        return;
    for (const QJsonValue& value : document.array()) {
        const QVariantMap record = value.toObject().toVariantMap();
        if (!record.value(QStringLiteral("id")).toString().isEmpty()
            && !record.value(QStringLiteral("repository")).toString().isEmpty()
            && !record.value(QStringLiteral("branch")).toString().isEmpty()
            && !record.value(QStringLiteral("folder")).toString().isEmpty()
            && !record.value(QStringLiteral("local_path")).toString().isEmpty())
            trackedAddons_.push_back(record);
    }
    refreshTrackedList();
}

void AppWindow::saveTrackedAddons()
{
    QJsonArray records;
    for (const QVariant& item : trackedAddons_)
        records.push_back(QJsonObject::fromVariantMap(item.toMap()));
    settings_.setValue(QStringLiteral("tracked_addons"), QString::fromUtf8(QJsonDocument(records).toJson(QJsonDocument::Compact)));
}

QVariantMap AppWindow::selectedTracker() const
{
    if (!trackedList_ || !trackedList_->currentItem())
        return {};
    const QString id = trackedList_->currentItem()->data(Qt::UserRole).toString();
    for (const QVariant& value : trackedAddons_) {
        const QVariantMap tracker = value.toMap();
        if (tracker.value(QStringLiteral("id")).toString() == id)
            return tracker;
    }
    return {};
}

void AppWindow::refreshTrackedList()
{
    if (!trackedList_)
        return;
    const QString selectedId = trackedList_->currentItem() ? trackedList_->currentItem()->data(Qt::UserRole).toString() : QString();
    trackedList_->clear();
    for (const QVariant& value : trackedAddons_) {
        const QVariantMap tracker = value.toMap();
        const QVariantMap pending = tracker.value(QStringLiteral("pending")).toMap();
        const QVariantMap changes = pending.value(QStringLiteral("changes")).toMap();
        const int pendingCount = changes.value(QStringLiteral("added")).toList().size() + changes.value(QStringLiteral("modified")).toList().size();
        const int removedCount = changes.value(QStringLiteral("removed")).toList().size();
        QString status = tracker.value(QStringLiteral("status")).toString();
        if (status.isEmpty())
            status = QStringLiteral("Отслеживается");
        if (!pending.isEmpty()) {
            status = QStringLiteral("Есть изменения: %1 файлов").arg(pendingCount);
            if (removedCount)
                status += QStringLiteral(", удалено в GitHub: %1").arg(removedCount);
        }
        const QString title = tracker.value(QStringLiteral("repository")).toString()
            + QLatin1Char('\n') + tracker.value(QStringLiteral("branch")).toString()
            + QStringLiteral(" · ") + tracker.value(QStringLiteral("folder")).toString();
        const QString detail = status + QStringLiteral("\nЛокально: ") + tracker.value(QStringLiteral("local_path")).toString();
        auto* item = new QListWidgetItem(title + QLatin1Char('\n') + detail);
        item->setData(Qt::UserRole, tracker.value(QStringLiteral("id")));
        item->setToolTip(title + QLatin1Char('\n') + tracker.value(QStringLiteral("local_path")).toString());
        item->setIcon(IconFactory::icon(pending.isEmpty() ? QStringLiteral("folder") : QStringLiteral("folder-check"),
                                        pending.isEmpty() ? QColor("#3fb950") : QColor("#e3b341"), 16));
        item->setSizeHint(QSize(600, 82));
        trackedList_->addItem(item);
        if (tracker.value(QStringLiteral("id")).toString() == selectedId)
            trackedList_->setCurrentItem(item);
    }
    if (trackedAddons_.isEmpty())
        trackedStatus_->setText(QStringLiteral("Пока нет отслеживаемых папок. Выбери папку в режиме скачивания и нажми «Отслеживать папку»."));
    else if (token_.isEmpty())
        trackedStatus_->setText(QStringLiteral("Подключи GitHub, чтобы проверять изменения."));
    else
        trackedStatus_->setText(QStringLiteral("Отслеживается папок: %1 · автоматическая проверка раз в 5 минут.").arg(trackedAddons_.size()));
    updateTrackerActions();
}

void AppWindow::updateTrackerActions()
{
    const QVariantMap tracker = selectedTracker();
    const bool selected = !tracker.isEmpty();
    const bool pending = !tracker.value(QStringLiteral("pending")).toMap().isEmpty();
    trackedUpdateButton_->setEnabled(selected && pending && !token_.isEmpty());
    trackedRemoveButton_->setEnabled(selected);
    trackedCheckButton_->setEnabled(!token_.isEmpty() && !trackedAddons_.isEmpty());
}

void AppWindow::trackSelectedFolder()
{
    if (token_.isEmpty() || selectedRepository_.isEmpty())
        return;
    const QStringList files = selectedFilePaths();
    if (selectedFolders_.size() != 1) {
        showNotice(QStringLiteral("Выбери одну папку"), QStringLiteral("Для отслеживания отметь галочкой ровно одну папку в дереве репозитория."));
        return;
    }
    const QString folder = *selectedFolders_.cbegin();
    const QString prefix = folder + QLatin1Char('/');
    if (files.isEmpty() || std::any_of(files.begin(), files.end(), [&](const QString& path) { return !path.startsWith(prefix); })) {
        showNotice(QStringLiteral("Папка не выбрана целиком"), QStringLiteral("Для отслеживания папки выбери её целиком, без отдельных файлов за её пределами."));
        return;
    }
    const QString repository = selectedRepository_.value(QStringLiteral("full_name")).toString();
    const QString branch = selectedRepository_.value(QStringLiteral("default_branch")).toString(QStringLiteral("main"));
    const QString id = repository + QLatin1Char('|') + branch + QLatin1Char('|') + folder;
    const QString target = QDir(downloadPath_).filePath(folder.section(QLatin1Char('/'), -1));
    const QString localPath = QFileDialog::getExistingDirectory(this, QStringLiteral("Выбери локальную папку аддона"),
                                                                 QFileInfo(target).isDir() ? target : downloadPath_,
                                                                 QFileDialog::ShowDirsOnly);
    if (localPath.isEmpty())
        return;
    const QVariantMap tracker{
        {QStringLiteral("id"), id},
        {QStringLiteral("repository"), repository},
        {QStringLiteral("branch"), branch},
        {QStringLiteral("folder"), folder},
        {QStringLiteral("local_path"), localPath}
    };
    mainStatus_->setText(QStringLiteral("Проверяю локальные файлы %1...").arg(folder));
    const QString token = token_;
    runAsync([token, repository, branch, folder, localPath]() {
        const QJsonArray entries = Backend::repositoryTree(token, repository, branch);
        const QMap<QString, QString> remote = Backend::folderSnapshot(entries, folder);
        if (remote.isEmpty())
            throw std::runtime_error("В выбранной папке не найдено файлов для отслеживания.");
        const QMap<QString, QString> local = Backend::localFolderSnapshot(localPath);
        return QVariantMap{
            {QStringLiteral("snapshot"), qmapToVariant(remote)},
            {QStringLiteral("local_changes"), Backend::compareLocalToRemote(remote, local)}
        };
    }, [this, tracker](const QVariantMap& result) mutable {
        QVariantMap record = tracker;
        const QVariantMap changes = result.value(QStringLiteral("local_changes")).toMap();
        const bool pending = !changes.value(QStringLiteral("added")).toList().isEmpty()
            || !changes.value(QStringLiteral("modified")).toList().isEmpty();
        record.insert(QStringLiteral("snapshot"), result.value(QStringLiteral("snapshot")));
        record.insert(QStringLiteral("pending"), pending ? QVariantMap{{QStringLiteral("snapshot"), result.value(QStringLiteral("snapshot"))},
                                                                       {QStringLiteral("changes"), changes}} : QVariantMap{});
        record.insert(QStringLiteral("prompted"), false);
        const int count = changes.value(QStringLiteral("added")).toList().size() + changes.value(QStringLiteral("modified")).toList().size();
        record.insert(QStringLiteral("status"), pending ? QStringLiteral("Нужно обновить локально: %1 файлов").arg(count) : QStringLiteral("Актуально"));
        record.insert(QStringLiteral("last_checked"), QDateTime::currentDateTime().toString(Qt::ISODate));
        bool replaced = false;
        for (int i = 0; i < trackedAddons_.size(); ++i) {
            if (trackedAddons_[i].toMap().value(QStringLiteral("id")).toString() == tracker.value(QStringLiteral("id")).toString()) {
                trackedAddons_[i] = record;
                replaced = true;
                break;
            }
        }
        if (!replaced)
            trackedAddons_.push_back(record);
        saveTrackedAddons();
        refreshTrackedList();
        navigate(PageTracked);
        if (pending)
            QTimer::singleShot(250, this, [this, id = tracker.value(QStringLiteral("id")).toString()]() { promptTrackerUpdate(id); });
        else
            showNotice(QStringLiteral("Папка отслеживается"), QStringLiteral("%1 закреплена. Содержимое локальных файлов совпадает с GitHub.").arg(tracker.value(QStringLiteral("folder")).toString()));
    }, [this](const QString& error) {
        mainStatus_->setText(error);
        showNotice(QStringLiteral("Не удалось включить отслеживание"), error);
    });
}

void AppWindow::checkTrackedUpdates()
{
    if (token_.isEmpty() || trackedAddons_.isEmpty())
        return;
    QMap<QString, QVariantList> groups;
    for (const QVariant& value : trackedAddons_) {
        const QVariantMap tracker = value.toMap();
        const QString key = tracker.value(QStringLiteral("repository")).toString() + QLatin1Char('|') + tracker.value(QStringLiteral("branch")).toString();
        groups[key].push_back(tracker);
    }
    const QString token = token_;
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        const QString groupKey = it.key();
        if (trackerChecks_.contains(groupKey))
            continue;
        trackerChecks_.insert(groupKey);
        const QVariantList trackers = it.value();
        const QVariantMap first = trackers.first().toMap();
        const QString repository = first.value(QStringLiteral("repository")).toString();
        const QString branch = first.value(QStringLiteral("branch")).toString();
        runAsync([token, repository, branch, trackers]() {
            const QJsonArray entries = Backend::repositoryTree(token, repository, branch);
            QVariantMap results;
            for (const QVariant& value : trackers) {
                const QVariantMap tracker = value.toMap();
                const QString folder = tracker.value(QStringLiteral("folder")).toString();
                const QString id = tracker.value(QStringLiteral("id")).toString();
                const QMap<QString, QString> remote = Backend::folderSnapshot(entries, folder);
                const QMap<QString, QString> local = Backend::localFolderSnapshot(tracker.value(QStringLiteral("local_path")).toString());
                results.insert(id, QVariantMap{{QStringLiteral("snapshot"), qmapToVariant(remote)},
                                                {QStringLiteral("local_changes"), Backend::compareLocalToRemote(remote, local)}});
            }
            return QVariantMap{{QStringLiteral("results"), results}};
        }, [this, groupKey](const QVariantMap& result) {
            trackerChecks_.remove(groupKey);
            const QVariantMap results = result.value(QStringLiteral("results")).toMap();
            for (auto it = results.cbegin(); it != results.cend(); ++it) {
                const QVariantMap value = it.value().toMap();
                trackedSnapshotReceived(it.key(), value.value(QStringLiteral("snapshot")).toMap(), value.value(QStringLiteral("local_changes")).toMap());
            }
        }, [this, groupKey](const QString& error) {
            trackerChecks_.remove(groupKey);
            for (int i = 0; i < trackedAddons_.size(); ++i) {
                QVariantMap tracker = trackedAddons_[i].toMap();
                const QString key = tracker.value(QStringLiteral("repository")).toString() + QLatin1Char('|') + tracker.value(QStringLiteral("branch")).toString();
                if (key == groupKey && tracker.value(QStringLiteral("pending")).toMap().isEmpty()) {
                    tracker.insert(QStringLiteral("status"), QStringLiteral("Ошибка проверки: ") + error);
                    trackedAddons_[i] = tracker;
                }
            }
            saveTrackedAddons();
            refreshTrackedList();
        });
    }
}

void AppWindow::trackedSnapshotReceived(const QString& id, const QVariantMap& snapshot, const QVariantMap& localChanges)
{
    for (int i = 0; i < trackedAddons_.size(); ++i) {
        QVariantMap tracker = trackedAddons_[i].toMap();
        if (tracker.value(QStringLiteral("id")).toString() != id)
            continue;
        const QVariantMap oldSnapshot = tracker.value(QStringLiteral("snapshot")).toMap();
        const QVariantMap remoteChanges = Backend::compareSnapshots(variantToQMap(oldSnapshot), variantToQMap(snapshot));
        QVariantMap changes{
            {QStringLiteral("added"), localChanges.value(QStringLiteral("added"))},
            {QStringLiteral("modified"), localChanges.value(QStringLiteral("modified"))},
            {QStringLiteral("removed"), remoteChanges.value(QStringLiteral("removed"))}
        };
        const bool hasChanges = !changes.value(QStringLiteral("added")).toList().isEmpty()
            || !changes.value(QStringLiteral("modified")).toList().isEmpty()
            || !changes.value(QStringLiteral("removed")).toList().isEmpty();
        QVariantMap previousPending = tracker.value(QStringLiteral("pending")).toMap();
        if (!hasChanges) {
            tracker.insert(QStringLiteral("pending"), QVariantMap{});
            tracker.insert(QStringLiteral("prompted"), false);
            tracker.insert(QStringLiteral("status"), QStringLiteral("Актуально"));
        } else {
            if (previousPending.value(QStringLiteral("snapshot")).toMap() != snapshot
                || previousPending.value(QStringLiteral("changes")).toMap() != changes) {
                tracker.insert(QStringLiteral("pending"), QVariantMap{{QStringLiteral("snapshot"), snapshot}, {QStringLiteral("changes"), changes}});
                tracker.insert(QStringLiteral("prompted"), false);
            }
            const int count = changes.value(QStringLiteral("added")).toList().size() + changes.value(QStringLiteral("modified")).toList().size();
            QString status = QStringLiteral("Есть расхождения: %1 файлов").arg(count);
            const int removed = changes.value(QStringLiteral("removed")).toList().size();
            if (removed)
                status += QStringLiteral(", удалено в GitHub: %1").arg(removed);
            tracker.insert(QStringLiteral("status"), status);
        }
        tracker.insert(QStringLiteral("last_checked"), QDateTime::currentDateTime().toString(Qt::ISODate));
        trackedAddons_[i] = tracker;
        saveTrackedAddons();
        refreshTrackedList();
        if (!tracker.value(QStringLiteral("pending")).toMap().isEmpty()
            && !tracker.value(QStringLiteral("prompted")).toBool()
            && !modalOverlay_->isVisible()) {
            QTimer::singleShot(250, this, [this, id]() { promptTrackerUpdate(id); });
        }
        return;
    }
}

void AppWindow::promptTrackerUpdate(const QString& id)
{
    QVariantMap tracker;
    for (const QVariant& value : trackedAddons_) {
        if (value.toMap().value(QStringLiteral("id")).toString() == id) {
            tracker = value.toMap();
            break;
        }
    }
    if (tracker.isEmpty() || tracker.value(QStringLiteral("pending")).toMap().isEmpty() || modalOverlay_->isVisible())
        return;
    QVariantMap pending = tracker.value(QStringLiteral("pending")).toMap();
    QVariantMap changes = pending.value(QStringLiteral("changes")).toMap();
    const QStringList added = variantStringList(changes.value(QStringLiteral("added")));
    const QStringList modified = variantStringList(changes.value(QStringLiteral("modified")));
    const QStringList removed = variantStringList(changes.value(QStringLiteral("removed")));
    QStringList preview = added + modified;
    if (preview.size() > 12) {
        preview = preview.mid(0, 12);
        preview.push_back(QStringLiteral("… и ещё %1 файлов").arg(added.size() + modified.size() - 12));
    }
    if (preview.isEmpty())
        preview.push_back(QStringLiteral("Файлы в папке удалены из GitHub."));
    const QString message = QStringLiteral("Аддон: %1\nРепозиторий: %2\n\nНовых файлов: %3\nИзменённых файлов: %4\nУдалённых в GitHub: %5\n\n%6\n\nБудут загружены только новые и изменённые файлы. Файлы, удалённые из GitHub, останутся на компьютере.")
        .arg(tracker.value(QStringLiteral("folder")).toString(),
             tracker.value(QStringLiteral("repository")).toString())
        .arg(added.size()).arg(modified.size()).arg(removed.size())
        .arg(preview.join(QLatin1Char('\n')));
    tracker.insert(QStringLiteral("prompted"), true);
    for (int i = 0; i < trackedAddons_.size(); ++i) {
        if (trackedAddons_[i].toMap().value(QStringLiteral("id")).toString() == id) {
            trackedAddons_[i] = tracker;
            break;
        }
    }
    saveTrackedAddons();
    showModal(QStringLiteral("Обнаружены изменения аддона"), message, {
        {QStringLiteral("Позже"), [this, id]() { deferTrackedUpdate(id); }},
        {QStringLiteral("Подтвердить замену"), [this, id]() { applyTrackedUpdate(id); }}
    });
}

void AppWindow::deferTrackedUpdate(const QString& id)
{
    for (int i = 0; i < trackedAddons_.size(); ++i) {
        QVariantMap tracker = trackedAddons_[i].toMap();
        if (tracker.value(QStringLiteral("id")).toString() == id) {
            tracker.insert(QStringLiteral("prompted"), true);
            trackedAddons_[i] = tracker;
            break;
        }
    }
    saveTrackedAddons();
    refreshTrackedList();
    hideModal();
}

void AppWindow::applyTrackedUpdate(const QString& id)
{
    int trackerIndex = -1;
    QVariantMap tracker;
    for (int i = 0; i < trackedAddons_.size(); ++i) {
        const QVariantMap candidate = trackedAddons_[i].toMap();
        if (candidate.value(QStringLiteral("id")).toString() == id) {
            trackerIndex = i;
            tracker = candidate;
            break;
        }
    }
    if (trackerIndex < 0 || tracker.value(QStringLiteral("pending")).toMap().isEmpty() || token_.isEmpty()) {
        hideModal();
        return;
    }
    const QVariantMap pending = tracker.value(QStringLiteral("pending")).toMap();
    const QVariantMap changes = pending.value(QStringLiteral("changes")).toMap();
    const QStringList changed = variantStringList(changes.value(QStringLiteral("added"))) + variantStringList(changes.value(QStringLiteral("modified")));
    const QVariantMap newSnapshot = pending.value(QStringLiteral("snapshot")).toMap();
    const QMap<QString, QString> map = Backend::trackedRemotePaths(tracker.value(QStringLiteral("folder")).toString(), changed);
    hideModal();
    if (map.isEmpty()) {
        tracker.insert(QStringLiteral("snapshot"), newSnapshot);
        tracker.insert(QStringLiteral("pending"), QVariantMap{});
        tracker.insert(QStringLiteral("prompted"), false);
        tracker.insert(QStringLiteral("status"), QStringLiteral("Актуально · локальные файлы оставлены"));
        trackedAddons_[trackerIndex] = tracker;
        saveTrackedAddons();
        refreshTrackedList();
        return;
    }

    QMap<QString, QString> fileMap = map;
    QSet<QString> allowed;
    for (auto it = map.cbegin(); it != map.cend(); ++it)
        allowed.insert(it.key());
    const QString token = token_;
    const QString repository = tracker.value(QStringLiteral("repository")).toString();
    const QString branch = tracker.value(QStringLiteral("branch")).toString();
    const QString destination = tracker.value(QStringLiteral("local_path")).toString();
    trackedCheckButton_->setEnabled(false);
    trackedUpdateButton_->setEnabled(false);
    runAsync([this, token, repository, branch, fileMap, destination, allowed]() {
        const auto progress = [this](int current, int total, const QString& path) {
            QMetaObject::invokeMethod(this, [this, current, total, path]() {
                if (mainStatus_)
                    mainStatus_->setText(QStringLiteral("Обновление аддона %1/%2 · %3").arg(current).arg(total).arg(path));
            }, Qt::QueuedConnection);
        };
        return Backend::downloadFiles(token, repository, branch, fileMap, destination, allowed, progress);
    }, [this, trackerIndex, tracker, newSnapshot, changes](const QVariantMap& result) mutable {
        const QStringList failures = variantStringList(result.value(QStringLiteral("failures")));
        if (!failures.isEmpty()) {
            QVariantMap record = trackedAddons_[trackerIndex].toMap();
            record.insert(QStringLiteral("status"), QStringLiteral("Ошибка обновления"));
            trackedAddons_[trackerIndex] = record;
            saveTrackedAddons();
            refreshTrackedList();
            trackedCheckButton_->setEnabled(true);
            showNotice(QStringLiteral("Не все файлы обновлены"),
                       QStringLiteral("Скачано: %1 из %2 файлов. Контрольная версия не изменена, чтобы можно было повторить попытку.\n\n%3")
                           .arg(result.value(QStringLiteral("completed")).toInt()).arg(result.value(QStringLiteral("total")).toInt())
                           .arg(failures.mid(0, 10).join(QLatin1Char('\n'))));
            return;
        }
        QVariantMap record = trackedAddons_[trackerIndex].toMap();
        record.insert(QStringLiteral("snapshot"), newSnapshot);
        record.insert(QStringLiteral("pending"), QVariantMap{});
        record.insert(QStringLiteral("prompted"), false);
        const int removed = changes.value(QStringLiteral("removed")).toList().size();
        record.insert(QStringLiteral("status"), removed ? QStringLiteral("Актуально · удалено в GitHub: %1, локальные файлы оставлены").arg(removed) : QStringLiteral("Актуально"));
        record.insert(QStringLiteral("last_checked"), QDateTime::currentDateTime().toString(Qt::ISODate));
        trackedAddons_[trackerIndex] = record;
        saveTrackedAddons();
        refreshTrackedList();
        trackedCheckButton_->setEnabled(true);
        showNotice(QStringLiteral("Аддон обновлён"),
                   QStringLiteral("Загружено изменённых и новых файлов: %1. Удалённые на GitHub файлы не удалялись с компьютера.").arg(result.value(QStringLiteral("completed")).toInt()));
    }, [this](const QString& error) {
        trackedCheckButton_->setEnabled(true);
        showNotice(QStringLiteral("Ошибка обновления аддона"), error);
    });
}

void AppWindow::removeSelectedTracker()
{
    const QVariantMap tracker = selectedTracker();
    if (tracker.isEmpty())
        return;
    const QString id = tracker.value(QStringLiteral("id")).toString();
    showConfirm(QStringLiteral("Открепить папку"),
                QStringLiteral("Перестать отслеживать %1 из %2? Локальные файлы не будут удалены.")
                    .arg(tracker.value(QStringLiteral("folder")).toString(), tracker.value(QStringLiteral("repository")).toString()),
                [this, id]() {
                    for (int i = trackedAddons_.size() - 1; i >= 0; --i) {
                        if (trackedAddons_[i].toMap().value(QStringLiteral("id")).toString() == id)
                            trackedAddons_.removeAt(i);
                    }
                    saveTrackedAddons();
                    refreshTrackedList();
                }, QStringLiteral("Открепить"));
}

void AppWindow::chooseDownloadFolder()
{
    const QString selected = QFileDialog::getExistingDirectory(this, QStringLiteral("Папка загрузок"), downloadPath_.isEmpty() ? QDir::homePath() : downloadPath_, QFileDialog::ShowDirsOnly);
    if (!selected.isEmpty())
        setDownloadFolder(selected);
}

void AppWindow::setDownloadFolder(const QString& path)
{
    downloadPath_ = QDir(path).absolutePath();
    QDir().mkpath(downloadPath_);
    settings_.setValue(QStringLiteral("download_path"), downloadPath_);
    if (sidebarPath_)
        sidebarPath_->setText(downloadPath_);
    if (settingsPathEdit_)
        settingsPathEdit_->setText(downloadPath_);
    updateSelectionCount();
}

void AppWindow::chooseGmodFolder()
{
    const QString selected = QFileDialog::getExistingDirectory(this, QStringLiteral("Выберите конечную папку addons — GarrysMod/garrysmod/addons"),
                                                                addonsPath_.isEmpty() ? QDir::homePath() : addonsPath_,
                                                                QFileDialog::ShowDirsOnly);
    if (selected.isEmpty())
        return;
    addonsPath_ = selected;
    settings_.setValue(QStringLiteral("gmod_addons_path"), addonsPath_);
    refreshGmodInstallation();
}

void AppWindow::refreshGmodInstallation()
{
    ++gameRequestId_;
    const int request = gameRequestId_;
    gameTimer_.stop();
    gameExecutable_.clear();
    gameProcessNames_.clear();
    gamePhase_ = QStringLiteral("idle");
    if (gamePathEdit_)
        gamePathEdit_->setText(addonsPath_);
    if (addonsPath_.isEmpty()) {
        gameInstallStatus_->setText(QStringLiteral("Папка игры не выбрана."));
        applyGmodMaps({});
        gameLaunchButton_->setEnabled(false);
        updateWelcomeFlow();
        return;
    }
    gameInstallStatus_->setText(QStringLiteral("Проверяю установку и ищу карты..."));
    gameLaunchButton_->setEnabled(false);
    updateWelcomeFlow();
    const QString path = addonsPath_;
    runAsync([path]() {
        const auto installation = GameManager::findInstallation(path);
        return QVariantMap{
            {QStringLiteral("game_root"), installation.root},
            {QStringLiteral("executable"), installation.executable},
            {QStringLiteral("process_names"), installation.processNames},
            {QStringLiteral("maps"), GameManager::findMaps(path)},
            {QStringLiteral("running"), GameManager::isProcessRunning(installation.processNames)}
        };
    }, [this, request](const QVariantMap& result) {
        if (request != gameRequestId_)
            return;
        applyGmodInstallation(result);
    }, [this, request](const QString& error) {
        if (request != gameRequestId_)
            return;
        gameExecutable_.clear();
        gameProcessNames_.clear();
        gameInstallStatus_->setText(error);
        gameStatus_->setText(error);
        gameLaunchButton_->setEnabled(false);
        applyGmodMaps({});
        updateWelcomeFlow();
    });
}

void AppWindow::applyGmodInstallation(const QVariantMap& result)
{
    gameRoot_ = result.value(QStringLiteral("game_root")).toString();
    gameExecutable_ = result.value(QStringLiteral("executable")).toString();
    gameProcessNames_ = variantStringList(result.value(QStringLiteral("process_names")));
    applyGmodMaps(variantStringList(result.value(QStringLiteral("maps"))));
    gameInstallStatus_->setText(QStringLiteral("Найдена игра: %1 · %2").arg(QFileInfo(gameExecutable_).fileName(), gameRoot_));
    if (result.value(QStringLiteral("running")).toBool())
        setGmodRunning();
    else
        setGmodIdle(QStringLiteral("Установка найдена. Готов к запуску."));
    updateWelcomeFlow();
}

void AppWindow::applyGmodMaps(const QStringList& maps)
{
    if (!gameMapCompleter_)
        return;
    auto* model = new QStringListModel(maps, gameMapCompleter_);
    gameMapCompleter_->setModel(model);
    gameMapHint_->setText(maps.isEmpty()
        ? QStringLiteral("В garrysmod/maps пока не найдено файлов .bsp.")
        : QStringLiteral("Найдено карт: %1 · вводи название, например gm").arg(maps.size()));
}

void AppWindow::saveGmodPreferences()
{
    if (!gameMapEdit_)
        return;
    gameMap_ = gameMapEdit_->text().trimmed();
    gameMode_ = gameModeCombo_->currentData().toString();
    gameResolution_ = gameResolutionCombo_->currentData().toString();
    settings_.setValue(QStringLiteral("gmod_map"), gameMap_);
    settings_.setValue(QStringLiteral("gmod_display_mode"), gameMode_);
    settings_.setValue(QStringLiteral("gmod_resolution"), gameResolution_);
}

void AppWindow::setGmodPhase(const QString& phase, const QString& status)
{
    gamePhase_ = phase;
    gameStatus_->setText(status);
    const bool enabled = phase == QStringLiteral("idle") && !gameExecutable_.isEmpty();
    gameLaunchButton_->setEnabled(enabled);
    gameLaunchButton_->setProperty("gameState", phase == QStringLiteral("running") ? QStringLiteral("running")
        : (phase == QStringLiteral("idle") ? QStringLiteral("idle") : QStringLiteral("waiting")));
    gameLaunchButton_->style()->unpolish(gameLaunchButton_);
    gameLaunchButton_->style()->polish(gameLaunchButton_);
    if (phase == QStringLiteral("running"))
        gameLaunchButton_->setText(QStringLiteral("GARRY'S MOD УЖЕ ЗАПУЩЕН"));
    else if (phase == QStringLiteral("waiting_steam"))
        gameLaunchButton_->setText(QStringLiteral("ЗАПУСКАЕТСЯ STEAM..."));
    else if (phase == QStringLiteral("waiting_game"))
        gameLaunchButton_->setText(QStringLiteral("ЗАПУСКАЕТСЯ GARRY'S MOD..."));
    else if (phase == QStringLiteral("checking"))
        gameLaunchButton_->setText(QStringLiteral("ПОДГОТОВКА ЗАПУСКА..."));
    else
        gameLaunchButton_->setText(QStringLiteral("ЗАПУСТИТЬ GARRY'S MOD"));
    if (phase == QStringLiteral("idle") || phase == QStringLiteral("running")
        || phase == QStringLiteral("waiting_steam") || phase == QStringLiteral("waiting_game"))
        gameTimer_.start();
    else
        gameTimer_.stop();
}

void AppWindow::setGmodIdle(const QString& status)
{
    setGmodPhase(QStringLiteral("idle"), status.isEmpty() ? QStringLiteral("Игра не запущена.") : status);
}

void AppWindow::setGmodRunning()
{
    setGmodPhase(QStringLiteral("running"), QStringLiteral("Игра запущена. Повторный запуск заблокирован."));
}

void AppWindow::launchGmod()
{
    if (gamePhase_ != QStringLiteral("idle"))
        return;
    saveGmodPreferences();
    const QString path = addonsPath_;
    const QString map = gameMap_;
    const QString mode = gameMode_;
    const QString resolution = gameResolution_;
    setGmodPhase(QStringLiteral("checking"), QStringLiteral("Проверяю состояние игры и подготавливаю запуск..."));
    gameTimer_.stop();
    runAsync([path, map, mode, resolution]() {
        return GameManager::prepareLaunch(path, map, mode, resolution);
    }, [this](const QVariantMap& result) {
        gameRoot_ = result.value(QStringLiteral("game_root")).toString();
        gameExecutable_ = result.value(QStringLiteral("executable")).toString();
        gameProcessNames_ = variantStringList(result.value(QStringLiteral("process_names")));
        gameLaunchUrl_ = result.value(QStringLiteral("launch_url")).toString();
        if (result.value(QStringLiteral("game_running")).toBool()) {
            setGmodRunning();
            return;
        }
        gameLaunchStartedAt_ = QDateTime::currentMSecsSinceEpoch();
        steamSeenAt_ = 0;
        gameLaunchAttempts_ = 0;
        gameLaunchLastAttempt_ = 0;
        if (result.value(QStringLiteral("steam_running")).toBool()) {
            gamePhase_ = QStringLiteral("waiting_steam");
            gameStatus_->setText(QStringLiteral("Проверяю готовность Steam..."));
            gameTimer_.start();
        } else {
            gamePhase_ = QStringLiteral("waiting_steam");
            gameStatus_->setText(QStringLiteral("Открываю Steam и ожидаю полной загрузки клиента..."));
            QDesktopServices::openUrl(QUrl(QStringLiteral("steam://open/main")));
            gameTimer_.start();
        }
        setGmodPhase(QStringLiteral("waiting_steam"), gameStatus_->text());
    }, [this](const QString& error) {
        setGmodIdle(QStringLiteral("Не удалось подготовить запуск: ") + error);
    });
}

void AppWindow::sendGmodSteamCommand()
{
    if (gamePhase_ != QStringLiteral("waiting_steam") && gamePhase_ != QStringLiteral("waiting_game"))
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (gameLaunchLastAttempt_ && now - gameLaunchLastAttempt_ < 22000)
        return;
    gameLaunchLastAttempt_ = now;
    if (!QDesktopServices::openUrl(QUrl(gameLaunchUrl_))) {
        gameStatus_->setText(QStringLiteral("Steam пока не принял команду. Повторю автоматически..."));
        return;
    }
    ++gameLaunchAttempts_;
    if (gamePhase_ != QStringLiteral("waiting_game"))
        gameLaunchStartedAt_ = now;
    setGmodPhase(QStringLiteral("waiting_game"),
                 QStringLiteral("Команда передана Steam (%1/8). Ожидаю процесс Garry's Mod...").arg(gameLaunchAttempts_));
}

void AppWindow::pollGmodState()
{
    if (gamePollInProgress_)
        return;
    QStringList names;
    if (gamePhase_ == QStringLiteral("waiting_steam"))
        names = {QStringLiteral("steam.exe")};
    else
        names = gameProcessNames_;
    if (names.isEmpty())
        return;
    gamePollInProgress_ = true;
    const QString phase = gamePhase_;
    runAsync([names]() {
        return QVariantMap{{QStringLiteral("running"), GameManager::isProcessRunning(names)}};
    }, [this, phase](const QVariantMap& result) {
        gamePollInProgress_ = false;
        if (gamePhase_ != phase)
            return;
        const bool running = result.value(QStringLiteral("running")).toBool();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (phase == QStringLiteral("waiting_steam")) {
            if (running) {
                if (!steamSeenAt_)
                    steamSeenAt_ = now;
                else if (now - steamSeenAt_ >= 8000)
                    sendGmodSteamCommand();
            } else {
                steamSeenAt_ = 0;
            }
            if (now - gameLaunchStartedAt_ > 180000)
                setGmodIdle(QStringLiteral("Steam не завершил запуск за отведённое время. Проверь клиент и повтори запуск."));
        } else if (phase == QStringLiteral("waiting_game")) {
            if (running) {
                setGmodRunning();
            } else if (now - gameLaunchStartedAt_ > 210000) {
                setGmodIdle(QStringLiteral("Garry's Mod не появился в процессах. Проверь соглашение Steam и статус игры, затем повтори запуск."));
            } else if (gameLaunchAttempts_ < 8 && now - gameLaunchLastAttempt_ >= 22000) {
                sendGmodSteamCommand();
            }
        } else if (phase == QStringLiteral("running")) {
            if (!running)
                setGmodIdle(QStringLiteral("Garry's Mod закрыт. Теперь игру можно запустить снова."));
        } else if (phase == QStringLiteral("idle") && running) {
            setGmodRunning();
        }
    }, [this](const QString&) {
        gamePollInProgress_ = false;
    });
}

void AppWindow::checkForUpdates()
{
    if (updatePhase_ == QStringLiteral("checking") || updatePhase_ == QStringLiteral("downloading"))
        return;
    updatePhase_ = QStringLiteral("checking");
    updateStatusLabel_->setText(QStringLiteral("Проверяю GitHub Releases..."));
    updateDetailLabel_->clear();
    updateCheckButton_->setEnabled(false);
    updateActionButton_->setEnabled(false);
    const QString currentVersion = QCoreApplication::applicationVersion().trimmed();
    runAsync([currentVersion]() {
        return Backend::checkLatestRelease(currentVersion);
    }, [this](const QVariantMap& result) {
        updateCheckFinished(result);
    }, [this](const QString& error) {
        updatePhase_ = QStringLiteral("error");
        updateCheckButton_->setEnabled(true);
        updateActionButton_->setText(QStringLiteral("Проверить снова"));
        updateActionButton_->setEnabled(false);
        updateStatusLabel_->setText(QStringLiteral("Не удалось проверить обновления."));
        updateDetailLabel_->setText(error);
        updateTitleButton_->hide();
    });
}

void AppWindow::updateCheckFinished(const QVariantMap& result)
{
    updateRelease_ = result;
    updateCheckButton_->setEnabled(true);
    QString currentVersion = result.value(QStringLiteral("current_version")).toString();
    if (currentVersion.isEmpty())
        currentVersion = QCoreApplication::applicationVersion();
    updateVersionLabel_->setText(QStringLiteral("Установлена версия v%1").arg(currentVersion));
    if (result.value(QStringLiteral("update_available")).toBool()) {
        const QString version = result.value(QStringLiteral("latest_version")).toString();
        updatePhase_ = QStringLiteral("available");
        updateStatusLabel_->setText(QStringLiteral("Доступна новая версия v") + version + QLatin1Char('.'));
        updateDetailLabel_->setText(QStringLiteral("Нажми «Скачать обновление». После проверки EXE появится кнопка перезапуска."));
        updateActionButton_->setText(QStringLiteral("Скачать v") + version);
        updateActionButton_->setEnabled(true);
        updateTitleButton_->setText(QStringLiteral("Доступно v") + version);
        updateTitleButton_->show();
    } else {
        updatePhase_ = QStringLiteral("up_to_date");
        updateStatusLabel_->setText(QStringLiteral("Установлена последняя версия v%1.").arg(currentVersion));
        updateDetailLabel_->setText(result.value(QStringLiteral("release_url")).toString());
        updateActionButton_->setText(QStringLiteral("Нет обновлений"));
        updateActionButton_->setEnabled(false);
        updateTitleButton_->hide();
    }
}

void AppWindow::downloadAppUpdate()
{
    if (updateRelease_.value(QStringLiteral("asset_url")).toString().isEmpty()) {
        checkForUpdates();
        return;
    }
    updatePhase_ = QStringLiteral("downloading");
    updateActionButton_->setEnabled(false);
    updateCheckButton_->setEnabled(false);
    updateActionButton_->setText(QStringLiteral("Скачивание..."));
    updateStatusLabel_->setText(QStringLiteral("Загружаю EXE с GitHub Releases..."));
    updateDetailLabel_->setText(QStringLiteral("Проверяется целостность скачанного файла."));
    updateProgressBar_->setRange(0, 100);
    updateProgressBar_->setValue(0);
    updateProgressBar_->show();
    const QString url = updateRelease_.value(QStringLiteral("asset_url")).toString();
    const QString digest = updateRelease_.value(QStringLiteral("digest")).toString();
    runAsync([this, url, digest]() {
        const auto progress = [this](int current, int total, const QString& detail) {
            QMetaObject::invokeMethod(this, [this, current, total, detail]() {
                updateProgress(current, total, detail);
            }, Qt::QueuedConnection);
        };
        return QVariantMap{{QStringLiteral("path"), Backend::downloadUpdate(url, digest, progress)}};
    }, [this](const QVariantMap& result) {
        updateDownloadFinished(result.value(QStringLiteral("path")).toString());
    }, [this](const QString& error) {
        updatePhase_ = updateRelease_.value(QStringLiteral("asset_url")).toString().isEmpty()
            ? QStringLiteral("error") : QStringLiteral("available");
        updateProgressBar_->hide();
        updateCheckButton_->setEnabled(true);
        updateActionButton_->setText(QStringLiteral("Повторить скачивание"));
        updateActionButton_->setEnabled(updatePhase_ == QStringLiteral("available"));
        updateStatusLabel_->setText(QStringLiteral("Не удалось скачать обновление."));
        updateDetailLabel_->setText(error);
    });
}

void AppWindow::updateProgress(qint64 current, qint64 total, const QString& detail)
{
    if (total > 0) {
        updateProgressBar_->setRange(0, 100);
        updateProgressBar_->setValue(qBound(0, static_cast<int>(current * 100 / total), 100));
    } else {
        updateProgressBar_->setRange(0, 0);
    }
    updateDetailLabel_->setText(detail);
}

void AppWindow::updateDownloadFinished(const QString& path)
{
    updateFile_ = path;
    updatePhase_ = QStringLiteral("downloaded");
    updateProgressBar_->hide();
    updateCheckButton_->setEnabled(true);
    updateActionButton_->setText(QStringLiteral("Перезапустить и обновить"));
    updateActionButton_->setEnabled(true);
    updateStatusLabel_->setText(QStringLiteral("Обновление скачано и проверено."));
    updateDetailLabel_->setText(QStringLiteral("Нажми «Перезапустить и обновить». Текущая версия сохранится в резервной копии на время замены."));
}

void AppWindow::applyAppUpdate()
{
    if (updateFile_.isEmpty())
        return;
    QString error;
    if (!Backend::launchUpdate(updateFile_, &error)) {
        showNotice(QStringLiteral("Ошибка обновления"), error);
        return;
    }
    updatePhase_ = QStringLiteral("installing");
    updateStatusLabel_->setText(QStringLiteral("Приложение перезапустится с новой версией."));
    updateActionButton_->setEnabled(false);
    updateActionButton_->setText(QStringLiteral("Перезапуск..."));
    QTimer::singleShot(500, qApp, &QCoreApplication::quit);
}


