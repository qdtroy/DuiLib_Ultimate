#pragma once
#include <string>
#include <vector>

namespace DuiLib { namespace Markdown {
struct Kind {
    enum Value { Body, Heading, Code, Rule, Image };
};
enum Decoration { Bold = 1, Italic = 2, Strike = 4, Mono = 8 };

struct Run {
    long start; ///< UTF-16 起点。
    long end; ///< UTF-16 终点，不含该位置。
    unsigned flags; ///< 行内装饰位。
    std::wstring link; ///< 链接目标，普通文字为空。
};

struct Block {
    long start; ///< 首字符位置。
    long end; ///< 结束位置，不含段落分隔符。
    Kind::Value kind; ///< 段落类型。
    unsigned level; ///< 标题级别，正文为零。
    unsigned depth; ///< 列表嵌套层数。
    bool quote; ///< 是否处于引用中。
    std::wstring image; ///< 仅传递给宿主的图片标识。
};

struct Document;
/**
 * @brief 解析原文，仅在成功后替换输出文档。
 *
 * @param source UTF-16 原文。
 * @param output 由控件库持有存储的解析结果。
 * @return 是否解析成功。
 */
UILIB_API bool Parse(const std::wstring& source, Document& output);

// 保持 doc.text、doc.blocks 和 doc.runs 的读取方式。可变存储始终由解析模块管理。
struct UILIB_API Document {
private:
    std::wstring text_; ///< 正文缓冲区。
    std::vector<Block> blocks_; ///< 段落缓冲区。
    std::vector<Run> runs_; ///< 行内区间缓冲区。

    friend bool Parse(const std::wstring&, Document&);
public:
    /**
     * @brief 创建空文档并绑定只读视图。
     */
    Document();

    /**
     * @brief 复制内容并将只读视图绑定到自身。
     *
     * @param other 待复制的文档。
     */
    Document(const Document& other);

    /**
     * @brief 转移文档缓冲区。
     *
     * @param other 移出后为空的文档。
     */
    Document(Document&& other);

    /**
     * @brief 在库内交换或复制内容，原有视图仍绑定本对象。
     *
     * @param other 待接收的文档。
     * @return 当前文档。
     */
    Document& operator=(Document other);

    /**
     * @brief 在分配文档的模块内释放存储。
     */
    ~Document();

    const std::wstring& text; ///< 以回车分段的只读正文。
    const std::vector<Block>& blocks; ///< 按原文顺序排列的只读段落。
    const std::vector<Run>& runs; ///< 只读行内样式区间。
};
} }
