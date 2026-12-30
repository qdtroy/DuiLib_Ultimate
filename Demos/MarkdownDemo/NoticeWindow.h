#pragma once
#include <windows.h>

namespace Sample {
/**
 * @brief 在独立窗口展示纯本地的通知排版样例。
 *
 * @param owner 示例的父窗口。
 * @param dark 是否采用深色主题。
 * @param check 隐藏自检时生成两个主题的常规与多语言示例图。
 * @return 窗口及阅读器是否初始化成功。
 */
bool ShowNotices(HWND owner, bool dark, bool check);
}
