// 界面署名防删测试（AGENTS.md 第三节 / R-362）：逐字比对，一个字符都不能差。
// This software was written by Grayson Zheng.

#include <QLabel>
#include <QtTest>

#include "ui/Widgets.h"

namespace {

const QString kExpected = QStringLiteral("This software was written by Grayson Zheng.");

class CreditTest : public QObject
{
    Q_OBJECT

private slots:
    void creditLabelExists()
    {
        gui::StatusBarWidget bar;
        QVERIFY(bar.findChild<QLabel *>(QStringLiteral("CreditLabel")) != nullptr);
    }

    void creditTextIsExact()
    {
        gui::StatusBarWidget bar;
        auto *credit = bar.findChild<QLabel *>(QStringLiteral("CreditLabel"));
        QVERIFY(credit != nullptr);
        QCOMPARE(credit->text(), kExpected);
    }

    void creditHasNoStrayWhitespace()
    {
        gui::StatusBarWidget bar;
        auto *credit = bar.findChild<QLabel *>(QStringLiteral("CreditLabel"));
        QVERIFY(credit != nullptr);
        const QString text = credit->text();
        QCOMPARE(text.size(), kExpected.size());
        QCOMPARE(text, text.trimmed());
        QCOMPARE(text.count(QLatin1Char('.')), 1);
    }
};

} // namespace

QTEST_MAIN(CreditTest)

#include "tst_credit.moc"
