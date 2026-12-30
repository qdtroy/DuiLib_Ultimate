#pragma once
#include "MarkdownStyle.h"

namespace DuiLib { namespace Markdown {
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
