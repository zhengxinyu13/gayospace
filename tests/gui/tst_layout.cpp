// Qt Test：布局标识白名单归一（R-355）。
// This software was written by Grayson Zheng.

#include <QtTest/QtTest>

#include "ui/LayoutIds.h"

class LayoutTest : public QObject
{
    Q_OBJECT

private slots:
    void validIdsKeepThemselves();
    void emptyFallsBackToClassic();
    void dirtyIdsNormalizeToClassic();
    void indexMatchesDisplayName();
    void caseAndWhitespaceAreTolerated();
};

void LayoutTest::validIdsKeepThemselves()
{
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("a")), QStringLiteral("a"));
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("b")), QStringLiteral("b"));
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("c")), QStringLiteral("c"));
}

void LayoutTest::emptyFallsBackToClassic()
{
    QCOMPARE(gui::normalizeLayoutId(QString()), QStringLiteral("a"));
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("   ")), QStringLiteral("a"));
}

void LayoutTest::dirtyIdsNormalizeToClassic()
{
    // 非法值过去会造成"显示 A、菜单三档全不勾、脏值写回 ini"（R-355）。
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("x")), QStringLiteral("a"));
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("ab")), QStringLiteral("a"));
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("0")), QStringLiteral("a"));
}

void LayoutTest::indexMatchesDisplayName()
{
    QCOMPARE(gui::layoutIndexForId(QStringLiteral("a")), 0);
    QCOMPARE(gui::layoutIndexForId(QStringLiteral("b")), 1);
    QCOMPARE(gui::layoutIndexForId(QStringLiteral("c")), 2);
    QCOMPARE(gui::layoutIndexForId(QStringLiteral("x")), 0);
    QVERIFY(gui::layoutDisplayName(QStringLiteral("x")).startsWith(QStringLiteral("A")));
}

void LayoutTest::caseAndWhitespaceAreTolerated()
{
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral(" B ")), QStringLiteral("b"));
    QCOMPARE(gui::normalizeLayoutId(QStringLiteral("C")), QStringLiteral("c"));
}

QTEST_MAIN(LayoutTest)
#include "tst_layout.moc"
