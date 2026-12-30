#pragma once
#include <UIlib.h>
#include <algorithm>

namespace Sample {
/** 示例专用阅读滑轨，交给原生滚动条处理滚轮、拖拽和翻页。 */
class ReaderScrollBar : public DuiLib::CScrollBarUI {
public:
    /**
     * @brief 固定命中宽度并取消上下箭头。
     */
    ReaderScrollBar() : amount_(0), from_(0), target_(0), started_(0) {
        SetFixedWidth(16);
        SetShowButton1(false);
        SetShowButton2(false);
    }

    /**
     * @brief 将滑轨移到阅读器右侧留白，悬停时正文位置不变。
     *
     * @param rc 原生滚动条的纵向可用范围。
     * @param invalidate 是否触发重绘。
     */
    virtual void SetPos(RECT rc, bool invalidate = true) {
        if (m_pManager && m_pOwner) {
            rc.right = m_pOwner->GetPos().right - m_pManager->GetDPIObj()->Scale(3);
            rc.left = rc.right - GetFixedWidth();
        }
        CScrollBarUI::SetPos(rc,invalidate);
    }

    /**
     * @brief 通过独立动画定时器改变滑块宽度，鼠标捕获期间维持展开。
     *
     * @param event 鼠标或定时器事件。
     */
    virtual void DoEvent(DuiLib::TEventUI& event) {
        using namespace DuiLib;
        const UINT animation = 0x4d44;
        if (event.Type == UIEVENT_TIMER && event.wParam == animation) {
            const DWORD elapsed = GetTickCount() - started_;
            const float t = (std::min)(1.f, elapsed / 167.f);
            amount_ = target_ + (from_ - target_) * (1-t) * (1-t);
            if (elapsed >= 167) m_pManager->KillTimer(this,animation);
            Invalidate();
            return;
        }
        CScrollBarUI::DoEvent(event);
        if (event.Type != UIEVENT_MOUSEENTER && event.Type != UIEVENT_MOUSELEAVE &&
            event.Type != UIEVENT_BUTTONDOWN && event.Type != UIEVENT_BUTTONUP &&
            event.Type != UIEVENT_DBLCLICK) return;
        const bool inside = event.Type != UIEVENT_MOUSELEAVE && ::PtInRect(&m_rcItem,event.ptMouse);
        const float target = inside || (m_uThumbState & UISTATE_CAPTURED) ? 1.f : 0.f;
        if (target_ == target) return;
        from_ = amount_;
        target_ = target;
        started_ = GetTickCount();
        m_pManager->KillTimer(this,animation);
        if (!m_pManager->SetTimer(this,animation,15)) amount_ = target;
        Invalidate();
    }

    /**
     * @brief 在固定轨道内按当前主题绘制圆头滑块。
     *
     * @param dc 绘制设备。
     * @param paint 需要更新的区域。
     * @param stop 停止绘制的位置。
     * @return 是否继续绘制。
     */
    virtual bool DoPaint(HDC dc, const RECT& paint, DuiLib::CControlUI* stop) {
        using namespace Gdiplus;
        using namespace DuiLib;
        if (stop == this) return false;
        RECT overlap;
        if (!IntersectRect(&overlap,&m_rcItem,&paint) || IsRectEmpty(&m_rcThumb)) return true;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        const float unit = m_pManager->GetDPIObj()->GetDPI()/96.f;
        const float x = (m_rcItem.left + m_rcItem.right - 1)*0.5f;
        const bool dark = m_pOwner && ((m_pOwner->GetBkColor() >> 16) & 255) < 128;
        const float hot = (std::min)(1.f,2*amount_);
        if (hot > 0)
            Stroke(g,x,m_rcItem,8*unit,Color(BYTE(19*hot),dark ? 255 : 53,dark ? 255 : 79,dark ? 255 : 114));
        Color ink = dark ? Color(255,BYTE(123+44*hot),BYTE(135+47*hot),BYTE(156+50*hot))
                         : Color(255,BYTE(137-54*hot),BYTE(154-47*hot),BYTE(179-41*hot));
        if (m_uThumbState & UISTATE_CAPTURED) ink = Color(dark ? 0xffc2d4ec : 0xff304968);
        Stroke(g,x,m_rcThumb,(3+3*amount_)*unit,ink);
        return true;
    }

private:
    /**
     * @brief 画一条两端为半圆的竖线。
     *
     * @param g 绘制环境。
     * @param x 线条中心横坐标。
     * @param rc 上下边界。
     * @param width 可见宽度。
     * @param ink 当前颜色。
     */
    static void Stroke(Gdiplus::Graphics& g, float x, const RECT& rc, float width, Gdiplus::Color ink) {
        Gdiplus::Pen pen(ink,width);
        pen.SetLineCap(Gdiplus::LineCapRound,Gdiplus::LineCapRound,Gdiplus::DashCapFlat);
        g.DrawLine(&pen,x,rc.top+width/2,x,rc.bottom-width/2);
    }

    float amount_; ///< 当前展开比例。
    float from_; ///< 此轮过渡的初始比例。
    float target_; ///< 目标比例，悬停时为一。
    DWORD started_; ///< 过渡开始的系统毫秒计数。
};

class DemoReader : public DuiLib::CMarkdownUI {
public:
    /**
     * @brief 在控件树接管前安装示例滑轨，随阅读器一起销毁。
     */
    DemoReader() {
        EnableScrollBar(false,false);
        m_pVerticalScrollBar = new ReaderScrollBar;
        m_pVerticalScrollBar->SetOwner(this);
    }
};
}
