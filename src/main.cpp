#include "appwindow.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QIcon>

#ifndef APP_VERSION
#define APP_VERSION "0.0.0"
#endif

int main(int argc, char* argv[])
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Gamoda"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("github.com/gamooda"));
    QCoreApplication::setApplicationName(QStringLiteral("Git-Updater"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(APP_VERSION));

    QFont font(QStringLiteral("Segoe UI"));
    font.setHintingPreference(QFont::PreferFullHinting);
    application.setFont(font);
    application.setWindowIcon(QIcon(QStringLiteral(":/app.svg")));

    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly))
        application.setStyleSheet(QString::fromUtf8(style.readAll()));

    AppWindow window;
    window.show();
    return application.exec();
}
