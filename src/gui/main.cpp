// GayoSpace GUI 入口：无边框玻璃窗口 + 三版布局（TS-SW 第 5 节）。
// This software was written by Grayson Zheng.

#include <QApplication>
#include <QIcon>

#include "applogic/Version.h"
#include "gayospace_version.h"
#include "ui/AppSettings.h"
#include "ui/MainWindow.h"
#include "ui/ThemeManager.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    // TS-SW 第 7 节：回落路径依赖这三个名字，必须在任何 QSettings 之前设置
    QApplication::setOrganizationName(QStringLiteral("GayoSpace"));
    QApplication::setApplicationName(QStringLiteral("GayoSpace"));
    QApplication::setApplicationVersion(QString::fromLatin1(gayospace::kVersion));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app-icon-256.png")));

    gui::ThemeManager theme;
    gui::AppSettings settings(gui::AppSettings::defaultFilePath());
    theme.setMode(settings.themeMode());

    gui::MainWindow window(&theme, &settings);
    window.show();
    return app.exec();
}
