// ============================================================
//  ReportHtmlUtil.h
//  说明：HTML 报表的公共片段与格式化工具。拆出后 ReportService、
//        ReportCharts、ReportTrendHtml 三个翻译单元都能复用同一套
//        页面头、卡片、颜色和数字格式。
// ============================================================

#ifndef GRADEHUB_SERVICE_REPORTHTMLUTIL_H
#define GRADEHUB_SERVICE_REPORTHTMLUTIL_H

#include <string>

namespace gradehub
{
namespace reporthtml
{

const char *colorAt(int index);

std::string intText(int value);
std::string signedText(int value);
std::string coord(double value);
std::string bandLabel(int index);
std::string percentText(int count, int total);

std::string nowStamp();
std::string nowReadable();
std::string shortExamName(const std::string &name);

std::string pageHead(const std::string &title);
std::string pageFoot();
std::string card(const std::string &label, const std::string &value,
                 const std::string &hint = "");

} // namespace reporthtml
} // namespace gradehub

#endif // GRADEHUB_SERVICE_REPORTHTMLUTIL_H
