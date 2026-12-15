// 布局标识归一实现。
// This software was written by Grayson Zheng.

#include "ui/LayoutIds.h"

namespace gui {

QString normalizeLayoutId(const QString &id)
{
    const QString value = id.trimmed().toLower();
    if (value == QLatin1String("b") || value == QLatin1String("c")) {
        return value;
    }
    return QStringLiteral("a");
}

int layoutIndexForId(const QString &id)
{
    const QString value = normalizeLayoutId(id);
    if (value == QLatin1String("b")) {
        return 1;
    }
    if (value == QLatin1String("c")) {
        return 2;
    }
    return 0;
}

QString layoutDisplayName(const QString &id)
{
    const int index = layoutIndexForId(id);
    if (index == 1) {
        return QStringLiteral("B · 左右工作台");
    }
    if (index == 2) {
        return QStringLiteral("C · 波形优先");
    }
    return QStringLiteral("A · 经典三栏");
}

} // namespace gui
