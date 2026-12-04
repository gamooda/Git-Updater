#include "appwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFileInfo>
#include <QImage>
#include <QIcon>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <iostream>

static void settle()
{
    QCoreApplication::processEvents();
    QEventLoop loop;
    QTimer::singleShot(180, &loop, &QEventLoop::quit);
    loop.exec();
    QCoreApplication::processEvents();
}

static bool saveWindow(QWidget& window, const QString& path)
{
    QImage image(window.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor("#0d1117"));
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    window.render(&painter);
    painter.end();
    return image.save(path, "PNG");
}

static QTreeWidgetItem* findPath(QTreeWidgetItem* parent, const QString& path)
{
    if (!parent)
        return nullptr;
    if (parent->data(0, Qt::UserRole).toString() == path)
        return parent;
    for (int i = 0; i < parent->childCount(); ++i) {
        if (QTreeWidgetItem* found = findPath(parent->child(i), path))
            return found;
    }
    return nullptr;
}

static QTreeWidgetItem* findPath(QTreeWidget* tree, const QString& path)
{
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        if (QTreeWidgetItem* found = findPath(tree->topLevelItem(i), path))
            return found;
    }
    return nullptr;
}

static QPushButton* findButton(QWidget& window, const QString& text)
{
    const auto buttons = window.findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Gamoda"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("github.com/gamooda"));
    QCoreApplication::setApplicationName(QStringLiteral("Git-Updater-Screenshot-Capture"));
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));

    QString uiFontFamily;
    const QStringList fontPaths{
        QStringLiteral("C:/Windows/Fonts/segoeui.ttf"),
        QStringLiteral("C:/Windows/Fonts/arial.ttf"),
        QStringLiteral("C:/Windows/Fonts/tahoma.ttf")
    };
    for (const QString& path : fontPaths) {
        if (!QFileInfo::exists(path))
            continue;
        const int fontId = QFontDatabase::addApplicationFont(path);
        if (fontId < 0)
            continue;
        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        for (const QString& family : families) {
            if (QFontMetrics(QFont(family)).inFont(QChar(0x0416))) {
                uiFontFamily = family;
                break;
            }
        }
        if (!uiFontFamily.isEmpty())
            break;
    }
    if (uiFontFamily.isEmpty()) {
        std::cerr << "No installed font with Cyrillic glyphs was found." << std::endl;
        return 2;
    }

    QFont font(uiFontFamily);
    font.setHintingPreference(QFont::PreferFullHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
    application.setFont(font);
    application.setWindowIcon(QIcon(QStringLiteral(":/app.svg")));

    QFile style(QStringLiteral(":/style.qss"));
    if (!style.open(QIODevice::ReadOnly)) {
        std::cerr << "Could not load the application stylesheet." << std::endl;
        return 3;
    }
    QString styleSheet = QString::fromUtf8(style.readAll());
    styleSheet.replace(QStringLiteral("Segoe UI"), uiFontFamily);
    styleSheet.replace(QStringLiteral("Consolas"), uiFontFamily);
    application.setStyleSheet(styleSheet);

    const QString assetsDir = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QDir::current().filePath(QStringLiteral("assets"));
    const QString framesDir = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QDir(QDir::tempPath()).filePath(QStringLiteral("Git-Updater-demo-frames"));
    if (!QDir().mkpath(assetsDir) || !QDir().mkpath(framesDir)) {
        std::cerr << "Could not create screenshot output directories." << std::endl;
        return 3;
    }

    AppWindow window;
    window.prepareDocumentationPreview();
    window.resize(1360, 860);
    window.show();
    settle();

    auto saveFrame = [&](int number) {
        const QString path = QDir(framesDir).filePath(QStringLiteral("frame-%1.png").arg(number, 2, 10, QLatin1Char('0')));
        if (!saveWindow(window, path)) {
            std::cerr << "Failed to write " << path.toStdString() << std::endl;
            return false;
        }
        return true;
    };

    if (!saveFrame(1))
        return 4;

    QTreeWidget* tree = window.findChild<QTreeWidget*>(QStringLiteral("repositoryTree"));
    if (!tree)
        return 5;
    QTreeWidgetItem* lua = findPath(tree, QStringLiteral("lua"));
    QTreeWidgetItem* autorun = findPath(tree, QStringLiteral("lua/autorun"));
    if (!lua || !autorun)
        return 6;

    tree->expandItem(lua);
    tree->expandItem(autorun);
    settle();
    if (!saveFrame(2))
        return 7;

    autorun->setCheckState(0, Qt::Checked);
    settle();
    if (!saveFrame(3))
        return 8;
    if (!saveWindow(window, QDir(assetsDir).filePath(QStringLiteral("screenshot-download.png"))))
        return 9;

    QPushButton* tracked = findButton(window, QStringLiteral("Отслеживаемые аддоны"));
    if (!tracked)
        return 10;
    tracked->click();
    settle();
    if (!saveFrame(4) || !saveWindow(window, QDir(assetsDir).filePath(QStringLiteral("screenshot-tracked.png"))))
        return 11;

    QPushButton* settings = findButton(window, QStringLiteral("Настройки"));
    if (!settings)
        return 12;
    settings->click();
    settle();
    if (!saveFrame(5) || !saveWindow(window, QDir(assetsDir).filePath(QStringLiteral("screenshot-settings.png"))))
        return 13;

    QPushButton* game = findButton(window, QStringLiteral("Запустить GMod"));
    if (!game)
        return 14;
    game->click();
    settle();
    if (!saveFrame(6) || !saveWindow(window, QDir(assetsDir).filePath(QStringLiteral("screenshot-gmod.png"))))
        return 15;

    window.close();
    std::cout << "Captured 4 application screenshots and 6 interactive demo frames." << std::endl;
    return 0;
}
