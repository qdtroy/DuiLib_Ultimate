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

// v100 的 /MT DLL 具有独立 CRT 堆，构造、复制与析构必须由同一个模块负责。
struct UILIB_API Document {
    std::wstring text; ///< 使用单个回车分段，与 RichEdit 选区一致。
    std::vector<Block> blocks; ///< 按文档顺序记录的段落。
    std::vector<Run> runs; ///< 仅记录需要额外格式的区间。
};

/**
 * @brief 将 Markdown 转成独立的只读排版模型。
 *
 * @param source UTF-16 原文。
 * @param output 成功时替换的文档。
 * @return 解析是否成功。
 */
UILIB_API bool Parse(const std::wstring& source, Document& output);
} }
