// Qt Test：ThemeManager（Dark / Light / 跟随系统）与 QSS 生成。
// This software was written by Grayson Zheng.

#include <QColor>
#include <QtTest/QtTest>

#include "ui/ThemeManager.h"

class ThemeTest : public QObject
{
    Q_OBJECT

private slots:
    void stringRoundTrip();
    void unknownStringFallsBack();
    void explicitModesResolveToThemselves();
    void tokensDifferBetweenModes();
    void styleSheetCarriesTokens();
    void changedSignalOnModeSwitch();
};

void ThemeTest::stringRoundTrip()
{
    QCOMPARE(gui::ThemeManager::fromString(QStringLiteral("dark")), gui::ThemeMode::Dark);
    QCOMPARE(gui::ThemeManager::fromString(QStringLiteral("light")), gui::ThemeMode::Light);
    QCOMPARE(gui::ThemeManager::fromString(QStringLiteral("auto")), gui::ThemeMode::Auto);

    QCOMPARE(gui::ThemeManager::toString(gui::ThemeMode::Dark), QStringLiteral("dark"));
    QCOMPARE(gui::ThemeManager::toString(gui::ThemeMode::Light), QStringLiteral("light"));
    QCOMPARE(gui::ThemeManager::toString(gui::ThemeMode::Auto), QStringLiteral("auto"));
}

void ThemeTest::unknownStringFallsBack()
{
    QCOMPARE(gui::ThemeManager::fromString(QStringLiteral("nonsense")), gui::ThemeMode::Dark);
    QCOMPARE(gui::ThemeManager::fromString(QString(), gui::ThemeMode::Light), gui::ThemeMode::Light);
}

void ThemeTest::explicitModesResolveToThemselves()
{
    gui::ThemeManager theme;
    theme.setMode(gui::ThemeMode::Dark);
    QCOMPARE(theme.resolvedMode(), gui::ThemeMode::Dark);
    theme.setMode(gui::ThemeMode::Light);
    QCOMPARE(theme.resolvedMode(), gui::ThemeMode::Light);
}

void ThemeTest::tokensDifferBetweenModes()
{
    gui::ThemeManager theme;
    theme.setMode(gui::ThemeMode::Dark);
    const QColor darkText = theme.tokens().textPrimary;
    const QColor darkPanel = theme.tokens().panel;
    theme.setMode(gui::ThemeMode::Light);
    const QColor lightText = theme.tokens().textPrimary;
    const QColor lightPanel = theme.tokens().panel;

    QVERIFY(darkText != lightText);
    QVERIFY(darkPanel != lightPanel);
    // 深色主题的文字应当比浅色主题的文字更亮
    QVERIFY(darkText.lightness() > lightText.lightness());
}

void ThemeTest::styleSheetCarriesTokens()
{
    gui::ThemeManager theme;
    theme.setMode(gui::ThemeMode::Dark);
    const QString darkQss = theme.styleSheet();
    QVERIFY(darkQss.contains(QStringLiteral("Panel")));
    QVERIFY(darkQss.contains(QStringLiteral("StatusBar")));
    QVERIFY(darkQss.contains(theme.tokens().textPrimary.name()));
    // 状态栏是唯一直接输出主题色的实心块，够证明 QSS 真的带上了当前令牌。
    QVERIFY(darkQss.contains(theme.tokens().statusBackground.name()));

    theme.setMode(gui::ThemeMode::Light);
    QVERIFY(theme.styleSheet() != darkQss);
}

void ThemeTest::changedSignalOnModeSwitch()
{
    gui::ThemeManager theme;
    theme.setMode(gui::ThemeMode::Dark);
    QSignalSpy spy(&theme, &gui::ThemeManager::changed);
    theme.setMode(gui::ThemeMode::Light);
    QCOMPARE(spy.count(), 1);
    // 同值设置不再发信号
    theme.setMode(gui::ThemeMode::Light);
    QCOMPARE(spy.count(), 1);
}

QTEST_MAIN(ThemeTest)
#include "tst_theme.moc"
