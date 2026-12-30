#include <cstdio>
#include "Sample.h"

using namespace DuiLib;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

/**
 * @brief 验证不依赖窗口的语法和样式数据。
 *
 * @return 通过时为零。
 */
static int Models() {
    CMarkdownUI defaults;
    CHECK(!defaults.IsSmoothRendering());
    defaults.SetAttribute(L"mdfontsize", L"28");
    defaults.SetAttribute(L"mdcolor", L"#123456");
    CHECK(defaults.GetMarkdownStyle().color == 0xff123456);
    defaults.SetAttribute(L"mdlineheight", L"48");
    CHECK(defaults.GetMarkdownStyle().fontSize == 28 && defaults.GetMarkdownStyle().lineHeight == 48);
    defaults.SetAttribute(L"mdfontsize", L"bad");
    defaults.SetAttribute(L"mdlineheight", L"50");
    CHECK(defaults.GetMarkdownStyle().lineHeight == 50);
    Markdown::Document doc;
    CHECK(Markdown::Parse(Sample::article, doc));
    CHECK(doc.blocks.front().level == 1);
    CHECK(!doc.runs.empty() && doc.runs.back().link == Sample::projectUrl);
    CHECK(Sample::QueueProjectLink(NULL, doc.runs.back().link));
    CHECK(!Sample::QueueProjectLink(NULL, L"demo:tips"));
    CHECK(!Sample::QueueProjectLink(NULL, std::wstring(Sample::projectUrl) + L"/other"));
    CHECK(doc.text.find(L"1. 打开路线库") != std::wstring::npos);
    CHECK(doc.text.find(L"2. 点击离线保存") != std::wstring::npos);
    CHECK(doc.text.find(L"**") == std::wstring::npos);
    for (size_t i = 0; i < doc.blocks.size(); ++i) {
        const Markdown::Block& b = doc.blocks[i];
        CHECK(b.start <= b.end && b.end <= long(doc.text.size()));
    }
    CHECK(Markdown::Parse(L"文本 **粗体** ~~旧~~ *斜体* \xD83D\xDE80 [前往](routes)", doc));
    CHECK(doc.runs.size() == 4 && doc.runs.back().link == L"routes");
    CHECK(doc.text.substr(doc.runs.back().start, 2) == L"前往");
    CHECK(Markdown::Parse(L"前![说明](a)![二](b)尾",doc));
    CHECK(doc.blocks.size() == 4 && doc.blocks[1].image == L"a" && doc.blocks[2].image == L"b");
    CHECK(Markdown::Parse(L"3. 主项\n   - 次项\n\n<b>字</b> &amp; 句子",doc));
    CHECK(doc.text.find(L"3. 主项") == 0 && doc.blocks[1].depth == 2);
    CHECK(doc.text.find(L"<b>字</b> & 句子") != std::wstring::npos);
    CHECK(!Markdown::Parse(std::wstring(1024*1024+1, L'x'),doc));
    CHECK(!Markdown::Parse(L"[link](" + std::wstring(2049, L'a') + L")",doc));
    CHECK(doc.text.find(L"主项") != std::wstring::npos);
    CHECK(Markdown::Parse(L"", doc) && doc.text.empty());
    return 0;
}

/**
 * @brief 比较文字像素、非零原点下的局部重绘和开关前后的排版。
 *
 * @param view 已载入示例文档的控件。
 * @return 验证通过时为零。
 */
static int Sampling(CMarkdownUI* view) {
    const RECT full = {17, 29, 497, 749}, patch = {72, 49, 210, 71};
    view->SetPos(full);
    view->HomeUp();
    const auto origin = view->GetCharPos(3);
    const int lines = view->GetLineCount();
    Gdiplus::Bitmap bitmap(520, 780, PixelFormat24bppRGB);
    Gdiplus::Graphics canvas(&bitmap);
    std::vector<COLORREF> original;
    int changed = 0;
    for (int pass = 0; pass < 3; ++pass) {
        view->SetSmoothRendering(pass != 0);
        HDC dc = canvas.GetHDC();
        CHECK(dc && view->Paint(dc, pass == 2 ? patch : full));
        size_t index = 0;
        for (int y = patch.top; y < patch.bottom; ++y) {
            for (int x = patch.left; x < patch.right; ++x, ++index) {
                auto pixel = GetPixel(dc, x, y);
                CHECK(pixel != CLR_INVALID);
                if (pass == 0) original.push_back(pixel);
                if (pass == 1) {
                    if (original[index] != pixel) ++changed;
                    original[index] = pixel;
                }
                if (pass == 2) CHECK(original[index] == pixel);
            }
        }
        canvas.ReleaseHDC(dc);
        const auto pos = view->GetCharPos(3);
        CHECK(origin.x == pos.x && origin.y == pos.y && view->GetLineCount() == lines);
    }
    fprintf(stderr, "Changed title pixels: %d\n", changed);
    CHECK(changed > 100);
    return 0;
}

/**
 * @brief 在隐藏窗口校验 XML 创建、样式覆盖、内容、字符格式与滚动。
 *
 * @param window 隐藏宿主窗口。
 * @param path 有效样式表示例。
 * @return 通过时为零。
 */
static int Native(HWND window, const wchar_t* path) {
    CPaintManagerUI manager;
    manager.Init(window);
    auto view = Sample::Attach(manager);
    CHECK(view && view->IsReadOnly() && view->GetMarkdownStyle().fontSize == 16);
    CHECK(view->GetMarkdownStyle().imageMaxHeight == 470);
    CHECK(view->IsSmoothRendering());
    view->SetAttribute(L"mdsmooth", L"false");
    CHECK(!view->IsSmoothRendering());
    view->SetAttribute(L"mdsmooth", L"invalid");
    CHECK(!view->IsSmoothRendering());
    view->SetSmoothRendering(true);
    CHECK(view->GetInterface(L"Markdown") == view);
    CHECK(view->GetInterface(DUI_CTR_RICHEDIT) != NULL);
    const RECT initial = {0,0,480,600};
    view->SetPos(initial);
    const long before = view->GetTextLength();
    LRESULT ignored = 0;
    view->TxSendMessage(WM_CHAR, L'X', 0, &ignored);
    CHECK(view->GetTextLength() == before);
    auto text = std::wstring(view->GetText().GetData());
    CHECK(text.find(L"离线地图快速入门") == 0);
    CHECK(text.find(L"未找到地图缩略图") != std::wstring::npos);
    CHECK(text.find(L"云岚湖\r") == std::wstring::npos);
    view->SetSel(0, 15);
    view->SetSmoothRendering(false);
    view->SetSmoothRendering(true);
    CHECK(view->GetSelText().GetLength() >= 15);
    view->SetAttribute(L"mdpreset",L"B");
    CHECK(view->GetMarkdownStyle().fontSize == 14);
    CHECK(view->LoadStyleSheet(path));
    CHECK(view->GetMarkdownStyle().fontSize == 18);
    CHARRANGE range = {};
    view->GetSel(range);
    CHECK(range.cpMin == 0 && range.cpMax == 15);
    const char* const invalidSheets[] = {"{}", "{\"schema\":2}", "{\"schema\":1,\"color\":\"red\"}",
        "{\"schema\":1,\"schema\":1}", "{\"schema\":1,\"fontSize\":60}",
        "{\"schema\":1,\"lineHeight\":1}", "{\"schema\":1,\"url\":\"bad\"}",
        "{\"schema\":1,\"fontSize\":\"18\"}", "{\"schema\":1}{}", "\xff"};
    for (size_t n = 0; n < _countof(invalidSheets); ++n) {
        const char* bad = invalidSheets[n];
        CHECK(!view->SetStyleSheet(bad));
        CHECK(view->GetMarkdownStyle().fontSize == 18);
    }
    CHECK(view->SetMarkdownStyle(MarkdownStyle::PresetB()));
    CHECK(view->GetMarkdownStyle().fontSize == 14);
    view->ClearMarkdownStyle();
    CHECK(view->GetMarkdownStyle().fontSize == 18);
    CHECK(view->SetStyleSheet("") && view->GetMarkdownStyle().fontSize == 14);
    view->SetAttribute(L"mdpreset",L"A");
    long link = static_cast<long>(text.find(L"路线库"));
    CHECK(link > 0);
    view->SetSel(link,link+3);
    CHARFORMAT2 format;
    ZeroMemory(&format, sizeof(format));
    format.cbSize = sizeof(format);
    view->GetSelectionCharFormat(format);
    CHECK(format.dwEffects & CFE_LINK);
    view->SetSel(0,0);
    view->HomeUp();
    const auto pt = view->GetCharPos(link + 1);
    std::wstring target;
    view->SetLinkHandler([&target](const std::wstring& url) { target = url; });
    ENLINK event = {};
    event.chrg.cpMin = link;
    event.chrg.cpMax = link + 3;
    event.msg = WM_LBUTTONDOWN;
    event.lParam = MAKELPARAM(pt.x + 1, pt.y + 5);
    view->OnTxNotify(EN_LINK, &event);
    event.msg = WM_LBUTTONUP;
    view->OnTxNotify(EN_LINK, &event);
    CHECK(target == L"routes");
    target.clear();
    event.msg = WM_LBUTTONDOWN;
    view->OnTxNotify(EN_LINK, &event);
    event.msg = WM_LBUTTONUP;
    event.lParam = MAKELPARAM(pt.x + 40, pt.y + 5);
    view->OnTxNotify(EN_LINK, &event);
    CHECK(target.empty());
    const auto location = MAKELPARAM(pt.x + 1, pt.y + 5);
    view->TxSendMessage(WM_LBUTTONDOWN, MK_LBUTTON, location, &ignored);
    view->TxSendMessage(WM_LBUTTONUP, 0, location, &ignored);
    CHECK(target == L"routes");
    view->SetLinkHandler(CMarkdownUI::LinkHandler());
    view->HomeUp();
    CHECK(view->IsSmoothRendering());
    CHECK(Sampling(view) == 0);
    const int dpis[] = {96, 120, 144, 192};
    const int widths[] = {360, 480};
    for (size_t di = 0; di < _countof(dpis); ++di) {
        const int dpi = dpis[di];
        manager.GetDPIObj()->SetScale(dpi);
        for (size_t wi = 0; wi < _countof(widths); ++wi) {
            const int width = widths[wi];
            RECT rc = {0,0,MulDiv(width,dpi,96),MulDiv(width == 480 ? 720 : 850,dpi,96)};
            view->SetPos(rc);
            view->HomeUp();
            Gdiplus::Bitmap bitmap(rc.right,rc.bottom,PixelFormat24bppRGB);
            Gdiplus::Graphics canvas(&bitmap);
            HDC dc = canvas.GetHDC();
            CHECK(dc && view->Paint(dc,rc,nullptr));
            canvas.ReleaseHDC(dc);
            Gdiplus::Color pixel;
            CHECK(bitmap.GetPixel(4,4,&pixel) == Gdiplus::Ok && pixel.GetR() == 255);
            wchar_t filename[64];
            swprintf_s(filename,L"preview-%d-%d.png",width,dpi);
            const CLSID png = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
            CHECK(bitmap.Save(filename,&png) == Gdiplus::Ok);
            fprintf(stderr, "width=%d dpi=%d lines=%d\n",width,dpi,view->GetLineCount());
        }
    }
    manager.GetDPIObj()->SetScale(96);
    const RECT page = {0,0,480,720};
    view->SetPos(page);
    CHECK(view->SetMarkdownStyle(MarkdownStyle::PresetB()));
    view->HomeUp();
    Gdiplus::Bitmap compact(480,720,PixelFormat24bppRGB);
    Gdiplus::Graphics compactCanvas(&compact);
    HDC compactDC = compactCanvas.GetHDC();
    CHECK(view->Paint(compactDC, page));
    compactCanvas.ReleaseHDC(compactDC);
    const CLSID encoder = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    CHECK(compact.Save(L"compact.png",&encoder) == Gdiplus::Ok);
    view->ClearMarkdownStyle();
    const RECT smallPage = {0,0,360,180};
    view->SetPos(smallPage);
    view->EndDown();
    const auto scrolled = view->GetScrollPos().cy;
    CHECK(scrolled > 0);
    view->SetSmoothRendering(false);
    CHECK(view->GetScrollPos().cy == scrolled);
    view->SetSmoothRendering(true);
    CHECK(view->GetScrollPos().cy == scrolled);
    view->HomeUp();
    CHECK(view->GetScrollPos().cy == 0);
    view->SetText(L"**短文**");
    CHECK(view->GetTextLength() == 2);
    CHECK(view->SetStyleSheet("{\"schema\":1,\"fontFamily\":\"\xe5\xbe\xae\xe8\xbd\xaf\xe9\x9b\x85\xe9\xbb\x91\",\"color\":\"#1a2b3c\",\"h1\":30}"));
    const auto& style = view->GetMarkdownStyle();
    CHECK(style.fontFamily == L"微软雅黑" && style.color == 0xff1a2b3c && style.headings.front() == 30);
    CHECK(!view->SetStyleSheet("{\"schema\":1,\"h1\":999}"));
    CHECK(style.headings.front() == 30);
    CHECK(view->SetMarkdown(L"![alt](lake)"));
    view->SetImageProvider(CMarkdownUI::ImageProvider());
    CHECK(std::wstring(view->GetText().GetData()) == L"alt");
    // RichEdit 可能将连续的两个链接合为同一个 EN_LINK 范围。
    CHECK(view->SetMarkdown(L"[甲](first)[乙](second)"));
    view->SetLinkHandler([&target](const std::wstring& url) { target = url; });
    const POINT second = view->GetCharPos(1);
    event.chrg.cpMin = 0;
    event.chrg.cpMax = 2;
    event.lParam = MAKELPARAM(second.x + 1, second.y + 5);
    event.msg = WM_LBUTTONDOWN;
    view->OnTxNotify(EN_LINK, &event);
    event.msg = WM_LBUTTONUP;
    view->OnTxNotify(EN_LINK, &event);
    CHECK(target == L"second");
    view->SetLinkHandler(CMarkdownUI::LinkHandler());

    view->SetAttribute(L"mdcolor", L"invalid");
    CHECK(view->SetStyleSheet("{\"schema\":1,\"accent\":\"#134579\"}"));
    CHECK(view->GetMarkdownStyle().accent == 0xff134579);
    Markdown::Document prepared;
    CHECK(Markdown::Parse(L"**已解析**", prepared));
    view->SetSel(0, 2);
    view->SetParsedDocument(std::move(prepared));
    view->GetSel(range);
    CHECK(range.cpMin == 0 && range.cpMax == 0 && view->GetScrollPos().cy == 0);
    CHECK(!view->SetMarkdown(std::wstring(1024*1024+1, L'x')));
    CHECK(std::wstring(view->GetText().GetData()) == L"已解析");
    CHECK(Markdown::Parse(L"# 新标题", prepared));
    Markdown::Document snapshot = prepared;
    Markdown::Document copy;
    copy = snapshot;
    CHECK(Markdown::Parse(L"**新正文**", prepared));
    CHECK(snapshot.blocks[0].level == 1 && copy.text == L"新标题");
    view->SetParsedDocument(std::move(copy));
    CHECK(copy.text.empty() && snapshot.text == L"新标题");
    CHECK(std::wstring(view->GetText().GetData()) == snapshot.text);
    view->SetParsedDocument(prepared);
    CHECK(prepared.runs[0].end == 3 && prepared.text == L"新正文");
    CHECK(std::wstring(view->GetText().GetData()) == prepared.text);
    CHECK(view->SetMarkdown(L"短文") && view->GetTextLength() == 2);
    CHECK(view->SetMarkdown(L"") && view->GetTextLength() == 0);
    return 0;
}

/**
 * @brief 运行自包含的离线检查。
 *
 * @param argc 参数数量。
 * @param argv 样式表路径参数。
 * @return 非零表示存在失败。
 */
int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 2);
    CHECK(Models() == 0);
    OleInitialize(nullptr);
    CPaintManagerUI::SetInstance(GetModuleHandle(nullptr));
    HWND window = CreateWindow(L"STATIC",L"",WS_POPUP,0,0,1024,2048,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
    CHECK(window);
    int result = Native(window, argv[1]);
    DestroyWindow(window);
    CPaintManagerUI::Term();
    OleUninitialize();
    return result;
}
