#include "../../UIlib.h"

#if DUILIB_USE_MARKDOWN
#include <windows.h>
#include <algorithm>
#include <cwctype>

namespace DuiLib {
/**
 * @brief 构造默认的舒展样式。
 */
MarkdownStyle::MarkdownStyle()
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
    std::copy(sizes, sizes + headings.size(), headings.begin());
}

/**
 * @brief 获取紧凑排版。
 *
 * @return 独立的样式副本。
 */
MarkdownStyle MarkdownStyle::PresetB() {
    MarkdownStyle s;
    s.fontSize = 14;
    s.lineHeight = 22;
    s.paddingX = 20;
    s.paragraphGap = 8;
    const int sizes[] = {22, 17, 16, 15, 14, 14};
    std::copy(sizes, sizes + s.headings.size(), s.headings.begin());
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
bool MarkdownStyle::IsValid() const {
    const auto validFont = [](const std::wstring& name) {
        return !name.empty() && name.size() < LF_FACESIZE &&
            name.find_first_of(L"\\/:") == std::wstring::npos &&
            std::none_of(name.begin(), name.end(), [](wchar_t c) { return c < 32; });
    };
    if (!validFont(fontFamily) || !validFont(codeFont)) return false;
    for (size_t i = 0; i < headings.size(); ++i)
        if (headings[i] < 10 || headings[i] > 72) return false;
    return fontSize >= 10 && fontSize <= 40 && lineHeight >= fontSize * 1.5 &&
        lineHeight <= 96 && paddingX >= 0 && paddingX <= 96 &&
        paragraphGap >= 0 && paragraphGap <= 80 && imageMaxHeight >= 16 && imageMaxHeight <= 1024;
}

namespace Markdown {
namespace {
/**
 * @brief 将十六进制字符转换为数值。
 *
 * @param ch 输入字符。
 * @return 数值，非法字符返回负一。
 */
int digit(wchar_t ch) {
    if (ch >= L'0' && ch <= L'9') return ch - L'0';
    if (ch >= L'a' && ch <= L'f') return ch - L'a' + 10;
    if (ch >= L'A' && ch <= L'F') return ch - L'A' + 10;
    return -1;
}

/**
 * @brief 读取无符号十进制样式值。
 *
 * @param text 属性文本。
 * @return 数值，格式不符时返回负一。
 */
int number(const std::wstring& text) {
    if (text.empty() || text.size() > 4 || (text.size() > 1 && text[0] == L'0')) return -1;
    int n = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const wchar_t ch = text[i];
        if (ch < L'0' || ch > L'9') return -1;
        n = n * 10 + ch - L'0';
    }
    return n;
}

/**
 * @brief 读取六位颜色。
 *
 * @param text 带井号的 RGB。
 * @param color 成功时写入的不透明颜色。
 * @return 颜色是否合法。
 */
bool rgb(const std::wstring& text, unsigned& color) {
    if (text.size() != 7 || text[0] != L'#') return false;
    unsigned value = 0xff;
    for (size_t i = 1; i < 7; ++i) {
        int d = digit(text[i]);
        if (d < 0) return false;
        value = (value << 4) | d;
    }
    color = value;
    return true;
}

// 仅允许一层对象，值只能是短字符串或无符号十进制整数。
struct Reader {
    /**
     * @brief 从样式表开头读取字段。
     *
     * @param source 生命周期覆盖当前读取过程的样式表。
     */
    explicit Reader(const std::wstring& source) : data(source), pos(0) {}

    const std::wstring& data; ///< 当前样式表，生命周期由调用者维护。
    size_t pos; ///< 下一待处理字符位置。

    /**
     * @brief 跳过空白并尝试消费指定字符。
     *
     * @param ch 目标字符。
     * @return 是否匹配。
     */
    bool take(wchar_t ch) {
        while (pos < data.size() && wcschr(L" \r\t\n", data[pos])) ++pos;
        if (pos == data.size() || data[pos] != ch) return false;
        ++pos;
        return true;
    }

    /**
     * @brief 读取属性名或短字符串。
     *
     * @param out 解析结果。
     * @return 是否以双引号完整结束。
     */
    bool string(std::wstring& out) {
        if (!take(L'"')) return false;
        while (pos < data.size() && out.size() <= 64) {
            wchar_t c = data[pos++];
            if (c == L'"') return true;
            if (c == L'\\') {
                if (pos == data.size()) return false;
                c = data[pos++];
                if (c == L'u') {
                    int v = 0;
                    for (int i = 0; i < 4; ++i) {
                        if (pos == data.size()) return false;
                        int d = digit(data[pos++]);
                        if (d < 0) return false;
                        v = v * 16 + d;
                    }
                    if (v >= 0xd800 && v <= 0xdfff) return false;
                    c = static_cast<wchar_t>(v);
                } else if (!wcschr(L"\"\\/", c)) return false;
            }
            if (c < 32) return false;
            out += c;
        }
        return false;
    }
};
}

/**
 * @brief 读取版本一的扁平样式表。
 *
 * @param json UTF-8 内容。
 * @param fields 仅成功时替换。
 * @return 语法、版本与字段类型是否正确。
 */
bool ReadSheet(const std::string& json, Attributes& fields) {
    if (json.empty() || json.size() > 16384 || json.find('\0') != std::string::npos) return false;
    std::wstring text(json.size(), L' ');
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json.data(),
        static_cast<int>(json.size()), &text[0], static_cast<int>(text.size()));
    if (!count) return false;
    text.resize(count);
    Reader r(text);
    if (text[0] == 0xfeff) ++r.pos;
    if (!r.take(L'{')) return false;
    Attributes result;
    do {
        std::wstring key, value;
        if (!r.string(key) || !r.take(L':')) return false;
        if (key == L"base" || key == L"fontFamily" || key == L"codeFont" ||
            key == L"color" || key == L"accent" || key == L"headingColor" ||
            key == L"quoteBackground" || key == L"codeBackground") {
            if (!r.string(value)) return false;
        } else {
            if (r.take(L'"')) return false;
            while (r.pos < text.size() && text[r.pos] >= L'0' && text[r.pos] <= L'9')
                value += text[r.pos++];
            if (number(value) < 0) return false;
        }
        if (!result.insert(std::make_pair(key, value)).second || result.size() > 24) return false;
    } while (r.take(L','));
    if (!r.take(L'}') || r.take(L',') || r.pos != text.size() || result[L"schema"] != L"1") return false;
    result.erase(L"schema");
    fields.swap(result);
    return true;
}

/**
 * @brief 将有限的样式字段叠加到副本上。
 *
 * @param fields 样式属性。
 * @param target 仅在成功后替换。
 * @return 所有属性合法时为真。
 */
bool Overlay(const Attributes& fields, MarkdownStyle& target) {
    auto s = target;
    for (Attributes::const_iterator it = fields.begin(); it != fields.end(); ++it) {
        const std::wstring& k = it->first;
        const std::wstring& v = it->second;
        if (k == L"base") {
            if (v != L"A" && v != L"B") return false;
        } else if (k == L"fontFamily") s.fontFamily = v;
        else if (k == L"codeFont") s.codeFont = v;
        else if (k == L"fontSize") s.fontSize = number(v);
        else if (k == L"lineHeight") s.lineHeight = number(v);
        else if (k == L"paddingX") s.paddingX = number(v);
        else if (k == L"paragraphGap") s.paragraphGap = number(v);
        else if (k == L"imageMaxHeight") s.imageMaxHeight = number(v);
        else if (k.size() == 2 && k[0] == L'h' && k[1] >= L'1' && k[1] <= L'6')
            s.headings[k[1] - L'1'] = number(v);
        else if (k == L"color") { if (!rgb(v, s.color)) return false; }
        else if (k == L"headingColor") { if (!rgb(v, s.headingColor)) return false; }
        else if (k == L"accent") { if (!rgb(v, s.accent)) return false; }
        else if (k == L"quoteBackground") { if (!rgb(v, s.quoteBackground)) return false; }
        else if (k == L"codeBackground") { if (!rgb(v, s.codeBackground)) return false; }
        else return false;
    }
    target = s;
    return true;
}
}
}
#endif // DUILIB_USE_MARKDOWN
