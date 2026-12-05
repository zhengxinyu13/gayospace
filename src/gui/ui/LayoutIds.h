// 布局标识归一：配置/菜单/快捷键三处共用同一套白名单（R-355）。
// This software was written by Grayson Zheng.

#pragma once

#include <QString>

namespace gui {

// 合法值只有 a / b / c；空串与任何脏值一律视作 a。
QString normalizeLayoutId(const QString &id);

// 0 = A 经典三栏，1 = B 左右工作台，2 = C 波形优先。
int layoutIndexForId(const QString &id);

// 状态栏/菜单文案，与 normalizeLayoutId 同源，不另做 fallback。
QString layoutDisplayName(const QString &id);

} // namespace gui
