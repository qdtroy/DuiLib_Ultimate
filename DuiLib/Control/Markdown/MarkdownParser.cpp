#include "../../UIlib.h"

#if DUILIB_USE_MARKDOWN
#include "md4c/md4c.h"
#include <utility>
#include <cwchar>

namespace DuiLib { namespace Markdown {
namespace {
struct List {
    bool ordered; ///< 是否显示序号。
    unsigned next; ///< 下一个条目的编号。
};

struct Inline {
    /**
     * @brief 初始化空白的行内样式。
     */
    Inline() : flags(0) {}

    unsigned flags; ///< 当前嵌套标记。
    std::wstring link; ///< 当前链接。
};

struct ParsedData {
    std::wstring text; ///< 使用单个回车分段，与 RichEdit 选区一致。
    std::vector<Block> blocks; ///< 按文档顺序记录的段落。
    std::vector<Run> runs; ///< 仅记录需要额外格式的区间。
};

struct Builder {
    /**
     * @brief 初始化解析状态，预留一个基础样式层。
     */
    Builder() : spans(1), quotes(0), images(0), active(false), prefix(false) {}

    ParsedData doc; ///< 尚未提交的解析结果。
    std::vector<List> lists; ///< 每层列表的计数器。
    std::vector<Inline> spans; ///< 样式栈始终保留基础层。
    unsigned quotes; ///< 引用深度。
    unsigned images; ///< 嵌套图片说明深度。
    bool active; ///< 当前段落是否可以继续写入。
    bool prefix; ///< 列表标记尚未接收正文。

    /**
     * @brief 取得下一字符的原生索引。
     *
     * @return 以 UTF-16 单元计的位置。
     */
    long offset() const { return static_cast<long>(doc.text.size()); }

    /**
     * @brief 新建段落并继承外层列表与引用状态。
     *
     * @param kind 段落类型。
     * @param level 标题级别。
     */
    void begin(Kind::Value kind, unsigned level = 0) {
        if (!doc.blocks.empty()) doc.text += L'\r';
        Block block = {offset(), offset(), kind, level,
                       static_cast<unsigned>(lists.size()), quotes != 0, std::wstring()};
        doc.blocks.push_back(block);
        active = true;
        prefix = false;
    }

    /**
     * @brief 写入文本并保留行内样式。
     *
     * @param value 需要插入的显示文字。
     */
    void append(const std::wstring& value) {
        if (value.empty()) return;
        if (!active) begin(Kind::Body);
        long first = offset();
        doc.text += value;
        doc.blocks.back().end = offset();
        const auto& style = spans.back();
        if (!images && (style.flags || !style.link.empty())) {
            Run run = {first, offset(), style.flags, style.link};
            doc.runs.push_back(run);
        }
        prefix = false;
    }
};

/**
 * @brief 读取有长度限制的属性。
 *
 * @param attr MD4C 属性。
 * @return 独立拥有的字符串。
 */
std::wstring attribute(const MD_ATTRIBUTE& attr) {
    return attr.size ? std::wstring(attr.text, attr.size) : std::wstring();
}

/**
 * @brief 将块级标记映射为段落或上下文。
 *
 * @param type 标记类型。
 * @param detail 类型附加信息。
 * @param user 解析状态。
 * @return 非零表示超过限制。
 */
int enterBlock(MD_BLOCKTYPE type, void* detail, void* user) {
    auto& b = *static_cast<Builder*>(user);
    switch (type) {
    case MD_BLOCK_QUOTE: ++b.quotes; break;
    case MD_BLOCK_UL:
    case MD_BLOCK_OL: {
        List list = {type == MD_BLOCK_OL, 0};
        if (list.ordered) list.next = static_cast<MD_BLOCK_OL_DETAIL*>(detail)->start;
        b.lists.push_back(list);
        break;
    }
    case MD_BLOCK_LI: {
        b.begin(Kind::Body);
        auto& list = b.lists.back();
        if (list.ordered) {
            wchar_t marker[16];
            swprintf_s(marker, L"%u. ", list.next++);
            b.append(marker);
        } else b.append(L"• ");
        b.prefix = true;
        break;
    }
    case MD_BLOCK_P: if (!b.prefix) b.begin(Kind::Body); break;
    case MD_BLOCK_H: b.begin(Kind::Heading, static_cast<MD_BLOCK_H_DETAIL*>(detail)->level); break;
    case MD_BLOCK_HR: b.begin(Kind::Rule); b.append(L"\u200b"); break;
    case MD_BLOCK_CODE: b.begin(Kind::Code); break;
    default: break;
    }
    return b.lists.size() > 32 || b.doc.blocks.size() > 8192;
}

/**
 * @brief 离开块并回收嵌套状态。
 *
 * @param type 结束标记类型。
 * @param user 解析状态。
 * @return 零表示继续。
 */
int leaveBlock(MD_BLOCKTYPE type, void*, void* user) {
    auto& b = *static_cast<Builder*>(user);
    if (type == MD_BLOCK_QUOTE) --b.quotes;
    if (type == MD_BLOCK_UL || type == MD_BLOCK_OL) b.lists.pop_back();
    if (type == MD_BLOCK_CODE && !b.doc.text.empty() && b.doc.text[b.doc.text.size() - 1] == L'\v') {
        b.doc.text.resize(b.doc.text.size() - 1);
        b.doc.blocks.back().end = b.offset();
    }
    b.active = b.prefix = false;
    return 0;
}

/**
 * @brief 继承行内格式，图片独占一段。
 *
 * @param type 行内类型。
 * @param detail 标记附加信息。
 * @param user 解析状态。
 * @return 非零表示超过嵌套限制。
 */
int enterSpan(MD_SPANTYPE type, void* detail, void* user) {
    auto& b = *static_cast<Builder*>(user);
    if (b.spans.size() > 64) return 1;
    auto current = b.spans.back();
    switch (type) {
    case MD_SPAN_STRONG: current.flags |= Bold; break;
    case MD_SPAN_EM: current.flags |= Italic; break;
    case MD_SPAN_DEL: current.flags |= Strike; break;
    case MD_SPAN_CODE: current.flags |= Mono; break;
    case MD_SPAN_A: {
        auto& href = static_cast<MD_SPAN_A_DETAIL*>(detail)->href;
        if (href.size > 2048) return 1;
        current.link = attribute(href);
        break;
    }
    case MD_SPAN_IMG:
        if (static_cast<MD_SPAN_IMG_DETAIL*>(detail)->src.size > 2048) return 1;
        if (++b.images == 1) {
            if (b.active && b.doc.blocks.back().start == b.offset())
                b.doc.blocks.back().kind = Kind::Image;
            else b.begin(Kind::Image);
            b.doc.blocks.back().image = attribute(static_cast<MD_SPAN_IMG_DETAIL*>(detail)->src);
        }
        break;
    default: break;
    }
    b.spans.push_back(std::move(current));
    return 0;
}

/**
 * @brief 恢复外层格式并补齐空图片说明。
 *
 * @param type 行内类型。
 * @param user 解析状态。
 * @return 零表示继续。
 */
int leaveSpan(MD_SPANTYPE type, void*, void* user) {
    auto& b = *static_cast<Builder*>(user);
    b.spans.pop_back();
    if (type == MD_SPAN_IMG && --b.images == 0) {
        if (b.doc.blocks.back().start == b.offset()) b.append(L"[图片]");
        b.active = false;
    }
    return 0;
}

/**
 * @brief 处理换行、常用实体与普通文本。
 *
 * @param type 文本类型。
 * @param text 借用的文本缓冲区。
 * @param size 字符数。
 * @param user 解析状态。
 * @return 非零表示超限。
 */
int receive(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size, void* user) {
    auto& b = *static_cast<Builder*>(user);
    std::wstring value(text, size);
    if (type == MD_TEXT_BR) value = L"\v";
    if (type == MD_TEXT_SOFTBR) value = L" ";
    if (type == MD_TEXT_NULLCHAR) value = L"\ufffd";
    if (type == MD_TEXT_ENTITY) {
        if (value == L"&amp;") value = L"&";
        else if (value == L"&lt;") value = L"<";
        else if (value == L"&gt;") value = L">";
        else if (value == L"&quot;") value = L"\"";
        else if (value == L"&nbsp;") value = L"\u00a0";
        else if (value == L"&apos;") value = L"'";
    }
    for (size_t i = 0; i < value.size(); ++i) {
        wchar_t& ch = value[i];
        if (ch == L'\n' || ch == L'\r') ch = L'\v';
    }
    b.append(value);
    return b.doc.runs.size() > 32768 || b.doc.blocks.size() > 8192;
}
}

/**
 * @brief 初始化空缓冲区并绑定只读引用。
 */
Document::Document() : text(text_), blocks(blocks_), runs(runs_) {}

/**
 * @brief 在当前模块复制解析结果。
 *
 * @param other 原文档。
 */
Document::Document(const Document& other)
    : text_(other.text_), blocks_(other.blocks_), runs_(other.runs_),
      text(text_), blocks(blocks_), runs(runs_) {}

/**
 * @brief 从另一文档接收全部存储。
 *
 * @param other 移动源。
 */
Document::Document(Document&& other) : text(text_), blocks(blocks_), runs(runs_) {
    text_.swap(other.text_);
    blocks_.swap(other.blocks_);
    runs_.swap(other.runs_);
}

/**
 * @brief 与传入的独立副本交换内容，避免跨模块释放容器。
 *
 * @param other 待接收的文档。
 * @return 当前文档。
 */
Document& Document::operator=(Document other) {
    text_.swap(other.text_);
    blocks_.swap(other.blocks_);
    runs_.swap(other.runs_);
    return *this;
}

/**
 * @brief 在解析模块释放文档容器。
 */
Document::~Document() {}

/**
 * @brief 将 Markdown 转成独立的只读排版模型。
 *
 * @param source UTF-16 原文。
 * @param output 成功时替换的文档。
 * @return 解析是否成功。
 */
bool Parse(const std::wstring& source, Document& output) {
    if (source.size() > 1024 * 1024) return false;
    Builder b;
    MD_PARSER parser = {};
    parser.flags = MD_FLAG_NOHTML | MD_FLAG_STRIKETHROUGH;
    parser.enter_block = enterBlock;
    parser.leave_block = leaveBlock;
    parser.enter_span = enterSpan;
    parser.leave_span = leaveSpan;
    parser.text = receive;
    if (md_parse(source.c_str(), static_cast<MD_SIZE>(source.size()), &parser, &b)) return false;
    // 空图片可在行内回调中单独生成段落，最后一次回调后也需核对总数。
    if (b.doc.blocks.size() > 8192 || b.doc.runs.size() > 32768) return false;
    output.text_.swap(b.doc.text);
    output.blocks_.swap(b.doc.blocks);
    output.runs_.swap(b.doc.runs);
    return true;
}
} }
#endif // DUILIB_USE_MARKDOWN
