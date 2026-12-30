#include "../UIlib.h"

#if DUILIB_USE_MARKDOWN
#include "Markdown/MarkdownStyleInternal.h"
#include <algorithm>
#include <fstream>
#include <share.h>
#include <utility>
#include <richole.h>
#include <textserv.h>
#if defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#endif

namespace DuiLib {
/**
 * @brief 实现全局工厂使用的 Markdown 控件创建函数。
 *
 * @return 新创建的 Markdown 控件。
 */
IMPLEMENT_DUICONTROL(CMarkdownUI)

/**
 * @brief 将不透明 ARGB 转换成 RichEdit 的颜色。
 *
 * @param argb 样式颜色。
 * @return Windows 颜色值。
 */
static COLORREF ToColor(unsigned argb) {
    return RGB(argb >> 16, argb >> 8, argb);
}

/**
 * @brief 创建只读多行控件并启用自动换行。
 */
CMarkdownUI::CMarkdownUI()
    : privateFont_(NULL), hasOverride_(false), imageRevision_(0), queryingImages_(false), smooth_(false), busy_(false),
      width_(0), dpi_(96), dcDpi_(96), pressed_(-1), surface_(NULL), down_() {
    SetMultiLine(true);
    SetRich(true);
    SetReadOnly(true);
    SetWordWrap(true);
    SetTransparent(true);
    SetWinStyle(GetWinStyle() | WS_VSCROLL | ES_AUTOVSCROLL | ES_READONLY);
    RECT inset = {30, 12, 30, 12};
    SetInset(inset);
}

/**
 * @brief 释放阅读器复用的平滑采样位图。
 *
 * @param bitmap 当前位图句柄，释放后置空。
 */
static void ReleaseSurface(HBITMAP& bitmap) {
    if (bitmap) DeleteObject(bitmap);
    bitmap = NULL;
}

/**
 * @brief 销毁阅读器时撤销自身的字体注册，不影响其他控件。
 */
CMarkdownUI::~CMarkdownUI() {
    ReleaseSurface(surface_);
    if (privateFont_) RemoveFontMemResourceEx(privateFont_);
}

/**
 * @brief 在本地读取并验证字体家族，成功后原子替换当前文件字体。
 *
 * @param path 受信任的本地字体文件绝对路径。
 * @param family 文件中的字体家族名。
 * @return 加载、注册和应用均成功时为真。
 */
bool CMarkdownUI::SetFontFile(const std::wstring& path, const std::wstring& family) {
    if (path.size() < 7 || path.find(L'\0') != std::wstring::npos || path[1] != L':' ||
        (path[2] != L'\\' && path[2] != L'/') || path.find(L':', 2) != std::wstring::npos)
        return false;
    const wchar_t root[] = {path[0], L':', L'\\', 0};
    const UINT drive = GetDriveTypeW(root);
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE && drive != DRIVE_RAMDISK) return false;
    const wchar_t* ext = path.c_str() + path.size() - 4;
    if (_wcsicmp(ext, L".ttf") && _wcsicmp(ext, L".otf") && _wcsicmp(ext, L".ttc")) return false;
    MarkdownStyle probe;
    probe.fontFamily = family;
    if (!probe.IsValid()) return false;
    // 验证家族和读入字节期间拒绝写入，确保两者来自同一个文件。
    std::ifstream file(path.c_str(), std::ios::binary | std::ios::ate, _SH_DENYWR);
    if (!file) return false;
    const std::streamoff length = file.tellg();
    if (length <= 0 || length > 64 * 1024 * 1024) return false;
    const int bytes = static_cast<int>(length);
    std::vector<char> buffer(bytes);
    file.seekg(0);
    if (!file.read(&buffer[0], bytes)) return false;
    Gdiplus::PrivateFontCollection collection;
    // GDI+ 会缓存内存字体地址，临时缓冲被复用时可能查到上一份字体。
    if (collection.AddFontFile(path.c_str()) != Gdiplus::Ok) return false;
    Gdiplus::FontFamily match(family.c_str(), &collection);
    if (match.GetLastStatus() != Gdiplus::Ok) return false;
    DWORD count = 0;
    HANDLE loaded = AddFontMemResourceEx(&buffer[0], bytes, NULL, &count);
    if (!loaded) return false;
    HANDLE previous = privateFont_;
    privateFont_ = loaded;
    privateFamily_.swap(probe.fontFamily);
    if (previous) RemoveFontMemResourceEx(previous);
    ApplyStyle();
    return true;
}

/**
 * @brief 撤销当前阅读器的字体注册并重新应用原样式。
 */
void CMarkdownUI::ClearFontFile() {
    if (!privateFont_) return;
    RemoveFontMemResourceEx(privateFont_);
    privateFont_ = NULL;
    privateFamily_.clear();
    ApplyStyle();
}

/**
 * @brief 返回控件运行时类名。
 *
 * @return Markdown 控件名。
 */
LPCTSTR CMarkdownUI::GetClass() const {
    return _T("MarkdownUI");
}

/**
 * @brief 提供 Markdown 类型查询，并兼容 RichEdit 的既有接口。
 *
 * @param name 需要查询的接口名称。
 * @return 接口指针，未知名称返回空指针。
 */
LPVOID CMarkdownUI::GetInterface(LPCTSTR name) {
    if (!name) return NULL;
    if (_tcscmp(name, DUI_CTR_MARKDOWN) == 0) return static_cast<CMarkdownUI*>(this);
    return CRichEditUI::GetInterface(name);
}

/**
 * @brief 初始化底层文本服务并加载可能预置的文档。
 */
void CMarkdownUI::DoInit() {
    EnableScrollBar(true, false);
    CRichEditUI::DoInit();
    if (!m_pTwh) return;
    SetReadOnly(true);
    SetAutoURLDetect(false);
    SetEventMask(ENM_LINK);
    SetUndoLimit(0);
    LayoutDocument(true);
}

/**
 * @brief 解析并整体替换当前文档。
 *
 * @param source UTF-16 格式的 Markdown 正文。
 * @return 解析成功时为真，失败保留原文。
 */
bool CMarkdownUI::SetMarkdown(const std::wstring& source) {
    Markdown::Document document;
    if (!Markdown::Parse(source, document)) return false;
    SetParsedDocument(std::move(document));
    return true;
}

/**
 * @brief 在改动阅读器前核对外部文档的标题级别与 UTF-16 区间。
 *
 * @param document 由宿主转交的解析结果。
 * @return 所有段落和行内格式均可用于当前文档时为真。
 */
static bool ValidRanges(const Markdown::Document& document) {
    if (document.text.size() > LONG_MAX || document.blocks.size() > 8192 ||
        document.runs.size() > 32768) return false;
    long previous = 0;
    size_t index = 0;
    for (size_t i = 0; i < document.blocks.size(); ++i) {
        const Markdown::Block& block = document.blocks[i];
        if (block.start < previous || block.end < block.start ||
            static_cast<size_t>(block.end) > document.text.size()) return false;
        if (block.kind == Markdown::Kind::Heading && (block.level < 1 || block.level > 6)) return false;
        previous = block.start;
        while (index < document.runs.size() && document.runs[index].start < block.end) {
            const Markdown::Run& run = document.runs[index++];
            if (run.start < previous || run.end <= run.start || run.end > block.end) return false;
            previous = run.end;
        }
        previous = block.end;
    }
    return index == document.runs.size() && static_cast<size_t>(previous) == document.text.size();
}

/**
 * @brief 将后台准备的段落和样式区间移入控件，重置选区与滚动位置。
 *
 * @param document 已完成解析的文档。
 */
void CMarkdownUI::SetParsedDocument(Markdown::Document document) {
    if (!ValidRanges(document)) return;
    document_ = std::move(document);
    if (document_.text.empty()) ReleaseSurface(surface_);
    ++imageRevision_;
    pressed_ = -1;
    RefreshImages();
    if (m_pTwh) { SetSel(0, 0); HomeUp(); }
}

/**
 * @brief 将宿主的 TCHAR 属性转换为排版器使用的 UTF-16 文本。
 *
 * @param text Unicode 字符串或系统代码页下的窄字符串。
 * @return 转换后的文本，空指针返回空字符串。
 */
static std::wstring MarkdownText(LPCTSTR text) {
    if (!text || !*text) return std::wstring();
#ifdef _UNICODE
    return text;
#else
    int count = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    if (count <= 1) return std::wstring();
    std::wstring result(count, L'\0');
    if (!MultiByteToWideChar(CP_ACP, 0, text, -1, &result[0], count)) return std::wstring();
    result.resize(count - 1);
    return result;
#endif
}

/**
 * @brief 通过通用文本入口更新 Markdown 排版模型。
 *
 * @param text Markdown 原文，空指针表示清空。
 */
void CMarkdownUI::SetText(LPCTSTR text) {
    SetMarkdown(MarkdownText(text));
}

/**
 * @brief 读取当前生效的样式。
 *
 * @return 引用在控件销毁前有效。
 */
const MarkdownStyle& CMarkdownUI::GetMarkdownStyle() const {
    return style_;
}

/**
 * @brief 设置优先级最高的完整 C++ 样式。
 *
 * @param style 显式覆盖的样式。
 * @return 样式是否有效。
 */
bool CMarkdownUI::SetMarkdownStyle(const MarkdownStyle& style) {
    if (!style.IsValid()) return false;
    override_ = style;
    hasOverride_ = true;
    ApplyStyle();
    return true;
}

/**
 * @brief 撤销 C++ 样式覆盖并重新合成其他样式。
 */
void CMarkdownUI::ClearMarkdownStyle() {
    hasOverride_ = false;
    ApplyStyle();
}

/**
 * @brief 原子应用独立样式表。
 *
 * @param json UTF-8 样式表，空字符串移除样式表。
 * @return 解析校验成功时为真。
 */
bool CMarkdownUI::SetStyleSheet(const std::string& json) {
    Markdown::Attributes next;
    if (!json.empty() && !Markdown::ReadSheet(json, next)) return false;
    sheet_.swap(next);
    if (ApplyStyle()) return true;
    sheet_.swap(next);
    return false;
}

/**
 * @brief 从本地文件读取有限长度的独立样式表。
 *
 * @param path 宿主提供的文件名。
 * @return 文件存在且有效时为真。
 */
bool CMarkdownUI::LoadStyleSheet(const std::wstring& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) return false;
    std::string data(16385, '\0');
    file.read(&data[0], static_cast<std::streamsize>(data.size()));
    if (file.bad() || !file.gcount() || file.gcount() > 16384) return false;
    data.resize(static_cast<size_t>(file.gcount()));
    return SetStyleSheet(data);
}

/**
 * @brief 接收宿主提供的链接回调。
 *
 * @param handler 仅在同一链接按下并松开后调用。
 */
void CMarkdownUI::SetLinkHandler(LinkHandler handler) {
    onLink_ = std::move(handler);
}

/**
 * @brief 安装同步图片查询回调并刷新图片。
 *
 * @param provider 宿主缓存查询，未命中时返回空指针。
 */
void CMarkdownUI::SetImageProvider(ImageProvider provider) {
    ++imageRevision_;
    provider_ = std::move(provider);
    RefreshImages();
}

/**
 * @brief 在宿主图片缓存更新后重新解析占位并保持选区。
 */
void CMarkdownUI::RefreshImages() {
    // 查询中再次刷新同一版本无需重复进入。切文或更换提供器后，只提交最新结果。
    if (queryingImages_) return;
    queryingImages_ = true;
    try {
        // 若宿主每次查询都切文，限制同步重试次数，最终以最新文章的替代文字显示。
        for (int attempt = 0; attempt < 2; ++attempt) {
            const unsigned revision = imageRevision_;
            ImageProvider query = provider_;
            ImageMap next;
            // 缓存仅对本次刷新有效，未命中也去重。宿主更新图片后可立即重新查询。
            std::map<std::wstring, std::shared_ptr<Gdiplus::Image>> resolved;
            unsigned remaining = 16 * 1024 * 1024; // 以源像素计，32 位位图约 64 MiB。
            for (size_t i = 0; query && i < document_.blocks.size(); ++i) {
                const Markdown::Block& block = document_.blocks[i];
                if (block.kind != Markdown::Kind::Image || block.image.empty()) continue;
                const long start = block.start;
                const std::wstring id = block.image;
                auto found = resolved.find(id);
                if (found == resolved.end()) {
                    if (resolved.size() >= 256 || !remaining) continue;
                    auto image = query(id);
                    if (revision != imageRevision_) break;
                    const UINT w = image ? image->GetWidth() : 0;
                    const UINT h = image ? image->GetHeight() : 0;
                    if (w && h && w <= remaining / h) remaining -= w * h;
                    else image.reset();
                    found = resolved.insert(std::make_pair(id, image)).first;
                }
                if (found->second) next[start] = found->second;
            }
            if (revision == imageRevision_) {
                images_.swap(next);
                break;
            }
            images_.clear();
        }
    } catch (...) {
        queryingImages_ = false;
        images_.clear();
        LayoutDocument(true);
        throw;
    }
    queryingImages_ = false;
    LayoutDocument(true);
}

/**
 * @brief 处理 Markdown 专属属性并转发公共属性。
 *
 * @param attribute XML 属性名称。
 * @param input XML 属性值。
 */
void CMarkdownUI::SetAttribute(LPCTSTR attribute, LPCTSTR input) {
    if (!attribute || !input) return;
    if (_tcsnicmp(attribute, _T("md"), 2) && _tcsicmp(attribute, _T("markdown"))) {
        CRichEditUI::SetAttribute(attribute, input);
        return;
    }
    const std::wstring keyText = MarkdownText(attribute);
    const std::wstring valueText = MarkdownText(input);
    const wchar_t* name = keyText.c_str();
    const wchar_t* value = valueText.c_str();
    if (_wcsicmp(name, L"mdsmooth") == 0) {
        if (!_wcsicmp(value, L"true")) SetSmoothRendering(true);
        else if (!_wcsicmp(value, L"false")) SetSmoothRendering(false);
        return;
    }
    if (_wcsicmp(name, L"markdown") == 0) {
        SetMarkdown(value);
        return;
    }
    if (_wcsnicmp(name, L"md", 2) == 0) {
        static const wchar_t* const keys[] = {L"base", L"fontSize", L"lineHeight", L"paddingX", L"paragraphGap",
                         L"fontFamily", L"codeFont", L"color", L"accent", L"headingColor",
                         L"quoteBackground", L"codeBackground", L"imageMaxHeight",
                         L"h1", L"h2", L"h3", L"h4", L"h5", L"h6"};
        for (size_t i = 0; i < _countof(keys); ++i) {
            const wchar_t* key = keys[i];
            const auto attr = wcscmp(key, L"base") == 0 ? L"preset" : key;
            if (_wcsicmp(name + 2, attr) == 0) {
                // 字号和行高可能按任意顺序到达。未配对的值不能影响其他样式入口。
                const bool metric = wcscmp(key, L"fontSize") == 0 || wcscmp(key, L"lineHeight") == 0;
                Markdown::Attributes previous = xml_;
                if (metric && !pendingMetrics_.empty()) {
                    const wchar_t* other = wcscmp(key, L"fontSize") == 0 ? L"lineHeight" : L"fontSize";
                    if (pendingMetrics_.count(other)) xml_[other] = pendingMetrics_[other];
                    pendingMetrics_.clear();
                    xml_[key] = value;
                    if (ApplyStyle()) return;
                    xml_ = previous;
                }
                xml_[key] = value;
                if (!ApplyStyle()) {
                    xml_.swap(previous);
                    if (metric) pendingMetrics_[key] = value;
                }
                return;
            }
        }
        return;
    }
}

/**
 * @brief 更改平滑绘制配置，仅使当前画面失效。
 *
 * @param enabled 是否启用平滑绘制。
 */
void CMarkdownUI::SetSmoothRendering(bool enabled) {
    if (smooth_ == enabled) return;
    smooth_ = enabled;
    if (!enabled) ReleaseSurface(surface_);
    Invalidate();
}

/**
 * @brief 读取平滑绘制配置。
 *
 * @return 启用时为真。
 */
bool CMarkdownUI::IsSmoothRendering() const {
    return smooth_;
}

/**
 * @brief 将二倍采样的顶向下位图原地缩小，保留原始行跨度。
 *
 * @param pixels 不透明 BGRA 像素缓冲区。
 * @param stride 位图每行的实际像素数。
 * @param width 输出宽度，单位为像素。
 * @param height 输出高度，单位为像素。
 */
static void ReduceSamples(DWORD* pixels, int stride, int width, int height) {
    for (int y = 0; y < height; ++y) {
        auto dest = pixels + stride * y;
        auto a = pixels + 2 * stride * y;
        auto b = a + stride;
        int x = 0;
#if defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
        // 每次合成两个输出像素，按通道先求和再舍入，与标量路径保持逐像素一致。
        const __m128i zero = _mm_setzero_si128();
        for (; x + 1 < width; x += 2, a += 4, b += 4) {
            const __m128i top = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a));
            const __m128i bottom = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b));
            const __m128i lo = _mm_add_epi16(_mm_unpacklo_epi8(top, zero), _mm_unpacklo_epi8(bottom, zero));
            const __m128i hi = _mm_add_epi16(_mm_unpackhi_epi8(top, zero), _mm_unpackhi_epi8(bottom, zero));
            const __m128i sum = _mm_add_epi16(_mm_unpacklo_epi64(lo, hi), _mm_unpackhi_epi64(lo, hi));
            const __m128i avg = _mm_srli_epi16(_mm_add_epi16(sum, _mm_set1_epi16(2)), 2);
            _mm_storel_epi64(reinterpret_cast<__m128i*>(dest + x),
                             _mm_or_si128(_mm_packus_epi16(avg, zero), _mm_set1_epi32(0xff000000)));
        }
#endif
        for (; x < width; ++x, a += 2, b += 2) {
            // 红蓝通道间隔 16 位，可并行累加四个样本而不发生串位。
            const DWORD rb = 0xff00ff, green = 0xff00;
            const auto sum = [a, b](DWORD mask) {
                return (a[0] & mask) + (a[1] & mask) + (b[0] & mask) + (b[1] & mask);
            };
            dest[x] = (((sum(rb) + 0x20002) >> 2) & rb) |
                      (((sum(green) + 0x200) >> 2) & green) | 0xff000000;
        }
    }
}

/**
 * @brief 通过 RichEdit 的 OLE 接口取得文本服务，不依赖 DuiLib 的私有宿主实现。
 *
 * @param view 已完成初始化的文本控件。
 * @return 调用者负责释放的接口，当前实现不支持时为空。
 */
static ITextServices* AcquireServices(CRichEditUI& view) {
    IRichEditOle* ole = nullptr;
    LRESULT result = 0;
    view.TxSendMessage(EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(&ole), &result);
    if (!ole) return nullptr;
    // DLL 构建不一定导出 IID_ITextServices。
    const IID servicesId = {0x8d33f740, 0xcf58, 0x11ce, {0xa8, 0x9d, 0, 0xaa, 0, 0x6c, 0xad, 0xc5}};
    ITextServices* services = nullptr;
    ole->QueryInterface(servicesId, reinterpret_cast<void**>(&services));
    ole->Release();
    return services;
}

/**
 * @brief 对正文更新区域做二倍采样并还原到原始尺寸。
 *
 * @param dc 目标设备上下文。
 * @param paint 待刷新区域。
 * @param stop 停止绘制的控件。
 * @return 是否继续绘制。
 */
bool CMarkdownUI::DoPaint(HDC dc, const RECT& paint, CControlUI* stop) {
    if (!smooth_ || !m_pTwh || busy_ || document_.text.empty() || m_bVScrollBarFixing ||
        GetCount() || (m_pHorizontalScrollBar && m_pHorizontalScrollBar->IsVisible()) ||
        (m_pManager->IsLayered() && (GetBkColor() >> 24) != 255))
        return CRichEditUI::DoPaint(dc, paint, stop);

    RECT area = ContentRect(), dirty = {};
    const auto pad = GetTextPadding();
    area.left += pad.left;
    area.top += pad.top;
    area.right -= pad.right;
    area.bottom -= pad.bottom;
    // 按整个可视区决定是否回退，避免局部重绘时切换采样模式。临时位图上限 32 MiB。
    if (!IntersectRect(&dirty, &area, &paint) || area.right - area.left > 8192 ||
        area.bottom - area.top > 8192 || (area.right - area.left) * (area.bottom - area.top) > 2097152)
        return CRichEditUI::DoPaint(dc, paint, stop);

    auto services = AcquireServices(*this);
    if (!services) return CRichEditUI::DoPaint(dc, paint, stop);
    const int x = dirty.left, y = dirty.top, w = dirty.right - x, h = dirty.bottom - y;
    HDC mem = CreateCompatibleDC(dc);
    // 只复用位图，每次创建独立 DC，避免文本服务留下的裁剪和坐标变换影响下次绘制。
    BITMAP info = {};
    const int aw = area.right - area.left, ah = area.bottom - area.top;
    if (surface_ && (!GetObject(surface_, sizeof(info), &info) ||
        info.bmWidth < w * 2 || info.bmHeight < h * 2 ||
        info.bmWidth > aw * 2 || info.bmHeight > ah * 2)) ReleaseSurface(surface_);
    HBITMAP bitmap = surface_;
    surface_ = NULL;
    BYTE* pixels = static_cast<BYTE*>(info.bmBits);
    int stride = info.bmWidthBytes / sizeof(DWORD);
    if (!bitmap) {
        bitmap = CRenderEngine::CreateARGB32Bitmap(dc, w * 2, -h * 2, &pixels);
        stride = w * 2;
    }
    HGDIOBJ old = mem && bitmap ? SelectObject(mem, bitmap) : NULL;
    bool ok = false;
    if (old && old != HGDI_ERROR) {
        CRenderClip clip;
        CRenderClip::GenerateClip(dc, paint, clip);
        CControlUI::DoPaint(dc, paint, stop);
        // 先复制已绘制的背景，再仅缩放文字的设备变换，原生排版与命中坐标保持不变。
        XFORM scale = {2, 0, 0, 2, -2.f * x, -2.f * y};
        if (StretchBlt(mem, 0, 0, w * 2, h * 2, dc, x, y, w, h, SRCCOPY) &&
            SetGraphicsMode(mem, GM_ADVANCED) && SetWorldTransform(mem, &scale)) {
            RECTL bounds = {area.left, area.top, area.right, area.bottom};
            auto hr = services->TxDraw(DVASPECT_CONTENT, 0, nullptr, nullptr, mem, nullptr,
                                       &bounds, nullptr, &dirty, nullptr, 0, 0);
            if (SUCCEEDED(hr) && ModifyWorldTransform(mem, nullptr, MWT_IDENTITY)) {
                GdiFlush();
                ReduceSamples(reinterpret_cast<DWORD*>(pixels), stride, w, h);
                ok = BitBlt(dc, x, y, w, h, mem, 0, 0, SRCCOPY) != FALSE;
            }
        }
        SelectObject(mem, old);
    }
    services->Release();
    if (mem) DeleteDC(mem);
    if (ok && smooth_ && !document_.text.empty() && !surface_) surface_ = bitmap;
    else if (bitmap) DeleteObject(bitmap);
    if (!ok) return CRichEditUI::DoPaint(dc, paint, stop);
    if (m_pVerticalScrollBar && m_pVerticalScrollBar == stop) return false;
    if (m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible())
        return m_pVerticalScrollBar->Paint(dc, paint, stop);
    return true;
}

/**
 * @brief 响应布局和 DPI 变化。
 *
 * @param rc 新的客户区坐标。
 * @param invalidate 是否请求重绘。
 */
void CMarkdownUI::SetPos(RECT rc, bool invalidate) {
    CRichEditUI::SetPos(rc, invalidate);
    const auto area = ContentRect();
    if (!m_pTwh || busy_) return;
    if (dpi_ != m_pManager->GetDPIObj()->GetDPI()) {
        LayoutDocument(false);
        return;
    }
    const int width = area.right - area.left;
    if (width_ == width) return;
    // 父类已更新文本服务的客户区，自动换行无需重设字号、字形和全部行内格式。
    width_ = width;
    if (images_.empty() || width <= 0) return;
    busy_ = true;
    CHARRANGE selection = {};
    POINT scroll = {};
    GetSel(selection);
    TxSendMessage(EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll), NULL);
    PARAFORMAT2 para;
    ZeroMemory(&para, sizeof(para));
    para.cbSize = sizeof(para);
    para.dwMask = PFM_LINESPACING;
    para.bLineSpacingRule = 4;
    for (auto i = images_.begin(); i != images_.end(); ++i) {
        SetSel(i->first, i->first + 1);
        para.dyLineSpacing = Twips(Fit(*i->second).cy);
        // 仅调整此图片所在段落，不替换宿主保存的默认段落格式。
        TxSendMessage(EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&para), NULL);
    }
    SetSel(selection);
    TxSendMessage(EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll), NULL);
    SetModify(false);
    busy_ = false;
    Invalidate();
}

/**
 * @brief 先画引用、代码块背景与图片，再由文本服务绘制文字。
 *
 * @param dc 当前设备上下文。
 */
void CMarkdownUI::PaintBkColor(HDC dc) {
    CRichEditUI::PaintBkColor(dc);
    if (!m_pTwh || busy_ || !width_) return;
    const auto clip = ContentRect();
    if (IsRectEmpty(&clip)) return;
    Gdiplus::Graphics g(dc);
    if (smooth_) {
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    }
    g.SetClip(Gdiplus::Rect(clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top));
    for (size_t i = 0; i < document_.blocks.size(); ++i) {
        const Markdown::Block& block = document_.blocks[i];
        using Markdown::Kind;
        if (!block.quote && block.kind != Kind::Code && block.kind != Kind::Rule && block.kind != Kind::Image) continue;
        int top = GetCharPos(block.start).y;
        if (top >= clip.bottom) break;
        int w = clip.right - clip.left;
        auto image = images_.find(block.start);
        if (image != images_.end()) {
            SIZE size = Fit(*image->second);
            if (top + size.cy > clip.top)
                g.DrawImage(image->second.get(), int(clip.left + (w - size.cx) / 2), top, int(size.cx), int(size.cy));
        } else if (block.kind == Kind::Rule) {
            Gdiplus::SolidBrush rule(0xffd5dfe9);
            g.FillRectangle(&rule, int(clip.left), top + Scale(5), w, Scale(1));
        } else if (block.quote || block.kind == Kind::Code) {
            int last = GetCharPos((std::max)(block.start, block.end - 1)).y;
            int height = last - top + Scale(style_.lineHeight + 6);
            Gdiplus::SolidBrush bg(block.quote ? style_.quoteBackground : style_.codeBackground);
            g.FillRectangle(&bg, int(clip.left), top - Scale(3), w, height);
            if (block.quote) {
                Gdiplus::SolidBrush bar(style_.accent);
                g.FillRectangle(&bar, int(clip.left), top - Scale(3), Scale(3), height);
            }
        }
    }
}

/**
 * @brief 处理原生链接通知并避免拖选误触。
 *
 * @param code RichEdit 通知类型。
 * @param payload 通知附加信息。
 */
void CMarkdownUI::OnTxNotify(DWORD code, void* payload) {
    if (code != EN_LINK || !payload) {
        CRichEditUI::OnTxNotify(code, payload);
        return;
    }
    const auto& e = *static_cast<ENLINK*>(payload);
    POINT pt = {GET_X_LPARAM(e.lParam), GET_Y_LPARAM(e.lParam)};
    if (e.msg == WM_LBUTTONDOWN) {
        pressed_ = e.chrg.cpMin;
        down_ = pt;
    } else if (e.msg == WM_LBUTTONUP) {
        long start = pressed_;
        pressed_ = -1;
        if (!onLink_ || start != e.chrg.cpMin ||
            abs(pt.x - down_.x) >= GetSystemMetrics(SM_CXDRAG) ||
            abs(pt.y - down_.y) >= GetSystemMetrics(SM_CYDRAG)) return;
        int pos = CharFromPos(pt);
        // 字符区间右端不包含在内，最后一个字符右半边可命中末尾插入点。
        if (pos == e.chrg.cpMax && pos > start) --pos;
        if (pos < start || pos >= e.chrg.cpMax) return;
        for (size_t i = 0; i < document_.runs.size(); ++i) {
            const Markdown::Run& run = document_.runs[i];
            if (run.link.empty() || pos < run.start || pos >= run.end) continue;
            auto callback = onLink_;
            const auto url = run.link;
            callback(url);
            return;
        }
    }
}

/**
 * @brief 按预设、XML、样式表、显式覆盖合成最终样式。
 *
 * @return 组合是否合法。
 */
bool CMarkdownUI::ApplyStyle() {
    auto preset = [](const Markdown::Attributes& attrs) -> std::wstring {
        auto it = attrs.find(L"base");
        return it == attrs.end() ? std::wstring() : it->second;
    };
    const std::wstring xmlBase = preset(xml_);
    if (!sheet_.empty()) {
        // 即使样式表覆盖了相关字段，也必须保证卸载样式表后 XML 可独立生效。
        MarkdownStyle fallback = xmlBase == L"B" ? MarkdownStyle::PresetB() : MarkdownStyle::PresetA();
        if (!Markdown::Overlay(xml_, fallback) || !fallback.IsValid()) return false;
    }
    std::wstring base = preset(sheet_);
    if (base.empty()) base = xmlBase;
    auto next = base == L"B" ? MarkdownStyle::PresetB() : MarkdownStyle::PresetA();
    if (!Markdown::Overlay(xml_, next) || !Markdown::Overlay(sheet_, next) || !next.IsValid()) return false;
    style_ = hasOverride_ ? override_ : next;
    if (privateFont_) style_.fontFamily = privateFamily_;
    RECT inset = {style_.paddingX, 12, style_.paddingX, 12};
    SetInset(inset);
    LayoutDocument(false);
    return true;
}

/**
 * @brief 取得当前内容可用区域。
 *
 * @return 扣除边距和滚动条的设备像素矩形。
 */
RECT CMarkdownUI::ContentRect() const {
    RECT rc = GetPos();
    RECT pad = GetInset();
    rc.left += pad.left;
    rc.right -= pad.right;
    rc.top += pad.top;
    rc.bottom -= pad.bottom;
    if (m_pVerticalScrollBar && m_pVerticalScrollBar->IsVisible())
        rc.right -= m_pVerticalScrollBar->GetFixedWidth();
    return rc;
}

/**
 * @brief 缩放逻辑像素。
 *
 * @param px 逻辑像素。
 * @return 设备像素。
 */
int CMarkdownUI::Scale(int px) const {
    return MulDiv(px, dpi_, 96);
}

/**
 * @brief 计算原生文本排版单位。
 *
 * @param px 设备像素。
 * @return 二十分之一磅数。
 */
int CMarkdownUI::Twips(int px) const {
    return MulDiv(px, 1440, dcDpi_);
}

/**
 * @brief 按可用宽高等比缩放图片。
 *
 * @param image 宿主图片。
 * @return 目标像素尺寸。
 */
SIZE CMarkdownUI::Fit(Gdiplus::Image& image) const {
    const double w = image.GetWidth(), h = image.GetHeight();
    RECT rc = ContentRect();
    double ratio = (std::min)((rc.right - rc.left) / w, Scale(style_.imageMaxHeight) / h);
    SIZE result = {(std::max)(1L, long(w * ratio)), (std::max)(1L, long(h * ratio))};
    return result;
}

namespace {
// 每次排版最多按正文、代码两套字体创建查询环境。按需探测，普通段落不创建 GDI 对象。
class FontCoverage {
public:
    /**
     * @brief 记住排版使用的实际字体名。
     *
     * @param family 由控件样式持有的字体名。
     */
    explicit FontCoverage(const std::wstring& family)
        : family_(family), dc_(NULL), font_(NULL), old_(NULL), checked_(false) {}

    /**
     * @brief 还原并释放本次排版的字形查询资源。
     */
    ~FontCoverage() {
        if (old_) SelectObject(dc_, old_);
        if (dc_) DeleteDC(dc_);
        if (font_) DeleteObject(font_);
    }

    /**
     * @brief 检查指定字体本身是否具备目标基本平面字形。
     *
     * @param ch 待查的单个 UTF-16 字符。
     * @return 有对应字形时返回真。
     */
    bool Has(wchar_t ch) {
        if (!checked_) {
            checked_ = true;
            dc_ = CreateCompatibleDC(NULL);
            font_ = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                DEFAULT_PITCH, family_.c_str());
            if (dc_ && font_) old_ = SelectObject(dc_, font_);
        }
        if (!old_) return false;
        std::map<wchar_t, bool>::iterator it = known_.find(ch);
        if (it != known_.end()) return it->second;
        WORD glyph = 0;
        const bool found = GetGlyphIndicesW(dc_, &ch, 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS) == 1 &&
                           glyph != 0xffff && glyph != 0;
        known_[ch] = found;
        return found;
    }

private:
    const std::wstring& family_; ///< 当前排版字体名。
    HDC dc_; ///< 惰性创建的内存设备上下文。
    HFONT font_; ///< 本次查询使用的字体。
    HGDIOBJ old_; ///< 恢复设备上下文所需的原字体。
    bool checked_; ///< 是否尝试过创建查询环境。
    std::map<wchar_t, bool> known_; ///< 同一次排版内的字形命中缓存。
};

/**
 * @brief 保留宿主提供的韩文与符号字形，缺失时为旧版 RichEdit 指定回退字体。
 *
 * @param text UTF-16 正文。
 * @param pos 当前字符偏移，返回时移到下一个完整字符。
 * @param coverage 正文或代码的字体覆盖信息。
 * @return 需要单独指定的字体，空指针表示保留原格式。
 */
const wchar_t* FallbackFace(const std::wstring& text, size_t& pos, FontCoverage& coverage) {
    unsigned ch = text[pos++];
    if (ch >= 0xd800 && ch <= 0xdbff && pos < text.size() &&
        text[pos] >= 0xdc00 && text[pos] <= 0xdfff) {
        ch = 0x10000 + (ch - 0xd800) * 1024 + text[pos++] - 0xdc00;
    }
    if (ch >= 0xac00 && ch <= 0xd7a3)
        return coverage.Has(static_cast<wchar_t>(ch)) ? NULL : L"Malgun Gothic";
    if (ch >= 0x2600 && ch <= 0x27bf && !coverage.Has(static_cast<wchar_t>(ch)))
        return L"Segoe UI Emoji";
    if ((ch >= 0x1f300 && ch <= 0x1faff) || (ch >= 0x1f1e6 && ch <= 0x1f1ff)) return L"Segoe UI Emoji";
    return NULL;
}
}

/**
 * @brief 重新排版并恢复原选区与滚动位置。
 *
 * @param replace 是否同时更新底层文字。
 */
void CMarkdownUI::LayoutDocument(bool replace) {
    if (!m_pTwh || busy_) return;
    busy_ = true;
    const auto content = ContentRect();
    width_ = content.right - content.left;
    dpi_ = m_pManager->GetDPIObj()->GetDPI();
    dcDpi_ = GetDeviceCaps(m_pManager->GetPaintDC(), LOGPIXELSY);
    if (!dcDpi_) dcDpi_ = 96;
    CHARRANGE selection = {};
    GetSel(selection);
    POINT scroll = {};
    TxSendMessage(EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll), nullptr);
    if (replace) {
        auto text = document_.text;
        for (size_t i = 0; i < document_.blocks.size(); ++i) {
            const Markdown::Block& b = document_.blocks[i];
            if (images_.count(b.start)) std::fill(text.begin() + b.start, text.begin() + b.end, L'\u200b');
        }
        SetLimitText(static_cast<int>(text.size() + 1));
        // 两种工程都直接写入宽字符，避免 ANSI 代码页破坏文本和区间坐标。
        SetSel(0, -1);
        ReplaceSelW(text.c_str(), false);
    }
    using namespace Markdown;
    size_t index = 0;
    for (size_t i = 0; i < document_.blocks.size(); ++i) {
        const Markdown::Block& b = document_.blocks[i];
        const bool heading = b.kind == Kind::Heading;
        const bool code = b.kind == Kind::Code;
        const int size = heading ? style_.headings[b.level - 1] : style_.fontSize;
        auto image = images_.find(b.start);
        int line = Scale((std::max)(style_.lineHeight, size * 4 / 3));
        if (image != images_.end()) line = Fit(*image->second).cy;
        if (b.kind == Kind::Rule) line = Scale(10);
        SetSel(b.start, b.end);
        PARAFORMAT2 para;
        ZeroMemory(&para, sizeof(para));
        para.cbSize = sizeof(para);
        para.dwMask = PFM_SPACEBEFORE | PFM_SPACEAFTER | PFM_LINESPACING | PFM_STARTINDENT | PFM_OFFSET | PFM_RIGHTINDENT;
        para.bLineSpacingRule = 4;
        para.dyLineSpacing = Twips(line);
        const auto* next = &b + 1;
        const bool insideList = b.depth && &b != &document_.blocks.back() && next->depth;
        para.dySpaceAfter = Twips(Scale(insideList ? style_.paragraphGap / 3 : style_.paragraphGap));
        para.dySpaceBefore = heading && b.start ? Twips(Scale(6)) : 0;
        int indent = b.quote || code ? 14 : 0;
        para.dxStartIndent = Twips(Scale(indent + int((std::min)(b.depth, 5u)) * 12));
        para.dxOffset = b.depth ? Twips(Scale(14)) : 0;
        para.dxRightIndent = Twips(Scale(indent));
        SetParaFormat(para);
        CHARFORMAT2W cf;
        ZeroMemory(&cf, sizeof(cf));
        cf.cbSize = sizeof(cf);
        cf.bCharSet = DEFAULT_CHARSET;
        cf.dwMask = CFM_CHARSET | CFM_SIZE | CFM_FACE | CFM_BOLD | CFM_ITALIC | CFM_STRIKEOUT |
                    CFM_LINK | CFM_UNDERLINE | CFM_COLOR | CFM_BACKCOLOR;
        cf.yHeight = Twips(Scale(size));
        cf.dwEffects = CFE_AUTOBACKCOLOR | (heading ? CFE_BOLD : 0);
        cf.crTextColor = ToColor(heading ? style_.headingColor : style_.color);
        wcscpy_s(cf.szFaceName, (code ? style_.codeFont : style_.fontFamily).c_str());
        TxSendMessage(EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf), NULL);
        while (index < document_.runs.size() && document_.runs[index].start < b.end) {
            const auto& run = document_.runs[index++];
            CHARFORMAT2W part = cf;
            if (run.flags & Bold) part.dwEffects |= CFE_BOLD;
            if (run.flags & Italic) part.dwEffects |= CFE_ITALIC;
            if (run.flags & Strike) part.dwEffects |= CFE_STRIKEOUT;
            if (run.flags & Mono) {
                part.dwEffects &= ~CFE_AUTOBACKCOLOR;
                part.crBackColor = ToColor(style_.codeBackground);
                wcscpy_s(part.szFaceName, style_.codeFont.c_str());
            }
            if (!run.link.empty()) {
                part.dwEffects |= CFE_LINK | CFE_UNDERLINE;
                part.crTextColor = ToColor(style_.accent);
            }
            SetSel(run.start, run.end);
            TxSendMessage(EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&part), NULL);
        }
    }
    // 回退只改字形，保留粗斜体、链接等属性。极长混排超过预算后交给原生字体链接。
    FontCoverage body(style_.fontFamily), mono(style_.codeFont);
    size_t pos = 0, blockIndex = 0, runIndex = 0;
    // 单次设置格式可能触发全段重排，长段落按长度收紧预算。
    unsigned remaining = document_.text.size() > 4096 ? 32 : 128;
    while (remaining && pos < document_.text.size()) {
        const size_t start = pos;
        while (blockIndex < document_.blocks.size() && document_.blocks[blockIndex].end <= long(pos))
            ++blockIndex;
        while (runIndex < document_.runs.size() && document_.runs[runIndex].end <= long(pos))
            ++runIndex;
        const bool code = (blockIndex < document_.blocks.size() &&
                           document_.blocks[blockIndex].kind == Kind::Code) ||
            (runIndex < document_.runs.size() && document_.runs[runIndex].start <= long(pos) &&
             (document_.runs[runIndex].flags & Mono));
        FontCoverage& coverage = code ? mono : body;
        const wchar_t* face = FallbackFace(document_.text, pos, coverage);
        if (!face) continue;
        while (pos < document_.text.size()) {
            if (runIndex < document_.runs.size() &&
                (document_.runs[runIndex].start == long(pos) || document_.runs[runIndex].end == long(pos))) break;
            size_t next = pos;
            if (FallbackFace(document_.text, next, coverage) != face) break;
            pos = next;
        }
        CHARFORMAT2W fallback;
        ZeroMemory(&fallback, sizeof(fallback));
        fallback.cbSize = sizeof(fallback);
        fallback.dwMask = CFM_FACE | CFM_CHARSET;
        fallback.bCharSet = DEFAULT_CHARSET;
        wcscpy_s(fallback.szFaceName, face);
        SetSel(static_cast<long>(start), static_cast<long>(pos));
        TxSendMessage(EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&fallback), NULL);
        --remaining;
    }
    SetSel(selection);
    TxSendMessage(EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll), nullptr);
    SetModify(false);
    busy_ = false;
    Invalidate();
}
}
#endif // DUILIB_USE_MARKDOWN
