#include "mainwindow.h"

#include <QApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("EpicJoy"));
    QCoreApplication::setApplicationName(QStringLiteral("MDRewriter"));
    // Taskbar and title bar icon. Without it Linux shows a generic icon unless the .desktop file is installed;
    // on Wayland the compositor finds the icon through the desktop file name (linux/mdrewriter.desktop).
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/mdrewriter.png")));
    QGuiApplication::setDesktopFileName(QStringLiteral("mdrewriter"));

    // Translations are compiled into the executable (see MDRewriter.pro); English is the source language.
    QTranslator qtTranslator;
    if (qtTranslator.load(QLocale(), QStringLiteral("qtbase"), QStringLiteral("_"),
                          QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        a.installTranslator(&qtTranslator);
    QTranslator translator;
    if (translator.load(QLocale(), QStringLiteral("MDRewriter"), QStringLiteral("_"), QStringLiteral(":/i18n")))
        a.installTranslator(&translator);

    MainWindow w;
    w.show();
    return a.exec();
}
