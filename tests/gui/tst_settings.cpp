// Qt Test：AppSettings 持久化与便携配置目录探测（TS-SW 第 7 节）。
// This software was written by Grayson Zheng.

#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "ui/AppSettings.h"

class SettingsTest : public QObject
{
    Q_OBJECT

private slots:
    void defaultsWhenFileMissing();
    void roundTripPersistsValues();
    void portableProbeAcceptsWritableDirectory();
};

void SettingsTest::defaultsWhenFileMissing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    gui::AppSettings settings(dir.filePath(QStringLiteral("missing.ini")));

    QCOMPARE(settings.themeMode(), gui::ThemeMode::Dark);
    QCOMPARE(settings.layoutId(), QStringLiteral("a"));
    QCOMPARE(settings.glassStrength(), 60);
    QCOMPARE(settings.performanceMode(), false);
}

void SettingsTest::roundTripPersistsValues()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("gayospace.ini"));

    {
        gui::AppSettings settings(path);
        settings.setThemeMode(gui::ThemeMode::Light);
        settings.setLayoutId(QStringLiteral("b"));
        settings.setGlassStrength(25);
        settings.setPerformanceMode(true);
        settings.sync();
    }
    gui::AppSettings reopened(path);
    QCOMPARE(reopened.themeMode(), gui::ThemeMode::Light);
    QCOMPARE(reopened.layoutId(), QStringLiteral("b"));
    QCOMPARE(reopened.glassStrength(), 25);
    QCOMPARE(reopened.performanceMode(), true);
}

void SettingsTest::portableProbeAcceptsWritableDirectory()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const gui::ConfigLocation location = gui::resolveConfigLocation(dir.path());
    QVERIFY(location.portable);
    QCOMPARE(location.directory, QDir(dir.path()).filePath(QStringLiteral("config")));
    QVERIFY(QDir(location.directory).exists());
}

QTEST_MAIN(SettingsTest)
#include "tst_settings.moc"
