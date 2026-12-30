#pragma once
#include <UIlib.h>
#include <shellapi.h>

namespace Sample {
static const UINT openProject = WM_APP + 42;
static const wchar_t projectUrl[] = L"https://github.com/qdtroy/DuiLib_Ultimate";

/**
 * @brief 将固定网址的确认操作延后至文本服务处理完当前点击。
 *
 * @param owner 所属示例窗口。
 * @param url Markdown 提供的链接目标。
 * @return 目标属于此示例的外部链接时为真。
 */
inline bool QueueProjectLink(HWND owner, const std::wstring& url) {
    if (url != projectUrl) return false;
    if (owner) ::PostMessage(owner, openProject, 0, 0);
    return true;
}

/**
 * @brief 显示完整网址，仅在用户主动同意后交给系统浏览器。
 *
 * @param owner 用于显示确认及错误提示的窗口。
 */
inline void ConfirmProjectLink(HWND owner) {
    const std::wstring prompt = std::wstring(L"使用默认浏览器打开以下网址？\n\n") + projectUrl;
    if (::MessageBoxW(owner, prompt.c_str(), L"打开外部链接",
                      MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
    const HINSTANCE result = ::ShellExecuteW(owner, L"open", projectUrl, NULL, NULL, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
        ::MessageBoxW(owner, L"无法打开默认浏览器。", L"Markdown", MB_OK | MB_ICONWARNING);
}

// 同一篇离线通知保留原文，便于核对窄字符宿主中的字体回退和区间定位。
static const wchar_t multilingual[] =
    L"## 今晚的电影 · Movie night\n\n"
    L"\xD83C\xDFAC 20:00　\xD83C\xDF7F 湖畔影院　\x2728 星空特映\n\n"
    L"**简体中文**　今晚八点，一起看星星。\n\n"
    L"**繁體中文**　今晚八點，一起看星星。\n\n"
    L"**English**　Join us under the stars at 8 pm.\n\n"
    L"**日本語**　今夜８時、一緒に星を見ましょう。\n\n"
    L"**한국어**　오늘 밤 8시에 함께 별을 봐요.\n\n"
    L"> 字幕 · Subtitles · 字幕設定 · 자막 설정\n\n"
    L"按 `S` 切换字幕，或查看[播放小技巧](demo:tips)。\n\n"
    L"[DuiLib 项目主页 ↗](https://github.com/qdtroy/DuiLib_Ultimate)\n\n"
    L"![湖畔的第一束光](lake)\n\n"
    L"# 湖边放映指南\n\n"
    L"### 放映时间\n\n"
    L"1. 19:30　*入场*，领取耳机。\n"
    L"2. 20:00　**正片开始**，结束后可留场交流。\n\n"
    L"---\n\n"
    L"#### 随身清单\n\n"
    L"- 小毯子和一杯热茶\n"
    L"- ~~纸质票~~　出示电子票即可\n"
    L"  - 入口在东岸 &amp; 南岸\n\n"
    L"##### 双语字幕\n\n"
    L"```text\nAudio = English\nSubtitles = 简体中文 + 日本語\n```\n\n"
    L"###### 输出检查\n\n"
    L"&lt;CC&gt; &quot;Stereo&quot; &apos;Live&apos; A&nbsp;B  \n"
    L"第二行与上一行之间使用强制换行。\n\n"
    L"![此处演示图片缺失时的替代文字](missing)\n\n"
    L"返回[播放小技巧](demo:tips)　\xD83D\xDE80";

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
    L"![未找到地图缩略图](missing)\n\n"
    L"[DuiLib 项目主页 ↗](https://github.com/qdtroy/DuiLib_Ultimate)\n";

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
    DuiLib::CDialogBuilder builder;
    const TCHAR xml[] =
        _T("<Window><Style name=\"reader\" value=\"mdpreset=&quot;A&quot; mdimagemaxheight=&quot;470&quot;\"/>")
        _T("<VerticalLayout><Markdown name=\"doc\" style=\"reader\" mdsmooth=\"true\" bkcolor=\"#FFFFFFFF\"/>")
        _T("</VerticalLayout></Window>");
    CControlUI* root = builder.Create(xml, NULL, NULL, &manager);
    if (!root || !manager.AttachDialog(root)) return nullptr;
    auto view = dynamic_cast<DuiLib::CMarkdownUI*>(manager.FindControl(_T("doc")));
    if (view) {
        view->SetImageProvider(Picture);
        view->SetMarkdown(article);
    }
    return view;
}
}
