#pragma once
#include "UIMarkdown.h"

namespace Sample {
constexpr auto article = LR"(# 离线地图快速入门

出发前下载**云岚湖环线**的离线地图。即使途中没有网络，也能查看路线和沿途标记。

![云岚湖](lake)

## 下载路线包

1. 打开[路线库](routes)，选择「云岚湖环线」。
2. 点击**离线保存**，等待下载完成。

> 出发前，切换到飞行模式，确认地图能正常打开。

---

## 从本地导入

已有轨迹文件时，可以用 `trail` 命令导入。

```
trail import yunlan.gpx --offline
```

### 更多选项

- *自动同步* 与 ~~旧版地图~~
- 导入后可以继续查看轨迹。

![未找到地图缩略图](missing)
)";

/**
 * @brief 生成离线示例插画，未知图片返回空指针。
 *
 * @param key 文档中的图片标识。
 * @return 共享的位图或空指针。
 */
inline std::shared_ptr<Gdiplus::Image> Picture(const std::wstring& key) {
    if (key != L"lake") return {};
    using namespace Gdiplus;
    auto bitmap = std::make_shared<Bitmap>(840, 244);
    Graphics g(bitmap.get());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    LinearGradientBrush sky(Point(0,0), Point(0,160), Color(0xff86cddd), Color(0xffffedc3));
    g.FillRectangle(&sky,0,0,840,244);
    SolidBrush sun(0xfffff5cc), ridge(0xff6594ab), hill(0xff316581), tree(0xff103e54);
    g.FillEllipse(&sun,450,45,88,88);
    Point distantRidge[] = {{0,80},{154,116},{298,39},{455,121},{596,79},{640,97},{840,24},{840,163},{0,163}};
    Point nearHill[] = {{0,31},{207,107},{328,121},{444,148},{683,110},{840,55},{840,169},{0,169}};
    g.FillPolygon(&ridge,distantRidge,9);
    g.FillPolygon(&hill,nearHill,8);
    LinearGradientBrush water(Point(0,155), Point(0,244), Color(0xffa5dce1), Color(0xff43859c));
    g.FillRectangle(&water,0,155,840,89);
    for (int x = 0; x < 300; x += 12) {
        int y = 54 + x / 2 + (x * 17) % 39;
        Point left[] = {{x-32,244},{x,y},{x+45,244}};
        Point right[] = {{820-x,244},{850-x,y+9},{895-x,244}};
        g.FillPolygon(&tree,left,3);
        g.FillPolygon(&tree,right,3);
    }
    return bitmap;
}

struct Factory : DuiLib::IDialogBuilderCallback {
    /**
     * @brief 为 XML 构建器提供可选扩展。
     *
     * @param name XML 标签名。
     * @return 转移给管理器的控件或空指针。
     */
    DuiLib::CControlUI* CreateControl(LPCTSTR name) override {
        if (_wcsicmp(name, L"VerticalLayout") == 0) return new DuiLib::CVerticalLayoutUI;
        return _wcsicmp(name, L"Markdown") == 0 ? new DuiLib::CMarkdownUI : nullptr;
    }
};

/**
 * @brief 按 XML 实例化示例并交给管理器。
 *
 * @param manager 已绑定窗口的管理器。
 * @return 当前控件，仅在管理器持有期间有效。
 */
inline DuiLib::CMarkdownUI* Attach(DuiLib::CPaintManagerUI& manager) {
    Factory factory;
    DuiLib::CDialogBuilder builder;
    auto root = builder.Create(LR"(<Window><Style name="reader" value="mdpreset=&quot;A&quot; mdimagemaxheight=&quot;470&quot;"/><VerticalLayout><Markdown name="doc" style="reader" mdsmooth="true" bkcolor="#FFFFFFFF"/></VerticalLayout></Window>)",
                               nullptr, &factory, &manager);
    if (!root || !manager.AttachDialog(root)) return nullptr;
    auto view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(L"doc"));
    if (view) {
        view->SetImageProvider(Picture);
        view->SetMarkdown(article);
    }
    return view;
}
}
