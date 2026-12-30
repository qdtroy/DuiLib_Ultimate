#include "Sample.h"
#include "Reader.h"
#include "NoticeWindow.h"
#include <windowsx.h>
#include <math.h>

namespace Sample {
namespace {
using namespace DuiLib;
using namespace Gdiplus;
const UINT openTips = WM_APP + 41;

struct Article {
    LPCWSTR title; ///< 列表和阅读区共用的标题。
    LPCWSTR date; ///< 示例发布日期。
    LPCWSTR summary; ///< 左栏摘要。
    LPCWSTR body; ///< 离线 Markdown 正文。
};

const Article letters[] = {
    {L"周末放映室 · 山湖来信", L"2025-12-20", L"沿着山脊，听见湖畔的第一班列车。",
     L"![湖畔晨光](lake)\n\n"
     L"列车穿过松林时，请留意画面右侧。清晨的第一束光，正从远山背后落到湖面上。\n\n"
     L"## 这一期，听什么？\n\n"
     L"戴上耳机，试着分辨**车轮的节奏**、树梢的风声，还有岸边若隐若现的鸟鸣。\n\n"
     L"> 有些风景，闭上眼睛也能看见。\n\n"
     L"## 放映清单\n\n1. 山口小站 · 06:15\n2. 湖上的雾 · 08:40\n3. 松林归途 · 17:30"},
    {L"播放小技巧", L"2025-12-16", L"三个常用的键盘快捷键",
     L"## 让手留在键盘上\n\n- 按 `空格` 暂停或继续播放。\n- 按 `F` 切换全屏。\n"
     L"- 按 `Esc` 退出全屏。\n\n> 快捷键可以按自己的习惯调整。"},
    {L"冬日听单", L"2025-12-08", L"为一个安静的午后选几首曲子。",
     L"## 从轻柔的旋律开始\n\n窗外的树影落在唱片封面上，适合给自己留一点安静的时间。\n\n"
     L"1. **午后** · 轻钢琴\n2. **林间** · 木吉他\n3. **雪夜** · 弦乐四重奏\n\n---\n\n*祝你有个好周末。*"},
    {L"星空放映 · 多语言", L"2025-12-06", L"简繁中文、英语、日语和韩语。", multilingual}
};

/**
 * @brief 绘制单行文字，使用逻辑像素度量。
 *
 * @param g 当前画布。
 * @param text 显示文字。
 * @param x 起始横坐标。
 * @param y 起始纵坐标。
 * @param size 字号。
 * @param ink 不透明文字颜色。
 * @param bold 是否加粗。
 */
void Label(Graphics& g, LPCWSTR text, int x, int y, int size, ARGB ink, bool bold = false) {
    Gdiplus::Font font(L"Microsoft YaHei UI", REAL(size), bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    SolidBrush brush(ink);
    g.DrawString(text, -1, &font, PointF(REAL(x), REAL(y)), &brush);
}

/**
 * @brief 填充圆角矩形。
 *
 * @param g 当前画布。
 * @param x 左边界。
 * @param y 上边界。
 * @param w 宽度。
 * @param h 高度。
 * @param ink 填充色。
 */
void Card(Graphics& g, int x, int y, int w, int h, ARGB ink) {
    GraphicsPath path;
    path.AddArc(x,y,24,24,180,90);
    path.AddArc(x+w-24,y,24,24,270,90);
    path.AddArc(x+w-24,y+h-24,24,24,0,90);
    path.AddArc(x,y+h-24,24,24,90,90);
    path.CloseFigure();
    SolidBrush brush(ink);
    g.FillPath(&brush,&path);
}

/**
 * @brief 按三次超椭圆的像素覆盖率生成预乘透明边缘，四角共用同一组采样。
 *
 * @param top 顶行左端的 BGRA 像素地址。
 * @param stride 下一行的有符号字节偏移。
 * @param width 窗口宽度。
 * @param height 窗口高度。
 * @param radius 连续曲线的切点距边角的像素数。
 * @param paint 已重新绘制的区域，防止重复预乘。
 */
void RoundCorners(BYTE* top, int stride, int width, int height, int radius, const RECT& paint) {
    const int r = (std::min)(radius,(std::min)(width,height)/2);
    if (r <= 0 || (paint.left >= r && paint.right <= width-r) ||
        (paint.top >= r && paint.bottom <= height-r)) return;
    const double limit = double(r)*r*r;
    for (int y=0; y<r; ++y) {
        for (int x=0; x<r; ++x) {
            const double u = r-x, v = r-y;
            if (u*u*u + v*v*v <= limit) break;
            unsigned coverage = 0;
            for (int iy=0; iy<4; ++iy) {
                const double dy = v - (iy+0.5)/4;
                for (int ix=0; ix<4; ++ix) {
                    const double dx = u - (ix+0.5)/4;
                    if (dx*dx*dx + dy*dy*dy <= limit) ++coverage;
                }
            }
            for (int side=0; side<4; ++side) {
                const int px = side & 1 ? width-1-x : x;
                const int py = side & 2 ? height-1-y : y;
                if (px<paint.left || px>=paint.right || py<paint.top || py>=paint.bottom) continue;
                BYTE* pixel = top + stride*py + 4*px;
                for (int channel=0; channel<3; ++channel)
                    pixel[channel] = BYTE((pixel[channel]*coverage+8)/16);
                pixel[3] = BYTE((255*coverage+8)/16);
            }
        }
    }
}

class Notices : public CVerticalLayoutUI {
public:
    /**
     * @brief 建立只包含一个原生 Markdown 阅读器的双栏示例。
     */
    Notices() : reader_(new DemoReader), dark_(false), selected_(0) {
        RECT inset = {282, 142, 10, 16};
        SetInset(inset);
        reader_->SetSmoothRendering(true);
        reader_->SetImageProvider(Picture);
        // 延后切文和浏览器确认，避免重入 RichEdit 的点击处理。
        reader_->SetLinkHandler([this](const std::wstring& url) {
            if (!GetManager() || QueueProjectLink(GetManager()->GetPaintWindow(), url)) return;
            if (url == L"demo:tips")
                ::PostMessage(GetManager()->GetPaintWindow(), openTips, 0, 0);
        });
        Add(reader_);
    }

    /**
     * @brief 在同一控件上切换两种配色，保持文档与滚动位置。
     *
     * @param dark 是否切换至深色。
     */
    void Theme(bool dark) {
        dark_ = dark;
        MarkdownStyle style;
        style.paddingX = 28;
        style.fontSize = 17;
        style.lineHeight = 28;
        style.headings[1] = 20;
        if (dark) {
            style.color = 0xffd2dded;
            style.headingColor = 0xfff3f7ff;
            style.accent = 0xff79bdff;
            style.quoteBackground = 0xff23364c;
            style.codeBackground = 0xff2c394c;
        }
        const DWORD paper = dark ? 0xff1b2331 : 0xffffffff;
        SetBkColor(paper);
        reader_->SetBkColor(paper);
        reader_->SetMarkdownStyle(style);
        Invalidate();
    }

    /**
     * @brief 将离屏示例翻到下一屏，便于检查图片和代码等后续内容。
     */
    void NextPage() {
        reader_->PageDown();
    }

    /**
     * @brief 载入静态样文，无网络请求和回执。
     *
     * @param index 样文序号。
     * @return 成功加载时为真。
     */
    bool Select(int index) {
        if (index < 0 || index >= int(_countof(letters)) || !reader_->SetMarkdown(letters[index].body))
            return false;
        selected_ = index;
        Invalidate();
        return true;
    }

    /**
     * @brief 根据逻辑坐标切换主题或示例文章。
     *
     * @param x 点击横坐标。
     * @param y 点击纵坐标。
     */
    void Click(int x, int y) {
        if (x >= 675 && x < 787 && y >= 14 && y < 50) Theme(!dark_);
        if (x >= 12 && x < 270 && y >= 119 && (y-119)%86 < 76) Select((y-119)/86);
    }

    /**
     * @brief 在 DuiLib 上传分层窗口位图前处理实际重绘的四角。
     *
     * @param dc 管理器当前使用的离屏设备。
     * @param paint 本轮更新的客户区。
     */
    virtual void DoPostPaint(HDC dc, const RECT& paint) {
        DIBSECTION dib = {};
        if (::GetObject(GetCurrentObject(dc,OBJ_BITMAP),sizeof(dib),&dib) != sizeof(dib) ||
            !dib.dsBm.bmBits || dib.dsBm.bmBitsPixel != 32) return;
        GdiFlush();
        int stride = dib.dsBm.bmWidthBytes;
        BYTE* top = static_cast<BYTE*>(dib.dsBm.bmBits);
        if (dib.dsBmih.biHeight > 0) {
            top += stride*(dib.dsBm.bmHeight-1);
            stride = -stride;
        }
        RoundCorners(top,stride,dib.dsBm.bmWidth,dib.dsBm.bmHeight,
                     GetManager()->GetDPIObj()->Scale(32),paint);
    }

    /**
     * @brief 绘制通知外框、静态列表、标题与日期，正文由子控件绘制。
     *
     * @param dc 当前窗口或离屏画布。
     */
    virtual void PaintBkColor(HDC dc) {
        CVerticalLayoutUI::PaintBkColor(dc);
        Graphics g(dc);
        REAL zoom = GetManager()->GetDPIObj()->GetDPI() / 96.f;
        g.ScaleTransform(zoom, zoom);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        const ARGB text = dark_ ? 0xfff2f6ff : 0xff16283e;
        const ARGB muted = dark_ ? 0xffa4b4ca : 0xff607086;
        const ARGB accent = dark_ ? 0xff85c2ff : 0xff1267bf;
        const ARGB tint = dark_ ? 0xff263b56 : 0xffe4f0ff;
        SolidBrush side(dark_ ? 0xff161e2b : 0xfff5f8fc);
        Pen line(dark_ ? 0xff303c50 : 0xffdfe6ef);
        g.FillRectangle(&side, 0,64,282,556);
        g.DrawLine(&line,0,63,840,63);
        g.DrawLine(&line,281,64,281,620);
        Card(g,20,15,34,34,tint);
        Pen bell(accent,1.7f);
        g.DrawArc(&bell,31,23,12,14,180,180);
        g.DrawLine(&bell,31,30,29,37);
        g.DrawLine(&bell,43,30,45,37);
        g.DrawLine(&bell,29,37,45,37);
        g.DrawArc(&bell,35,38,4,3,0,180);
        Label(g,L"通知中心",64,17,20,text,true);
        Label(g,L"demo示例",164,23,13,muted);
        Card(g,675,14,112,36,tint);
        Label(g,dark_ ? L"切换浅色" : L"切换深色",699,22,14,accent,true);
        Pen cross(muted,1.8f);
        g.DrawLine(&cross,805,26,817,38);
        g.DrawLine(&cross,805,38,817,26);
        Label(g,L"全部通知",20,83,14,muted,true);
        wchar_t total[12];
        swprintf_s(total, L"%02u", static_cast<unsigned>(_countof(letters)));
        Label(g,total,236,83,14,muted);
        for (int i=0; i<int(_countof(letters)); ++i) {
            int y = 119 + i*86;
            if (i == selected_) Card(g,12,y,257,76,tint);
            else {
                SolidBrush dot(0xfff04454);
                g.FillEllipse(&dot,23,y+22,7,7);
            }
            Label(g,letters[i].title,35,y+13,15,i == selected_ ? accent : text,true);
            Label(g,letters[i].date+5,215,y+15,12,muted);
            Label(g,letters[i].summary,35,y+42,12,muted);
        }
        Label(g,letters[selected_].title,306,85,22,text,true);
        Label(g,letters[selected_].date,308,121,13,muted);
    }

private:
    CMarkdownUI* reader_; ///< 随父布局释放的阅读器。
    bool dark_; ///< 当前深浅主题。
    int selected_; ///< 当前展示的本地文章下标。
};

class NoticeWindow : public CWindowWnd {
public:
    /**
     * @brief 在原生窗口创建前清空未绑定的布局指针。
     */
    NoticeWindow() : panel_(NULL) {}

    /**
     * @brief 初始化窗口并将布局交给绘制管理器。
     *
     * @param owner 父窗口。
     * @param dark 初始配色。
     * @param dpi 首选显示比例对应的 DPI。
     * @param work 父窗口所在显示器的可用工作区。
     * @return 阅读器是否初始化成功。
     */
    bool Init(HWND owner, bool dark, int dpi, const RECT& work) {
        const int width = work.right - work.left;
        const int height = work.bottom - work.top;
        // 以同一比例缩放布局、字体、圆角及鼠标坐标，给任务栏和工作区边缘留出空间。
        dpi = (std::min)(dpi, (std::min)((width - 16) * 96 / 840, (height - 16) * 96 / 620));
        if (dpi <= 0) return false;
        const int w = MulDiv(840,dpi,96), h = MulDiv(620,dpi,96);
        if (!Create(owner,_T("通知中心 · 本地示例"),WS_POPUP | WS_CLIPCHILDREN,0,
                    0,0,w,h)) return false;
        manager_.Init(m_hWnd);
        panel_ = new Notices;
        if (!manager_.AttachDialog(panel_)) return false;
        // 窗口已按 DPI 创建，仅初始化布局比例。SetDPI 会重设窗口大小并访问根布局。
        manager_.GetDPIObj()->SetScale(dpi);
        manager_.SetLayered(true);
        if (!manager_.IsLayered() || !manager_.AddPostPaint(panel_)) return false;
        panel_->Theme(dark);
        ::SetWindowPos(m_hWnd, NULL, work.left + (width-w)/2, work.top + (height-h)/2,
                       w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        return panel_->Select(0);
    }

    /**
     * @brief 检查模拟工作区下的真实窗口边界、正文绘制和主题切换。
     *
     * @param work 模拟的工作区。
     * @param expected 期望使用的布局 DPI。
     * @return 窗口未越界且正文区内有文字像素时为真。
     */
    bool CheckScale(const RECT& work, int expected) {
        RECT screen = {}, bounds = {};
        if (!::GetWindowRect(m_hWnd, &screen) || !::GetClientRect(m_hWnd, &bounds) ||
            screen.left < work.left || screen.top < work.top ||
            screen.right > work.right || screen.bottom > work.bottom ||
            int(manager_.GetDPIObj()->GetDPI()) != expected ||
            bounds.right != MulDiv(840,expected,96) || bounds.bottom != MulDiv(620,expected,96))
            return false;
        panel_->SetPos(bounds);
        if (!panel_->Select(3)) return false;
        panel_->Click(720,32);
        panel_->SetPos(bounds);
        Bitmap bitmap(bounds.right,bounds.bottom,PixelFormat24bppRGB);
        Graphics g(&bitmap);
        HDC dc = g.GetHDC();
        if (!dc) return false;
        const bool ok = panel_->Paint(dc,bounds,NULL);
        g.ReleaseHDC(dc);
        if (!ok) return false;
        Color pixel;
        if (bitmap.GetPixel(MulDiv(300,expected,96),MulDiv(74,expected,96),&pixel) != Ok ||
            pixel.GetR() >= 128) return false;
        for (int y=155; y<350; y+=2)
            for (int x=315; x<735; x+=2)
                if (bitmap.GetPixel(MulDiv(x,expected,96),MulDiv(y,expected,96),&pixel) == Ok &&
                    pixel.GetR() > 155) return true;
        return false;
    }

    /**
     * @brief 在隐藏窗口检查主题切换、样文切换与控件绘制。
     *
     * @param dark 打开窗口时使用的主题。
     * @return 两个主题均能生成预览时为真。
     */
    bool Check(bool dark) {
        const CLSID png = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        const RECT bounds = {0,0,840,620};
        panel_->SetPos(bounds);
        if (!panel_->Select(1) || !panel_->Select(2) || !panel_->Select(0)) return false;
        for (int i=0; i<10; ++i) {
            if (i >= 4 && i % 2 == 0) panel_->NextPage();
            if (i == 2 && !panel_->Select(3)) return false;
            if (i) panel_->Click(720,32);
            const bool isDark = (i % 2 == 0) ? dark : !dark;
            panel_->SetPos(bounds);
            Bitmap bitmap(840,620,PixelFormat32bppARGB);
            Graphics g(&bitmap);
            HDC dc = g.GetHDC();
            if (!dc) return false;
            bool ok = panel_->Paint(dc,bounds,NULL);
            g.ReleaseHDC(dc);
            Color sample;
            if (!ok || bitmap.GetPixel(300,74,&sample) != Ok || (sample.GetR()<128) != isDark)
                return false;
            BitmapData data = {};
            Rect box(0,0,840,620);
            if (bitmap.LockBits(&box,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppPARGB,&data) != Ok)
                return false;
            BYTE* top = static_cast<BYTE*>(data.Scan0);
            for (int y=0; y<620; ++y)
                for (int x=0; x<840; ++x) top[y*data.Stride+x*4+3] = 255;
            RoundCorners(top,data.Stride,840,620,32,bounds);
            bool edge = false;
            for (int x=0; x<32; ++x)
                if (top[x*4+3]>0 && top[x*4+3]<255) edge = true;
            const bool corners = !top[3] && !top[839*4+3] &&
                !top[619*data.Stride+3] && !top[619*data.Stride+839*4+3];
            if (bitmap.UnlockBits(&data) != Ok || !edge || !corners) return false;
            if (i == 2 || i == 3) {
                // 超长文章的滑块应出现在右侧留白，且与正文区保持间隔。
                Color thumb;
                if (bitmap.GetPixel(819,164,&thumb) != Ok || thumb.GetR() < 90 || thumb.GetR() > 170)
                    return false;
            }
            wchar_t path[64];
            const wchar_t* theme = isDark ? L"dark" : L"light";
            if (i < 2) swprintf_s(path, L"notice-%s.png", theme);
            else if (i < 4) swprintf_s(path, L"multilingual-%s.png", theme);
            else swprintf_s(path, L"multilingual-%s-%d.png", theme, i/2);
            if (bitmap.Save(path,&png) != Ok) return false;
        }
        return true;
    }

protected:
    /**
     * @brief 返回独立的窗口类名。
     *
     * @return 进程内唯一的类名。
     */
    virtual LPCTSTR GetWindowClassName() const { return _T("DuiMarkdownNotices"); }

    /**
     * @brief 处理本地点击、标题栏拖动和退出，阅读交互由 DuiLib 转发。
     *
     * @param msg 窗口消息。
     * @param wp 消息附加参数。
     * @param lp 消息坐标或数据。
     * @return 窗口消息结果。
     */
    virtual LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
        if (!panel_) return CWindowWnd::HandleMessage(msg,wp,lp);
        if (msg == openProject) { ConfirmProjectLink(GetHWND()); return 0; }
        if (msg == openTips) { panel_->Select(1); return 0; }
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { Close(); return 0; }
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP) {
            int dpi = manager_.GetDPIObj()->GetDPI();
            int x = MulDiv(GET_X_LPARAM(lp),96,dpi);
            int y = MulDiv(GET_Y_LPARAM(lp),96,dpi);
            if (msg == WM_LBUTTONDOWN && y < 63 && x < 675) {
                ::SendMessage(m_hWnd,WM_NCLBUTTONDOWN,HTCAPTION,0);
                return 0;
            }
            if (msg == WM_LBUTTONUP) {
                if (x >= 792 && y < 63) { Close(); return 0; }
                panel_->Click(x,y);
            }
        }
        LRESULT result = 0;
        if (manager_.MessageHandler(msg,wp,lp,result)) return result;
        return CWindowWnd::HandleMessage(msg,wp,lp);
    }

private:
    CPaintManagerUI manager_; ///< 窗口的控件管理器。
    Notices* panel_; ///< 由管理器持有的根布局。
};
}

/**
 * @brief 打开或离屏检查示例，完成后销毁独立窗口。
 *
 * @param owner 父窗口。
 * @param dark 初始深色主题。
 * @param check 是否只执行隐藏检查。
 * @return 打开或检查是否成功。
 */
bool ShowNotices(HWND owner, bool dark, bool check) {
    HDC dc = GetDC(owner);
    int dpi = check ? 96 : GetDeviceCaps(dc,LOGPIXELSX);
    ReleaseDC(owner,dc);
    NoticeWindow window;
    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfo(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST), &info)) return false;
    const RECT reference = {0,0,1024,768};
    bool ok = window.Init(owner, dark, dpi, check ? reference : info.rcWork);
    if (ok && check) {
        ok = window.Check(dark);
        ::SendMessage(window.GetHWND(), WM_CLOSE, 0, 0);
        if (IsWindow(window.GetHWND())) ok = false;
    }
    if (ok && check) {
        // 同时验证 200% 原比例、受限高度以及负坐标显示器受限宽度。
        const RECT work[] = {{0,0,2560,1400}, {0,0,1920,1040}, {-800,0,0,760}};
        const int expected[] = {192,158,89};
        for (int i=0; ok && i<3; ++i) {
            NoticeWindow scaled;
            ok = scaled.Init(owner, false, 192, work[i]) && scaled.CheckScale(work[i],expected[i]);
            if (IsWindow(scaled.GetHWND())) ::DestroyWindow(scaled.GetHWND());
        }
    }
    if (ok && !check) window.ShowModal();
    if (IsWindow(window.GetHWND())) DestroyWindow(window.GetHWND());
    return ok;
}
}
