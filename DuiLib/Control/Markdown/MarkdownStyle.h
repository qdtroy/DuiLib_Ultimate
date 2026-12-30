#pragma once
#include <array>
#include <map>
#include <string>

namespace DuiLib {
// v100 的 /MT 宿主与 DLL 各有独立的堆。含可写字符串的值在使用方构造、复制并释放。
struct MarkdownStyle {
    /**
     * @brief 使用舒展预设初始化全部样式值。
     */
    MarkdownStyle()
        : fontSize(16),
          lineHeight(26),
          paddingX(30),
          paragraphGap(12),
          fontFamily(L"Microsoft YaHei UI"),
          codeFont(L"Consolas"),
          color(0xff324155),
          headingColor(0xff152639),
          accent(0xff1261b9),
          quoteBackground(0xffeef5ff),
          codeBackground(0xfff1f4f8),
          imageMaxHeight(480) {
        const int sizes[] = {26, 19, 18, 17, 16, 16};
        for (size_t i = 0; i < headings.size(); ++i) headings[i] = sizes[i];
    }

    int fontSize; ///< 正文字号，逻辑像素。
    int lineHeight; ///< 正文行高，逻辑像素。
    int paddingX; ///< 左右留白，逻辑像素。
    int paragraphGap; ///< 段后间距，逻辑像素。
    std::array<int, 6> headings; ///< 一级至六级标题字号。
    std::wstring fontFamily; ///< 正文字体名称。
    std::wstring codeFont; ///< 等宽字体名称。
    unsigned color; ///< 正文颜色，使用不透明 ARGB。
    unsigned headingColor; ///< 标题颜色。
    unsigned accent; ///< 链接与引用竖线颜色。
    unsigned quoteBackground; ///< 引用底色。
    unsigned codeBackground; ///< 代码底色。
    int imageMaxHeight; ///< 图片最大逻辑高度，始终等比缩放。

    /**
     * @brief 获取默认舒展排版。
     *
     * @return 独立的样式副本。
     */
    static MarkdownStyle PresetA() { return MarkdownStyle(); }

    /**
     * @brief 获取紧凑排版。
     *
     * @return 独立的样式副本。
     */
    static MarkdownStyle PresetB() {
        MarkdownStyle s;
        s.fontSize = 14;
        s.lineHeight = 22;
        s.paddingX = 20;
        s.paragraphGap = 8;
        const int sizes[] = {22, 17, 16, 15, 14, 14};
        for (size_t i = 0; i < s.headings.size(); ++i) s.headings[i] = sizes[i];
        s.accent = 0xff006f72;
        s.quoteBackground = 0xffeef7f6;
        s.codeBackground = 0xfff2f5f6;
        return s;
    }

    /**
     * @brief 检查样式能否应用。
     *
     * @return 所有数值和字体有效时为真。
     */
    UILIB_API bool IsValid() const;
};

namespace Markdown {
typedef std::map<std::wstring, std::wstring> Attributes;
}
}
