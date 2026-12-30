#include <algorithm>
#include <fstream>
#include <utility>
#include "UIMarkdown.h"
#include <richole.h>
#include <textserv.h>

namespace DuiLib {
/**
 * @brief 实现工厂创建函数，交由宿主按需注册。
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
    : hasOverride_(false), width_(0), dpi_(96), dcDpi_(96),
      smooth_(false), busy_(false), pressed_(-1), down_() {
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
 * @brief 返回控件运行时类名。
 *
 * @return Markdown 控件名。
 */
LPCTSTR CMarkdownUI::GetClass() const {
    return L"MarkdownUI";
}

/**
 * @brief 提供 Markdown 类型查询，并兼容 RichEdit 的既有接口。
 *
 * @param name 需要查询的接口名称。
 * @return 接口指针，未知名称返回空指针。
 */
LPVOID CMarkdownUI::GetInterface(LPCTSTR name) {
    if (!name) return NULL;
    if (_tcscmp(name, _T("Markdown")) == 0) return static_cast<CMarkdownUI*>(this);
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
    // v100 不会为 Document 隐式生成移动赋值，逐项交换以避免复制正文。
    document_.text.swap(document.text);
    document_.blocks.swap(document.blocks);
    document_.runs.swap(document.runs);
    pressed_ = -1;
    RefreshImages();
    if (m_pTwh) { SetSel(0, 0); HomeUp(); }
}

/**
 * @brief 通过通用文本入口更新 Markdown 排版模型。
 *
 * @param text Markdown 原文，空指针表示清空。
 */
void CMarkdownUI::SetText(LPCTSTR text) {
    SetMarkdown(text ? text : L"");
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
    provider_ = std::move(provider);
    RefreshImages();
}

/**
 * @brief 在宿主图片缓存更新后重新解析占位并保持选区。
 */
void CMarkdownUI::RefreshImages() {
    images_.clear();
    for (size_t i = 0; i < document_.blocks.size(); ++i) {
        const Markdown::Block& block = document_.blocks[i];
        if (block.kind != Markdown::Kind::Image || !provider_ || block.image.empty()) continue;
        auto image = provider_(block.image);
        if (image && image->GetWidth() && image->GetHeight()) images_[block.start] = std::move(image);
    }
    LayoutDocument(true);
}

/**
 * @brief 处理 Markdown 专属属性并转发公共属性。
 *
 * @param name XML 属性名称。
 * @param value XML 属性值。
 */
void CMarkdownUI::SetAttribute(LPCTSTR name, LPCTSTR value) {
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
    CRichEditUI::SetAttribute(name, value);
}

/**
 * @brief 更改平滑绘制配置，仅使当前画面失效。
 *
 * @param enabled 是否启用平滑绘制。
 */
void CMarkdownUI::SetSmoothRendering(bool enabled) {
    if (smooth_ == enabled) return;
    smooth_ = enabled;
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
 * @param width 输出宽度，单位为像素。
 * @param height 输出高度，单位为像素。
 */
static void ReduceSamples(DWORD* pixels, int width, int height) {
    const int stride = 2 * width;
    for (int y = 0; y < height; ++y) {
        auto dest = pixels + stride * y;
        auto a = pixels + 2 * stride * y;
        auto b = a + stride;
        for (int x = 0; x < width; ++x, a += 2, b += 2) {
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
    BYTE* pixels = nullptr;
    HBITMAP bitmap = CRenderEngine::CreateARGB32Bitmap(dc, w * 2, -h * 2, &pixels);
    HGDIOBJ old = mem && bitmap ? SelectObject(mem, bitmap) : NULL;
    bool ok = false;
    if (old) {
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
                ReduceSamples(reinterpret_cast<DWORD*>(pixels), w, h);
                ok = BitBlt(dc, x, y, w, h, mem, 0, 0, SRCCOPY) != FALSE;
            }
        }
        SelectObject(mem, old);
    }
    services->Release();
    if (bitmap) DeleteObject(bitmap);
    if (mem) DeleteDC(mem);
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
    if (m_pTwh && !busy_ && (width_ != area.right - area.left ||
                            dpi_ != m_pManager->GetDPIObj()->GetDPI()))
        LayoutDocument(false);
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
        CRichEditUI::SetText(text.c_str());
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
        CHARFORMAT2 cf;
        ZeroMemory(&cf, sizeof(cf));
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_SIZE | CFM_FACE | CFM_BOLD | CFM_ITALIC | CFM_STRIKEOUT |
                    CFM_LINK | CFM_UNDERLINE | CFM_COLOR | CFM_BACKCOLOR;
        cf.yHeight = Twips(Scale(size));
        cf.dwEffects = CFE_AUTOBACKCOLOR | (heading ? CFE_BOLD : 0);
        cf.crTextColor = ToColor(heading ? style_.headingColor : style_.color);
        wcscpy_s(cf.szFaceName, (code ? style_.codeFont : style_.fontFamily).c_str());
        SetSelectionCharFormat(cf);
        while (index < document_.runs.size() && document_.runs[index].start < b.end) {
            const auto& run = document_.runs[index++];
            CHARFORMAT2 part = cf;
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
            SetSelectionCharFormat(part);
        }
    }
    SetSel(selection);
    TxSendMessage(EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll), nullptr);
    SetModify(false);
    busy_ = false;
    Invalidate();
}
}
