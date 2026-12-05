// Qt Test：端口选择模型（R-365）——单一事实来源，三版下拉只是渲染。
// This software was written by Grayson Zheng.

#include <QSignalSpy>
#include <QtTest/QtTest>

#include "ui/PortSelection.h"

class PortTest : public QObject
{
    Q_OBJECT

private slots:
    void defaultPortComesFromCatalog();
    void setPortEmitsOnceAndKeepsValue();
    void samePortDoesNotEmit();
    void blankPortIsTolerated();
    void catalogIsSharedAndNonEmpty();
};

void PortTest::defaultPortComesFromCatalog()
{
    gui::PortSelection ports;
    QCOMPARE(ports.port(), gui::defaultPortName());
    QVERIFY(!ports.port().isEmpty());
    QVERIFY(gui::availablePortItems().contains(ports.port()));
}

void PortTest::setPortEmitsOnceAndKeepsValue()
{
    gui::PortSelection ports;
    QSignalSpy spy(&ports, &gui::PortSelection::changed);
    const QString target = gui::availablePortItems().last();
    ports.setPort(target);
    QCOMPARE(ports.port(), target);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), target);
}

void PortTest::samePortDoesNotEmit()
{
    gui::PortSelection ports;
    QSignalSpy spy(&ports, &gui::PortSelection::changed);
    ports.setPort(ports.port());
    QCOMPARE(spy.count(), 0);
}

void PortTest::blankPortIsTolerated()
{
    gui::PortSelection ports;
    QSignalSpy spy(&ports, &gui::PortSelection::changed);
    ports.setPort(QStringLiteral("   "));
    QCOMPARE(ports.port(), QString());
    QCOMPARE(spy.count(), 1);
}

void PortTest::catalogIsSharedAndNonEmpty()
{
    // 三版共用同一份候选文案（R-364）：否则切布局时状态栏文字会跳。
    const QStringList items = gui::availablePortItems();
    QVERIFY(items.size() >= 2);
    QCOMPARE(items.first(), gui::defaultPortName());
    for (const QString &item : items) {
        QVERIFY(!item.trimmed().isEmpty());
    }
}

QTEST_MAIN(PortTest)
#include "tst_port.moc"
