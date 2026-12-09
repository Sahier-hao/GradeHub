// ============================================================
//  ReportHtmlUtil.cpp
//  说明：报表页面骨架、统计卡片、五档颜色与数字格式化。
// ============================================================

#include "ReportHtmlUtil.h"

#include "../core/TextUtil.h"

#include <ctime>
#include <iomanip>
#include <sstream>

namespace gradehub
{
namespace reporthtml
{

namespace
{

const char *kColors[5] = {"#d94f5c", "#e8952e", "#2f6fed", "#1f9d63",
                          "#7556d8"};

} // namespace

const char *colorAt(int index)
{
    if (index < 0 || index > 4)
        return kColors[0];
    return kColors[index];
}

std::string intText(int value)
{
    std::ostringstream oss;
    oss << value;
    return oss.str();
}

std::string signedText(int value)
{
    std::ostringstream oss;
    if (value > 0)
        oss << "+";
    oss << value;
    return oss.str();
}

std::string coord(double value)
{
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << value;
    return oss.str();
}

std::string bandLabel(int index)
{
    static const char *labels[5] = {"0-59", "60-69", "70-79", "80-89",
                                    "90-100"};
    if (index < 0 || index > 4)
        return labels[0];
    return labels[index];
}

std::string percentText(int count, int total)
{
    if (total <= 0)
        return "0.0%";
    return formatFixed(100.0 * count / total, 1) + "%";
}

std::string nowStamp()
{
    std::time_t t = std::time(0);
    std::tm tm;
    std::tm *local = std::localtime(&t);
    if (local != 0)
        tm = *local;
    else
        tm = std::tm();
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &tm);
    return std::string(buffer);
}

std::string nowReadable()
{
    std::time_t t = std::time(0);
    std::tm tm;
    std::tm *local = std::localtime(&t);
    if (local != 0)
        tm = *local;
    else
        tm = std::tm();
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tm);
    return std::string(buffer);
}

std::string shortExamName(const std::string &name)
{
    if (name.find("期中") != std::string::npos)
        return "期中";
    if (name.find("期末") != std::string::npos)
        return "期末";
    return name;
}

std::string pageHead(const std::string &title)
{
    std::ostringstream html;
    html << "<!DOCTYPE html>\n<html lang=\"zh-CN\">\n<head>\n"
         << "<meta charset=\"utf-8\">\n"
         << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
         << "<title>" << escapeHtml(title) << "</title>\n<style>\n"
         << R"CSS(
:root{--ink:#172033;--muted:#5d6b80;--line:#dbe3ee;--bg:#f3f6fb;--card:#fff;--blue:#2f6fed;--green:#1f9d63;--orange:#e8952e;--red:#d94f5c;--purple:#7556d8}
*{box-sizing:border-box}
body{margin:0;background:linear-gradient(180deg,#eef3fb 0,#f7f9fc 300px,#f7f9fc 100%);color:var(--ink);font-family:"Microsoft YaHei","PingFang SC","Noto Sans SC",Arial,sans-serif;line-height:1.6}
.wrap{max-width:1180px;margin:0 auto;padding:34px 24px 60px}
.eyebrow{letter-spacing:.18em;font-size:12px;color:var(--blue);font-weight:700}
h1{font-size:30px;line-height:1.3;margin:8px 0 6px}
h2{font-size:18px;margin:0 0 14px}
.sub{font-size:16px;color:var(--muted);margin:0}
.meta{font-size:13px;color:var(--muted);margin:10px 0 0}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin:22px 0}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:18px 20px;box-shadow:0 6px 20px rgba(31,45,70,.04)}
.metric{font-size:26px;font-weight:700;margin:2px 0 0}
.metric small{font-size:13px;font-weight:400;color:var(--muted)}
.label{font-size:13px;color:var(--muted)}
.chart-grid{display:grid;grid-template-columns:minmax(360px,440px) 1fr;gap:16px;margin:16px 0}
@media(max-width:900px){.chart-grid{grid-template-columns:1fr}}
table{width:100%;border-collapse:collapse;font-size:14px}
th,td{padding:9px 10px;border-bottom:1px solid var(--line);text-align:left;white-space:nowrap}
th{background:#edf3fc;font-weight:700}
tbody tr:hover{background:#f8fbff}
.badge{display:inline-block;padding:1px 8px;border-radius:999px;font-size:12px;font-weight:700}
.badge.pass{background:#e5f7ee;color:#147a4c}
.badge.fail{background:#fdecee;color:#b02a38}
.badge.absent{background:#fff3df;color:#9a5b05}
.badge.missing{background:#eef1f6;color:#5d6b80}
.note{background:#f0f5ff;border-left:4px solid var(--blue);border-radius:0 10px 10px 0;padding:12px 16px;color:#33445e;font-size:14px;margin-top:16px}
.footer{margin-top:26px;color:var(--muted);font-size:12px}
.two{display:grid;grid-template-columns:1fr 1fr;gap:16px}
@media(max-width:900px){.two{grid-template-columns:1fr}}
)CSS"
         << "\n</style>\n</head>\n<body>\n<div class=\"wrap\">\n";
    return html.str();
}

std::string pageFoot()
{
    return "<div class=\"footer\">GradeHub · 学生成绩管理系统 · "
           "本页为离线 HTML，图表由 C++ 程序内嵌 SVG 生成。</div>\n"
           "</div>\n</body>\n</html>\n";
}

std::string card(const std::string &label, const std::string &value,
                 const std::string &hint)
{
    std::ostringstream html;
    html << "<div class=\"card\"><div class=\"label\">" << escapeHtml(label)
         << "</div><div class=\"metric\">" << escapeHtml(value);
    if (!hint.empty())
        html << " <small>" << escapeHtml(hint) << "</small>";
    html << "</div></div>";
    return html.str();
}

} // namespace reporthtml
} // namespace gradehub
