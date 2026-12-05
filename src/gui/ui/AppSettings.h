// 会话配置持久化（TS-SW 第 7 节）：便携模式 ./config，写探测失败回落用户目录。
// This software was written by Grayson Zheng.

#pragma once

#include <QString>

#include "ui/ThemeManager.h"

#include <memory>

class QSettings;

namespace gui {

struct ConfigLocation {
    QString directory;
    bool portable = false;
};

// 解析配置目录：先试 exe 同目录 ./config（便携模式），不可写则回落用户配置目录。
ConfigLocation resolveConfigLocation(const QString &appDirOverride = QString(),
                                     const QString &fallbackOverride = QString());

class AppSettings
{
public:
    explicit AppSettings(const QString &filePath);
    ~AppSettings();

    static QString defaultFilePath();

    ThemeMode themeMode() const;
    void setThemeMode(ThemeMode mode);

    QString layoutId() const;
    void setLayoutId(const QString &id);

    int glassStrength() const;
    void setGlassStrength(int value);

    bool performanceMode() const;
    void setPerformanceMode(bool on);

    void sync();

private:
    std::unique_ptr<QSettings> m_settings;
};

} // namespace gui
