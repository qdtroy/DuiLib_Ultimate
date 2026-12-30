#pragma once
#include <array>
#include <map>
#include <string>

namespace DuiLib {
struct MarkdownStyle {
    int fontSize = 16; ///< 正文字号，逻辑像素。
    int lineHeight = 26; ///< 正文行高，逻辑像素。
    int paddingX = 30; ///< 左右留白，逻辑像素。
    int paragraphGap = 12; ///< 段后间距，逻辑像素。
    std::array<int, 6> headings{26, 19, 18, 17, 16, 16}; ///< 一级至六级标题字号。
    std::wstring fontFamily = L"Microsoft YaHei UI"; ///< 正文字体名称。
    std::wstring codeFont = L"Consolas"; ///< 等宽字体名称。
    unsigned color = 0xff324155; ///< 正文颜色，使用不透明 ARGB。
    unsigned headingColor = 0xff152639; ///< 标题颜色。
    unsigned accent = 0xff1261b9; ///< 链接与引用竖线颜色。
    unsigned quoteBackground = 0xffeef5ff; ///< 引用底色。
    unsigned codeBackground = 0xfff1f4f8; ///< 代码底色。
    int imageMaxHeight = 480; ///< 图片最大逻辑高度，始终等比缩放。

    /**
     * @brief 获取默认舒展排版。
     *
     * @return 独立的样式副本。
     */
    static MarkdownStyle PresetA() { return {}; }

    /**
     * @brief 获取紧凑排版。
     *
     * @return 独立的样式副本。
     */
    static MarkdownStyle PresetB();

    /**
     * @brief 检查样式能否应用。
     *
     * @return 所有数值和字体有效时为真。
     */
    bool IsValid() const;
};

namespace Markdown {
using Attributes = std::map<std::wstring, std::wstring>;

/**
 * @brief 将有限的样式字段叠加到副本上。
 *
 * @param fields 样式属性。
 * @param target 仅在成功后替换。
 * @return 所有属性合法时为真。
 */
bool Overlay(const Attributes& fields, MarkdownStyle& target);

/**
 * @brief 读取版本一的扁平样式表。
 *
 * @param json UTF-8 内容。
 * @param fields 仅成功时替换。
 * @return 语法、版本与字段类型是否正确。
 */
bool ReadSheet(const std::string& json, Attributes& fields);
}
}
