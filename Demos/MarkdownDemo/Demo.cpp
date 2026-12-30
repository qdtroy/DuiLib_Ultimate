#include "Sample.h"
#include "Reader.h"
#include "NoticeWindow.h"
#include <commdlg.h>

namespace {
using namespace DuiLib;
enum Command { Comfort = 1, Compact, Theme, Reset, Smooth, LightNotice, DarkNotice };

/**
 * @brief 转发窗口事件并演示在同一份正文上热切换样式。
 *
 * @param window 示例窗口。
 * @param msg 消息类型。
 * @param wp 消息参数。
 * @param lp 附加消息参数。
 * @return 窗口过程结果。
 */
LRESULT CALLBACK WindowProc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    auto manager = reinterpret_cast<CPaintManagerUI*>(GetWindowLongPtr(window, GWLP_USERDATA));
    if (msg == Sample::openProject) { Sample::ConfirmProjectLink(window); return 0; }
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (manager) {
        auto view = static_cast<CMarkdownUI*>(manager->FindControl(L"doc"));
        if (msg == WM_COMMAND && view) {
            switch (LOWORD(wp)) {
            case LightNotice:
            case DarkNotice:
                Sample::ShowNotices(window, LOWORD(wp) == DarkNotice, false);
                break;
            case Comfort: view->SetMarkdownStyle(MarkdownStyle::PresetA()); break;
            case Compact: view->SetMarkdownStyle(MarkdownStyle::PresetB()); break;
            case Reset: view->ClearMarkdownStyle(); view->SetStyleSheet(""); break;
            case Smooth:
                view->SetSmoothRendering(!view->IsSmoothRendering());
                ModifyMenu(GetMenu(window), Smooth, MF_BYCOMMAND | MF_STRING, Smooth,
                           view->IsSmoothRendering() ? L"平滑渲染：开" : L"平滑渲染：关");
                DrawMenuBar(window);
                break;
            case Theme: {
                wchar_t path[MAX_PATH] = {};
                OPENFILENAME ofn = {};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = window;
                ofn.lpstrFile = path;
                ofn.nMaxFile = MAX_PATH;
                ofn.lpstrFilter = L"JSON\0*.json\0\0";
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileName(&ofn)) {
                    if (view->LoadStyleSheet(path)) view->ClearMarkdownStyle();
                    else MessageBox(window,L"样式表不可用，仍使用原样式。",L"Markdown",MB_OK);
                }
                break;
            }
            }
            return 0;
        }
        LRESULT result = 0;
        if (manager->MessageHandler(msg, wp, lp, result)) return result;
    }
    return DefWindowProc(window, msg, wp, lp);
}
}

/**
 * @brief 启动独立的 Markdown 阅读示例。
 *
 * @param instance 模块句柄。
 * @param command 指定隐藏启动自检模式的可选参数。
 * @param show 窗口初始显示方式。
 * @return 正常退出时为零。
 */
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int show) {
    SetProcessDPIAware();
    OleInitialize(nullptr);
    DuiLib::CPaintManagerUI::SetInstance(instance);
    WNDCLASS wc = {};
    wc.hInstance = instance;
    wc.lpfnWndProc = WindowProc;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"DuiMarkdownSample";
    if (!RegisterClass(&wc)) return 1;
    HMENU menu = CreateMenu();
    AppendMenu(menu, MF_STRING, Comfort, L"A 舒展");
    AppendMenu(menu, MF_STRING, Compact, L"B 紧凑");
    AppendMenu(menu, MF_STRING, Theme, L"加载样式表…");
    AppendMenu(menu, MF_STRING, Reset, L"恢复默认");
    AppendMenu(menu, MF_STRING, Smooth, L"平滑渲染：开");
    HMENU notices = CreatePopupMenu();
    AppendMenu(notices, MF_STRING, LightNotice, L"浅色主题");
    AppendMenu(notices, MF_STRING, DarkNotice, L"深色主题");
    AppendMenu(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(notices), L"通知中心示例");
    HWND window = CreateWindow(wc.lpszClassName,L"CMarkdownUI · 离线地图快速入门",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,CW_USEDEFAULT,600,790,nullptr,menu,instance,nullptr);
    if (!window) return 2;
    {
        CPaintManagerUI manager;
        manager.Init(window);
        auto view = new Sample::DemoReader;
        view->SetName(L"doc");
        view->SetBkColor(0xffffffff);
        view->SetSmoothRendering(true);
        view->SetAttribute(L"mdimagemaxheight",L"470");
        DuiLib::CVerticalLayoutUI* root = new DuiLib::CVerticalLayoutUI;
        root->Add(view);
        if (!manager.AttachDialog(root)) return 3;
        view->SetImageProvider(Sample::Picture);
        if (!view->SetMarkdown(Sample::article)) return 3;
        view->SetLinkHandler([window](const std::wstring& url) {
            if (Sample::QueueProjectLink(window, url)) return;
            MessageBox(window, url.c_str(), L"宿主收到链接事件", MB_OK);
        });
        SetWindowLongPtr(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&manager));
        if (wcscmp(command, L"--check-notices") == 0) {
            if (!Sample::ShowNotices(window, false, true)) return 10;
            if (!Sample::ShowNotices(window, true, true)) return 11;
            PostMessage(window, WM_CLOSE, 0, 0);
        } else if (wcscmp(command, L"--smoke") == 0) {
            RECT client = {};
            GetClientRect(window, &client);
            client.bottom = 420;
            manager.GetRoot()->SetPos(client);
            manager.GetRoot()->SetPos(client);
            DuiLib::CScrollBarUI* rail = view->GetVerticalScrollBar();
            if (!rail || !rail->IsVisible() || rail->GetShowButton1() || rail->GetShowButton2() ||
                rail->GetPos().right != client.right - manager.GetDPIObj()->Scale(3)) return 12;
            if (!view->IsSmoothRendering()) return 6;
            SendMessage(window, WM_COMMAND, Smooth, 0);
            if (view->IsSmoothRendering()) return 7;
            SendMessage(window, WM_COMMAND, Compact, 0);
            if (view->GetMarkdownStyle().fontSize != 14 || view->GetTextLength() < 50) return 4;
            SendMessage(window, WM_COMMAND, Reset, 0);
            if (view->GetMarkdownStyle().fontSize != 16) return 5;
            if (view->IsSmoothRendering()) return 8;
            SendMessage(window, WM_COMMAND, Smooth, 0);
            if (!view->IsSmoothRendering()) return 9;
            PostMessage(window, WM_CLOSE, 0, 0);
        } else ShowWindow(window, show);
        DuiLib::CPaintManagerUI::MessageLoop();
    }
    DuiLib::CPaintManagerUI::Term();
    OleUninitialize();
    return 0;
}
