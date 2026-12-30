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
    wchar_t data[10000] = {};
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
    // 仅在与截图一致的 96 DPI、微软雅黑 UI 环境下断言光学中心。
    const int dpi = view.GetManager()->GetDPIObj()->GetDPI();
    HDC paint = view.GetManager()->GetPaintDC();
    Gdiplus::FontFamily expected(style.fontFamily.c_str());
    const bool calibrated = dpi == 96 && GetDeviceCaps(paint,LOGPIXELSY) == 96 &&
                            expected.GetLastStatus() == Gdiplus::Ok;
    const int lineHeight = MulDiv(style.lineHeight,dpi,96);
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
        int normalCenter = 0;
        for (int run = 0; run < 3; ++run) {
            POINT origin = view.GetCharPos(5*run);
            VERIFY_MD(origin.y == y);
            int left = origin.x, right = view.GetCharPos(5*run+4).x;
            int first = y+lineHeight, last = y-1;
            for (int row=y; row<y+lineHeight; ++row) {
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
            // 比较墨迹中心的两倍，允许粗体上下扩张和半像素取整，拒绝整体下移一像素。
            if (run == 0) normalCenter = first + last;
            if (calibrated) VERIFY_MD(abs(first + last - normalCenter) <= 1);
            std::fprintf(stderr,"smooth=%d run=%d y=%d ink=%d..%d\n",smooth,run,y,first,last);
        }
    }
    view.ClearMarkdownStyle();
    return 0;
}

/**
 * @brief 在宿主侧扩容、复制并销毁样式字符串，覆盖旧运行库的跨模块场景。
 *
 * @param view 已绑定控件树的阅读器。
 * @return 样式始终由各自模块拥有时为零。
 */
static int CheckStyleOwnership(CMarkdownUI& view) {
    MarkdownStyle local;
    local.codeFont = L"Lucida Sans Typewriter";
    local.fontFamily = L"Microsoft JhengHei UI Light";
    VERIFY_MD(view.SetMarkdownStyle(local));
    MarkdownStyle copy = view.GetMarkdownStyle();
    copy.codeFont.assign(31,L'C');
    copy.fontFamily.assign(31,L'F');
    VERIFY_MD(view.SetMarkdownStyle(copy));
    copy = MarkdownStyle::PresetB();
    VERIFY_MD(view.GetMarkdownStyle().fontFamily.size() == 31);
    copy.fontFamily = L"Arial";
    copy.codeFont = L"Arial";
    VERIFY_MD(view.SetMarkdownStyle(copy));
    copy.codeFont.assign(32,L'X');
    VERIFY_MD(!view.SetMarkdownStyle(copy));
    VERIFY_MD(view.GetMarkdownStyle().codeFont == L"Arial");
    view.ClearMarkdownStyle();
    return 0;
}

/**
 * @brief 检查查询图片时切换正文、重复刷新与撤换提供器。
 *
 * @param view 真实窗口中的 Markdown 控件。
 * @return 新正文和图片引用计数均正确时为零。
 */
static int CheckImageRefresh(CMarkdownUI& view) {
    typedef std::shared_ptr<Gdiplus::Image> ImagePtr;
    view.SetImageProvider(CMarkdownUI::ImageProvider());
    VERIFY_MD(view.SetMarkdown(L""));
    ImagePtr oldImage = Sample::Picture(L"lake"), current = Sample::Picture(L"lake");
    int calls = 0;
    view.SetImageProvider([&](const std::wstring& id) -> ImagePtr {
        ++calls;
        if (id == L"first") {
            view.SetMarkdown(L"切换后的纯文字");
            return oldImage;
        }
        if (id == L"second") {
            view.SetMarkdown(L"![新图](current)");
            return oldImage;
        }
        view.RefreshImages();
        return current;
    });
    VERIFY_MD(view.SetMarkdown(L"![第一张](first)"));
    VERIFY_MD(ReadWide(view) == L"切换后的纯文字" && calls == 1 && oldImage.use_count() == 1);
    VERIFY_MD(view.SetMarkdown(L"![第二张](second)"));
    VERIFY_MD(calls == 3 && oldImage.use_count() == 1 && current.use_count() == 2);
    view.SetImageProvider([&](const std::wstring&) -> ImagePtr {
        view.SetImageProvider(CMarkdownUI::ImageProvider());
        return oldImage;
    });
    VERIFY_MD(oldImage.use_count() == 1 && current.use_count() == 1 && ReadWide(view) == L"新图");
    calls = 0;
    view.SetImageProvider([&](const std::wstring&) -> ImagePtr {
        ++calls;
        view.SetMarkdown(calls == 1 ? L"![中间](middle)" : L"![最后](last)");
        return oldImage;
    });
    VERIFY_MD(calls == 2 && oldImage.use_count() == 1 && ReadWide(view) == L"最后");
    bool caught = false;
    try {
        view.SetImageProvider([](const std::wstring&) -> ImagePtr { throw 7; });
    } catch (int error) {
        caught = error == 7;
    }
    VERIFY_MD(caught && ReadWide(view) == L"最后");
    view.SetImageProvider([&](const std::wstring&) -> ImagePtr { return current; });
    VERIFY_MD(current.use_count() == 2);
    view.SetImageProvider(CMarkdownUI::ImageProvider());
    VERIFY_MD(current.use_count() == 1 && ReadWide(view) == L"最后");
    return 0;
}

/**
 * @brief 验证图片按标识复用、刷新失效、数量预算和宽度变化后的占位。
 *
 * @param view 已绑定管理器的阅读器。
 * @return 验证成功时为零。
 */
static int CheckImageBudget(CMarkdownUI& view) {
    typedef std::shared_ptr<Gdiplus::Image> ImagePtr;
    ImagePtr picture = Sample::Picture(L"lake");
    int calls = 0;
    VERIFY_MD(view.SetMarkdown(L"![a](lake)\n\n![b](lake)\n\n![c](miss)\n\n![d](miss)"));
    view.SetImageProvider([&](const std::wstring& id) -> ImagePtr {
        ++calls;
        return id == L"lake" ? picture : ImagePtr();
    });
    VERIFY_MD(calls == 2 && picture.use_count() == 3);
    const std::wstring text = ReadWide(view);
    VERIFY_MD(text.find(L'a') == std::wstring::npos && text.find(L'c') != std::wstring::npos);
    const RECT wide = view.GetPos();
    RECT narrow = wide;
    narrow.right -= 160;
    const long second = static_cast<long>(text.find(L'\r')) + 1;
    VERIFY_MD(second > 0);
    const int y = view.GetCharPos(second).y;
    view.SetSel(0, 1);
    view.SetPos(narrow);
    CHARRANGE selection = {};
    view.GetSel(selection);
    VERIFY_MD(selection.cpMin == 0 && selection.cpMax == 1 && view.GetCharPos(second).y < y);
    view.SetPos(wide);
    VERIFY_MD(view.GetCharPos(second).y == y && calls == 2);
    view.RefreshImages();
    VERIFY_MD(calls == 4 && picture.use_count() == 3);
    calls = 0;
    std::wstring many;
    for (int i = 0; i < 257; ++i) {
        wchar_t line[64];
        swprintf_s(line,L"![alt%d](id%d)\n\n", i, i);
        many += line;
    }
    many += L"![tail](id0)";
    VERIFY_MD(view.SetMarkdown(many) && calls == 256 && picture.use_count() == 1);
    VERIFY_MD(ReadWide(view).find(L"alt256") != std::wstring::npos);
    // 每个标识按 840×244 计算，预算可容纳 81 个；末尾重复的 id0 仍可复用。
    view.SetImageProvider([&](const std::wstring&) -> ImagePtr { return picture; });
    const std::wstring limited = ReadWide(view);
    VERIFY_MD(limited.find(L"alt80") == std::wstring::npos && limited.find(L"alt81") != std::wstring::npos);
    VERIFY_MD(limited.find(L"tail") == std::wstring::npos && picture.use_count() == 83);
    view.SetImageProvider(CMarkdownUI::ImageProvider());
    VERIFY_MD(picture.use_count() == 1);
    return 0;
}

/**
 * @brief 比较复用大位图和首次分配小位图时奇数宽度脏区的实际像素。
 *
 * @param view 已启用平滑绘制的阅读器。
 * @return 两次裁剪区域像素一致且存在文字时为零。
 */
static int CheckSurface(CMarkdownUI& view) {
    VERIFY_MD(view.SetMarkdown(L"**Markdown** 0123456789\n\nTest"));
    view.SetSmoothRendering(true);
    RECT area = view.GetPos();
    RECT dirty = {41, 15, 194, 92};
    std::vector<unsigned int> first;
    int ink = 0;
    for (int pass = 0; pass < 2; ++pass) {
        Gdiplus::Bitmap bitmap(520,570,PixelFormat24bppRGB);
        Gdiplus::Graphics canvas(&bitmap);
        canvas.Clear(0xffffffff);
        HDC dc = canvas.GetHDC();
        VERIFY_MD(dc);
        if (pass == 0) VERIFY_MD(view.Paint(dc, area, NULL));
        else {
            view.SetSmoothRendering(false);
            view.SetSmoothRendering(true);
        }
        RECT clear = dirty;
        FillRect(dc, &clear, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        VERIFY_MD(view.Paint(dc, dirty, NULL));
        canvas.ReleaseHDC(dc);
        size_t index = 0;
        for (int y = dirty.top; y < dirty.bottom; ++y) {
            for (int x = dirty.left; x < dirty.right; ++x) {
                Gdiplus::Color pixel;
                VERIFY_MD(bitmap.GetPixel(x,y,&pixel) == Gdiplus::Ok);
                if (!pass) {
                    first.push_back(pixel.GetValue());
                    if (pixel.GetR() < 180) ++ink;
                } else VERIFY_MD(first[index++] == pixel.GetValue());
            }
        }
    }
    VERIFY_MD(ink > 0);
    return 0;
}

/**
 * @brief 在系统具备韩文细体时验证其未被默认字体替换，并覆盖较长的混排文章。
 *
 * @param view 已绑定窗口的阅读器。
 * @return 字体和排版符合预期时为零。
 */
static int CheckFallback(CMarkdownUI& view) {
    wchar_t windows[MAX_PATH] = {};
    VERIFY_MD(GetWindowsDirectoryW(windows, MAX_PATH) < MAX_PATH && *windows);
    const std::wstring file = std::wstring(windows) + L"\\Fonts\\malgunsl.ttf";
    if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) {
        const wchar_t* family = L"Malgun Gothic Semilight";
        VERIFY_MD(view.SetFontFile(file,family));
        VERIFY_MD(view.SetMarkdown(L"한글"));
        view.SetSel(0,2);
        CHARFORMAT2W format;
        ZeroMemory(&format,sizeof(format));
        format.cbSize = sizeof(format);
        LRESULT mask = 0;
        view.TxSendMessage(EM_GETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&format),&mask);
        VERIFY_MD((mask & CFM_FACE) && !_wcsicmp(format.szFaceName,family));
        view.ClearFontFile();
    }
    std::wstring mixed;
    for (int i=0; i<2100; ++i) mixed += L"A\xD83D\xDE80한";
    DWORD started = GetTickCount();
    VERIFY_MD(view.SetMarkdown(mixed));
    VERIFY_MD(ReadWide(view) == mixed);
    std::fprintf(stderr,"mixed text: %lu ms\n",static_cast<unsigned long>(GetTickCount()-started));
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
    VERIFY_MD(CheckStyleOwnership(*view) == 0);
    VERIFY_MD(CheckFonts(*view) == 0);
    VERIFY_MD(CheckImageRefresh(*view) == 0);
    VERIFY_MD(CheckImageBudget(*view) == 0);
    VERIFY_MD(CheckSurface(*view) == 0);
    VERIFY_MD(CheckFallback(*view) == 0);
    view->SetAttribute(_T("markdown"), _T("**XML**"));
    VERIFY_MD(ReadWide(*view) == L"XML");
    view->SetText(_T("**text**"));
    VERIFY_MD(ReadWide(*view) == L"text");
    view->SetImageProvider(CMarkdownUI::ImageProvider());
    Markdown::Document doc;
    VERIFY_MD(Markdown::Parse(Sample::multilingual, doc));
    bool project = false, tips = false;
    for (size_t i = 0; i < doc.runs.size(); ++i) {
        if (doc.runs[i].link == Sample::projectUrl) project = true;
        if (doc.runs[i].link == L"demo:tips") tips = true;
    }
    VERIFY_MD(project && tips);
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
