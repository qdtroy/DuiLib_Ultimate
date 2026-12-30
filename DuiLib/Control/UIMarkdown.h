#pragma once
#ifndef UILIB_API
#include "../UIlib.h"
#endif

#if DUILIB_USE_MARKDOWN
#include "Markdown/MarkdownParser.h"
#include "Markdown/MarkdownStyle.h"
#include <functional>
#include <memory>

namespace DuiLib {
class UILIB_API CMarkdownUI : public CRichEditUI {
public:
    /**
     * @brief 为 DuiLib 工厂创建一个可交给控件树管理的阅读器。
     *
     * @return 新创建的控件。
     */
    DECLARE_DUICONTROL(CMarkdownUI)

    typedef std::function<void(const std::wstring&)> LinkHandler;
    typedef std::function<std::shared_ptr<Gdiplus::Image>(const std::wstring&)> ImageProvider;

    /**
     * @brief 创建只读多行控件并启用自动换行。
     */
    CMarkdownUI();

    /**
     * @brief 释放阅读器持有的进程私有字体。
     */
    virtual ~CMarkdownUI();

    /**
     * @brief 加载宿主指定的本地字体并优先用于正文，失败时保持原字体。
     *
     * @param path 受信任的本地字体文件绝对路径。
     * @param family 文件中实际包含的字体家族名。
     * @return 字体注册并应用成功时为真。
     */
    bool SetFontFile(const std::wstring& path, const std::wstring& family);

    /**
     * @brief 撤销文件字体并恢复当前样式表或宿主配置的字体。
     */
    void ClearFontFile();

    /**
     * @brief 返回 XML 类名。
     *
     * @return Markdown 控件名。
     */
    virtual LPCTSTR GetClass() const;

    /**
     * @brief 接受 Markdown 类型查询，并保留父类的 RichEdit 接口。
     *
     * @param name 控件接口名称。
     * @return 匹配的接口指针或空指针。
     */
    virtual LPVOID GetInterface(LPCTSTR name);

    /**
     * @brief 初始化底层文本服务并加载可能预置的文档。
     */
    virtual void DoInit();

    /**
     * @brief 解析并整体替换当前文档。
     *
     * @param source UTF-16 格式的 Markdown 正文。
     * @return 解析成功时为真，失败保留原文。
     */
    bool SetMarkdown(const std::wstring& source);

    /**
     * @brief 在控件所属线程接收已在后台解析的文档，仅执行排版和显示。
     *
     * @param document 已通过解析校验的只读排版模型。区间或标题级别无效时保留原文。
     */
    void SetParsedDocument(Markdown::Document document);

    /**
     * @brief 通过通用文本入口更新 Markdown 排版模型。
     *
     * @param text Markdown 原文，空指针表示清空。
     */
    virtual void SetText(LPCTSTR text);

    /**
     * @brief 读取当前生效的样式。
     *
     * @return 引用在控件销毁前有效。
     */
    const MarkdownStyle& GetMarkdownStyle() const;

    /**
     * @brief 设置优先级最高的完整 C++ 样式。
     *
     * @param style 显式覆盖的样式。
     * @return 样式是否有效。
     */
    bool SetMarkdownStyle(const MarkdownStyle& style);

    /**
     * @brief 撤销 C++ 样式覆盖并重新合成其他样式。
     */
    void ClearMarkdownStyle();

    /**
     * @brief 原子应用独立样式表。
     *
     * @param json UTF-8 样式表，空字符串移除样式表。
     * @return 解析校验成功时为真。
     */
    bool SetStyleSheet(const std::string& json);

    /**
     * @brief 从本地文件读取有限长度的独立样式表。
     *
     * @param path 宿主提供的文件名。
     * @return 文件存在且有效时为真。
     */
    bool LoadStyleSheet(const std::wstring& path);

    /**
     * @brief 接收宿主提供的链接回调。
     *
     * @param handler 仅在同一链接按下并松开后调用。
     */
    void SetLinkHandler(LinkHandler handler);

    /**
     * @brief 安装同步图片查询回调并刷新图片。
     *
     * @param provider 宿主缓存查询，未命中时返回空指针。
     */
    void SetImageProvider(ImageProvider provider);

    /**
     * @brief 在宿主图片缓存更新后重新解析占位并保持选区。
     */
    void RefreshImages();

    /**
     * @brief 切换文字和图片的平滑绘制，不改变排版。
     *
     * @param enabled 是否启用平滑绘制。
     */
    void SetSmoothRendering(bool enabled);

    /**
     * @brief 查询平滑绘制配置。
     *
     * @return 启用时为真。
     */
    bool IsSmoothRendering() const;

    /**
     * @brief 绘制正文，无法使用平滑缓冲时回退到原生绘制。
     *
     * @param dc 目标设备上下文。
     * @param paint 待刷新区域。
     * @param stop 停止绘制的控件。
     * @return 是否继续绘制。
     */
    virtual bool DoPaint(HDC dc, const RECT& paint, CControlUI* stop);

    /**
     * @brief 处理 Markdown 专属属性并转发公共属性。
     *
     * @param name XML 属性名称。
     * @param value XML 属性值。
     */
    virtual void SetAttribute(LPCTSTR name, LPCTSTR value);

    /**
     * @brief 响应布局和 DPI 变化。
     *
     * @param rc 新的客户区坐标。
     * @param invalidate 是否请求重绘。
     */
    virtual void SetPos(RECT rc, bool invalidate = true);

    /**
     * @brief 先画引用、代码块背景与图片，再由文本服务绘制文字。
     *
     * @param dc 当前设备上下文。
     */
    virtual void PaintBkColor(HDC dc);

    /**
     * @brief 处理原生链接通知并避免拖选误触。
     *
     * @param code RichEdit 通知类型。
     * @param payload 通知附加信息。
     */
    virtual void OnTxNotify(DWORD code, void* payload);

private:
    /**
     * @brief 按预设、XML、样式表、显式覆盖合成最终样式。
     *
     * @return 组合是否合法。
     */
    bool ApplyStyle();

    /**
     * @brief 取得当前内容可用区域。
     *
     * @return 扣除边距和滚动条的设备像素矩形。
     */
    RECT ContentRect() const;

    /**
     * @brief 缩放逻辑像素。
     *
     * @param px 逻辑像素。
     * @return 设备像素。
     */
    int Scale(int px) const;

    /**
     * @brief 计算原生文本排版单位。
     *
     * @param px 设备像素。
     * @return 二十分之一磅数。
     */
    int Twips(int px) const;

    /**
     * @brief 按可用宽高等比缩放图片。
     *
     * @param image 宿主图片。
     * @return 目标像素尺寸。
     */
    SIZE Fit(Gdiplus::Image& image) const;

    /**
     * @brief 重新排版并恢复原选区与滚动位置。
     *
     * @param replace 是否同时更新底层文字。
     */
    void LayoutDocument(bool replace);

    HANDLE privateFont_; ///< 由当前控件持有的进程私有字体注册句柄。
    std::wstring privateFamily_; ///< 文件字体优先使用的正文家族名。
    Markdown::Document document_; ///< 当前文档和排版索引。
    Markdown::Attributes xml_; ///< 控件级样式属性。
    Markdown::Attributes pendingMetrics_; ///< 等待另一项配对的字号或行高，不参与当前排版。
    Markdown::Attributes sheet_; ///< 最近一次有效的样式表。
    bool hasOverride_; ///< 当前是否存在完整的宿主样式覆盖。
    MarkdownStyle override_; ///< 宿主显式覆盖，可撤销。
    MarkdownStyle style_; ///< 当前实际生效的样式。
    LinkHandler onLink_; ///< 宿主处理链接点击的回调。
    ImageProvider provider_; ///< 只查询宿主图片缓存的回调。
    typedef std::map<long, std::shared_ptr<Gdiplus::Image>> ImageMap;
    unsigned imageRevision_; ///< 正文或图片提供器变更时递增，丢弃旧查询结果。
    bool queryingImages_; ///< 正在查询图片，禁止回调递归刷新。
    bool smooth_; ///< 是否启用平滑绘制。
    bool busy_; ///< 防止格式更新期间递归重排。
    ImageMap images_; ///< 按段落起始位置持有图片。
    int width_; ///< 上次布局宽度，设备像素。
    int dpi_; ///< 窗口每英寸像素数。
    int dcDpi_; ///< 文本服务设备上下文每英寸像素数。
    long pressed_; ///< 按下链接的起点，负一表示未按下。
    HBITMAP surface_; ///< 当前控件独占的顶向下采样位图，绘制期间暂时移出。
    POINT down_; ///< 按下时的客户区坐标，设备像素。
};
}
#endif // DUILIB_USE_MARKDOWN
