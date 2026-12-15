// 会话配置实现：QSettings(IniFormat) + 便携目录写探测。
// This software was written by Grayson Zheng.

#include "ui/AppSettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace gui {

ConfigLocation resolveConfigLocation(const QString &appDirOverride, const QString &fallbackOverride)
{
    const QString appDir = appDirOverride.isEmpty() ? QCoreApplication::applicationDirPath() : appDirOverride;
    const QString portableDir = QDir(appDir).filePath(QStringLiteral("config"));

    QDir dir(portableDir);
    if (dir.mkpath(QStringLiteral("."))) {
        QTemporaryFile probe(dir.filePath(QStringLiteral("write_probe_XXXXXX.tmp")));
        if (probe.open()) {
            probe.close();
            return ConfigLocation{portableDir, true};
        }
    }

    QString fallbackDir = fallbackOverride;
    if (fallbackDir.isEmpty()) {
        fallbackDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    }
    if (fallbackDir.isEmpty()) {
        fallbackDir = QDir::homePath();
    }
    QDir(fallbackDir).mkpath(QStringLiteral("."));
    return ConfigLocation{fallbackDir, false};
}

AppSettings::AppSettings(const QString &filePath)
    : m_settings(std::make_unique<QSettings>(filePath, QSettings::IniFormat))
{
}

AppSettings::~AppSettings() = default;

QString AppSettings::defaultFilePath()
{
    return QDir(resolveConfigLocation().directory).filePath(QStringLiteral("gayospace.ini"));
}

ThemeMode AppSettings::themeMode() const
{
    const QString value = m_settings->value(QStringLiteral("appearance/theme"), QStringLiteral("dark")).toString();
    return ThemeManager::fromString(value, ThemeMode::Dark);
}

void AppSettings::setThemeMode(ThemeMode mode)
{
    m_settings->setValue(QStringLiteral("appearance/theme"), ThemeManager::toString(mode));
}

QString AppSettings::layoutId() const
{
    const QString value = m_settings->value(QStringLiteral("appearance/layout"), QStringLiteral("a")).toString();
    return value.trimmed().isEmpty() ? QStringLiteral("a") : value.trimmed().toLower();
}

void AppSettings::setLayoutId(const QString &id)
{
    m_settings->setValue(QStringLiteral("appearance/layout"), id);
}

int AppSettings::glassStrength() const
{
    return m_settings->value(QStringLiteral("appearance/glassStrength"), 60).toInt();
}

void AppSettings::setGlassStrength(int value)
{
    m_settings->setValue(QStringLiteral("appearance/glassStrength"), value);
}

bool AppSettings::performanceMode() const
{
    return m_settings->value(QStringLiteral("appearance/performanceMode"), false).toBool();
}

void AppSettings::setPerformanceMode(bool on)
{
    m_settings->setValue(QStringLiteral("appearance/performanceMode"), on);
}

void AppSettings::sync()
{
    m_settings->sync();
}

} // namespace gui
