#pragma once
#include "UIMarkdown.h"

namespace Sample {
static const wchar_t article[] =
    L"# 离线地图快速入门\n"
    L"\n"
    L"出发前下载**云岚湖环线**的离线地图。即使途中没有网络，也能查看路线和沿途标记。\n"
    L"\n"
    L"![云岚湖](lake)\n"
    L"\n"
    L"## 下载路线包\n"
    L"\n"
    L"1. 打开[路线库](routes)，选择「云岚湖环线」。\n"
    L"2. 点击**离线保存**，等待下载完成。\n"
    L"\n"
    L"> 出发前，切换到飞行模式，确认地图能正常打开。\n"
    L"\n"
    L"---\n"
    L"\n"
    L"## 从本地导入\n"
    L"\n"
    L"已有轨迹文件时，可以用 `trail` 命令导入。\n"
    L"\n"
    L"```\n"
    L"trail import yunlan.gpx --offline\n"
    L"```\n"
    L"\n"
    L"### 更多选项\n"
    L"\n"
    L"- *自动同步* 与 ~~旧版地图~~\n"
    L"- 导入后可以继续查看轨迹。\n"
    L"\n"
    L"![未找到地图缩略图](missing)\n";

/**
 * @brief 生成离线示例插画，未知图片返回空指针。
 *
 * @param key 文档中的图片标识。
 * @return 共享的位图或空指针。
 */
inline std::shared_ptr<Gdiplus::Image> Picture(const std::wstring& key) {
    if (key != L"lake") return std::shared_ptr<Gdiplus::Image>();
    using namespace Gdiplus;
    std::shared_ptr<Bitmap> bitmap(new Bitmap(840, 244));
    Graphics g(bitmap.get());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    LinearGradientBrush sky(Point(0,0), Point(0,160), Color(0xff86cddd), Color(0xffffedc3));
    g.FillRectangle(&sky,0,0,840,244);
    SolidBrush sun(0xfffff5cc), ridge(0xff6594ab), hill(0xff316581), tree(0xff103e54);
    g.FillEllipse(&sun,450,45,88,88);
    Point distantRidge[] = {Point(0,80),Point(154,116),Point(298,39),Point(455,121),Point(596,79),Point(640,97),Point(840,24),Point(840,163),Point(0,163)};
    Point nearHill[] = {Point(0,31),Point(207,107),Point(328,121),Point(444,148),Point(683,110),Point(840,55),Point(840,169),Point(0,169)};
    g.FillPolygon(&ridge,distantRidge,9);
    g.FillPolygon(&hill,nearHill,8);
    LinearGradientBrush water(Point(0,155), Point(0,244), Color(0xffa5dce1), Color(0xff43859c));
    g.FillRectangle(&water,0,155,840,89);
    for (int x = 0; x < 300; x += 12) {
        int y = 54 + x / 2 + (x * 17) % 39;
        Point left[] = {Point(x-32,244),Point(x,y),Point(x+45,244)};
        Point right[] = {Point(820-x,244),Point(850-x,y+9),Point(895-x,244)};
        g.FillPolygon(&tree,left,3);
        g.FillPolygon(&tree,right,3);
    }
    return bitmap;
}

/**
 * @brief 按 XML 实例化示例并交给管理器。
 *
 * @param manager 已绑定窗口的管理器。
 * @return 当前控件，仅在管理器持有期间有效。
 */
inline DuiLib::CMarkdownUI* Attach(DuiLib::CPaintManagerUI& manager) {
    using namespace DuiLib;
    REGIST_DUICONTROL(CMarkdownUI)
    DuiLib::CDialogBuilder builder;
    const wchar_t xml[] =
        L"<Window><Style name=\"reader\" value=\"mdpreset=&quot;A&quot; mdimagemaxheight=&quot;470&quot;\"/>"
        L"<VerticalLayout><Markdown name=\"doc\" style=\"reader\" mdsmooth=\"true\" bkcolor=\"#FFFFFFFF\"/>"
        L"</VerticalLayout></Window>";
    CControlUI* root = builder.Create(xml, NULL, NULL, &manager);
    if (!root || !manager.AttachDialog(root)) return nullptr;
    auto view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(L"doc"));
    if (view) {
        view->SetImageProvider(Picture);
        view->SetMarkdown(article);
    }
    return view;
}
}
