#include <UIlib.h>
#include <cstdio>
#if DUILIB_USE_MARKDOWN
#include "Sample.h"
#include "NoticeWindow.h"
#endif

using namespace DuiLib;

#define VERIFY_MD(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d\n", __LINE__); return 1; } } while (0)

#if DUILIB_USE_MARKDOWN
/**
 * @brief 用 UTF-16 读取文本服务中的实际正文，不经过 ANSI 宿主的代码页。
 *
 * @param view 已初始化的 Markdown 阅读器。
 * @return 当前显示的正文。
 */
static std::wstring ReadWide(CMarkdownUI& view) {
    wchar_t data[2048] = {};
    GETTEXTEX query = {};
    query.cb = sizeof(data);
    query.codepage = 1200;
    LRESULT count = 0;
    view.TxSendMessage(EM_GETTEXTEX, reinterpret_cast<WPARAM>(&query),
                       reinterpret_cast<LPARAM>(data), &count);
    return count > 0 ? std::wstring(data, count) : std::wstring();
}

/**
 * @brief 检查同一行常规与粗体汉字的字符位置和实际墨迹范围。
 *
 * @param view 已绑定管理器的测试控件。
 * @return 验证成功时为零。
 */
static int CheckBaseline(CMarkdownUI& view) {
    MarkdownStyle style;
    style.fontSize = 17;
    style.lineHeight = 28;
    VERIFY_MD(view.SetMarkdownStyle(style));
    VERIFY_MD(view.SetMarkdown(L"正片开始　**正片开始**　正片开始"));
    for (int smooth = 0; smooth < 2; ++smooth) {
        view.SetSmoothRendering(smooth != 0);
        RECT bounds = view.GetPos();
        Gdiplus::Bitmap bitmap(520,570,PixelFormat24bppRGB);
        Gdiplus::Graphics canvas(&bitmap);
        canvas.Clear(0xffffffff);
        HDC dc = canvas.GetHDC();
        VERIFY_MD(dc && view.Paint(dc,bounds,NULL));
        canvas.ReleaseHDC(dc);
        const int y = view.GetCharPos(0).y;
        for (int run = 0; run < 3; ++run) {
            POINT origin = view.GetCharPos(5*run);
            VERIFY_MD(origin.y == y);
            int left = origin.x, right = view.GetCharPos(5*run+4).x;
            int first = y+28, last = y-1;
            for (int row=y; row<y+28; ++row) {
                for (int x=left; x<right; ++x) {
                    Gdiplus::Color pixel;
                    if (bitmap.GetPixel(x,row,&pixel) == Gdiplus::Ok && pixel.GetR()<180) {
                        first = (std::min)(first,row);
                        last = (std::max)(last,row);
                        break;
                    }
                }
            }
            VERIFY_MD(last >= first);
            std::fprintf(stderr,"smooth=%d run=%d y=%d ink=%d..%d\n",smooth,run,y,first,last);
        }
    }
    view.ClearMarkdownStyle();
    return 0;
}

/**
 * @brief 验证私有字体的替换、失败回退和不同控件的独立生命周期。
 *
 * @param view 当前阅读器。
 * @return 验证成功时为零。
 */
static int CheckFonts(CMarkdownUI& view) {
    wchar_t windows[MAX_PATH] = {};
    VERIFY_MD(GetWindowsDirectoryW(windows, MAX_PATH) < MAX_PATH && *windows);
    std::wstring path = std::wstring(windows) + L"\\Fonts\\arial.ttf";
    const std::wstring original = view.GetMarkdownStyle().fontFamily;
    VERIFY_MD(!view.SetFontFile(L"https://example.invalid/test.ttf", L"Arial"));
    VERIFY_MD(!view.SetFontFile(path, L"Missing Font 12345"));
    VERIFY_MD(view.GetMarkdownStyle().fontFamily == original);
    VERIFY_MD(view.SetFontFile(path, L"Arial"));
    {
        CMarkdownUI second;
        VERIFY_MD(second.SetFontFile(path, L"Arial"));
        VERIFY_MD(second.GetMarkdownStyle().fontFamily == L"Arial");
    }
    VERIFY_MD(view.SetStyleSheet("{\"schema\":1,\"fontFamily\":\"Tahoma\"}"));
    VERIFY_MD(!view.SetFontFile(path + L".missing.ttf", L"Arial"));
    VERIFY_MD(view.GetMarkdownStyle().fontFamily == L"Arial");
    view.ClearFontFile();
    VERIFY_MD(view.GetMarkdownStyle().fontFamily == L"Tahoma");
    VERIFY_MD(view.SetStyleSheet("") && view.GetMarkdownStyle().fontFamily == original);
    return 0;
}

/**
 * @brief 验证全局 XML 注册、窄字符入口和多语言文档的文本及排版区间。
 *
 * @param window 隐藏的宿主窗口。
 * @return 所有检查通过时为零。
 */
static int CheckReader(HWND window) {
    CPaintManagerUI manager;
    manager.Init(window);
    CMarkdownUI* view = Sample::Attach(manager);
    VERIFY_MD(view && view->GetInterface(DUI_CTR_MARKDOWN) == view);
    VERIFY_MD(view->GetInterface(DUI_CTR_RICHEDIT) && view->IsSmoothRendering());
    RECT client = {0, 0, 520, 570};
    manager.GetRoot()->SetPos(client);
    VERIFY_MD(CheckBaseline(*view) == 0);
    VERIFY_MD(CheckFonts(*view) == 0);
    view->SetAttribute(_T("markdown"), _T("**XML**"));
    VERIFY_MD(ReadWide(*view) == L"XML");
    view->SetText(_T("**text**"));
    VERIFY_MD(ReadWide(*view) == L"text");
    view->SetImageProvider(CMarkdownUI::ImageProvider());
    Markdown::Document doc;
    VERIFY_MD(Markdown::Parse(Sample::multilingual, doc));
    VERIFY_MD(doc.text.find(L"一起看星星") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"今晚八點") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"under the stars") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"見ましょう") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"함께 별을 봐요") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"\xD83C\xDFAC") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"\xD83C\xDF7F") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"\xD83D\xDE80") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"东岸 & 南岸") != std::wstring::npos);
    VERIFY_MD(doc.text.find(L"Audio = English") != std::wstring::npos);
    VERIFY_MD(view->SetMarkdown(Sample::multilingual));
    VERIFY_MD(ReadWide(*view) == doc.text);
    view->SetParsedDocument(doc);
    VERIFY_MD(ReadWide(*view) == doc.text);
    long offset = static_cast<long>(doc.text.find(L"한국어"));
    VERIFY_MD(offset >= 0);
    view->SetSel(offset, offset + 3);
    CHARFORMAT2W format;
    ZeroMemory(&format, sizeof(format));
    format.cbSize = sizeof(format);
    LRESULT mask = 0;
    view->TxSendMessage(EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format), &mask);
    VERIFY_MD((mask & CFM_BOLD) && (format.dwEffects & CFE_BOLD));
    view->SetSel(0,0);
    view->HomeUp();
    std::wstring url;
    view->SetLinkHandler([&url](const std::wstring& target) { url = target; });
    const long link = static_cast<long>(doc.text.find(L"播放小技巧"));
    VERIFY_MD(link > offset);
    const POINT point = view->GetCharPos(link + 1);
    const LPARAM hit = MAKELPARAM(point.x + 1, point.y + 5);
    LRESULT ignored = 0;
    view->TxSendMessage(WM_LBUTTONDOWN, MK_LBUTTON, hit, &ignored);
    view->TxSendMessage(WM_LBUTTONUP, 0, hit, &ignored);
    VERIFY_MD(url == L"demo:tips");
    view->SetLinkHandler(CMarkdownUI::LinkHandler());
    return 0;
}
#endif

/**
 * @brief 对实际链接的 DuiLib 库执行工厂开关检查，不做宿主注册。
 *
 * @return 开关与库行为一致且所有测试通过时为零。
 */
int main() {
    OleInitialize(NULL);
    CPaintManagerUI::SetInstance(GetModuleHandle(NULL));
    CControlFactory* factory = CControlFactory::GetInstance();
    CControlUI* existing = factory->CreateControl(_T("CButtonUI"));
    VERIFY_MD(existing != NULL);
    delete existing;
    int result = 0;
#if DUILIB_USE_MARKDOWN
    HWND window = CreateWindow(_T("STATIC"), _T(""), WS_POPUP, 0, 0, 840, 620,
                               NULL, NULL, GetModuleHandle(NULL), NULL);
    VERIFY_MD(window);
    result = CheckReader(window);
    if (!result && !Sample::ShowNotices(window, false, true)) result = 2;
    DestroyWindow(window);
#else
    VERIFY_MD(factory->CreateControl(_T("CMarkdownUI")) == NULL);
#endif
    CPaintManagerUI::Term();
    OleUninitialize();
    return result;
}
