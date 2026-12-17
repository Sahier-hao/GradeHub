// ============================================================
//  TextUtil.h
//  说明：控制台与报表共用的文本工具：去空白、UTF-8 显示宽度、
//        表格对齐、数字格式化、文件名清理和 HTML 转义。
// ============================================================

#ifndef GRADEHUB_CORE_TEXTUTIL_H
#define GRADEHUB_CORE_TEXTUTIL_H

#include <string>
#include <vector>

namespace gradehub
{

std::string trimText(const std::string &text);
std::string toLowerAscii(const std::string &text);

// UTF-8 BOM 便于 Windows 记事本等编辑器正确识别中文文本。
std::string utf8Bom();
bool hasUtf8Bom(const std::string &text);
std::string ensureUtf8Bom(const std::string &text);

// TSV 文本单元格清洗（把制表符与换行替换为空格）与按制表符切分。
std::string sanitizeTsvField(const std::string &text);
std::vector<std::string> splitTsvLine(const std::string &line);

// 本地时间格式化：文件时间戳（YYYYMMDD_HHMMSS）与可读时间（YYYY-MM-DD HH:MM:SS）。
std::string formatNowStamp();
std::string formatNowReadable();

// 按终端显示宽度计算：ASCII 记 1，常见 CJK 字符记 2。
int displayWidth(const std::string &text);

// 右侧补空格，使显示宽度达到 width；已超宽则原样返回。
std::string padRight(const std::string &text, int width);

// 固定小数位格式化，例如 formatFixed(73.0, 1) -> "73.0"。
std::string formatFixed(double value, int precision);

// 把班级/学期/科目名转换为安全的文件名片段（保留中文）。
std::string sanitizeFileName(const std::string &text);

std::string escapeHtml(const std::string &text);

} // namespace gradehub

#endif // GRADEHUB_CORE_TEXTUTIL_H
