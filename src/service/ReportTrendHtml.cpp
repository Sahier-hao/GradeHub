// ============================================================
//  ReportTrendHtml.cpp
//  说明：趋势与进步榜 HTML。趋势按“学期整体”而非单科展示，
//        折线由 ReportCharts.cpp 的 lineChartSvg 绘制。
// ============================================================

#include "ReportService.h"

#include "../core/TextUtil.h"
#include "ReportHtmlUtil.h"

#include <sstream>

namespace gradehub
{

std::string ReportService::buildTrendHtml(const ClassTrend &classTrend,
                                          const StudentTrend *studentTrend,
                                          const ProgressBoard *progress) const
{
    std::ostringstream html;
    html << reporthtml::pageHead("成绩趋势与进步榜 · " + classTrend.className);

    html << "<div class=\"eyebrow\">TREND &amp; PROGRESS</div>\n"
         << "<h1>成绩趋势与进步榜</h1>\n"
         << "<p class=\"sub\">" << escapeHtml(classTrend.className);
    if (studentTrend != 0)
        html << " · " << escapeHtml(studentTrend->studentName);
    html << "</p>\n<p class=\"meta\">生成时间："
         << escapeHtml(reporthtml::nowReadable())
         << " ｜ 口径：按学期整体统计 ｜ 数据来源：文本数据仓库</p>\n";

    double latestClass = 0.0;
    double latestClassGpa = 0.0;
    bool hasClass = false;
    for (size_t i = 0; i < classTrend.points.size(); ++i)
    {
        if (classTrend.points[i].hasAverage)
        {
            latestClass = classTrend.points[i].average;
            latestClassGpa = classTrend.points[i].gpa;
            hasClass = true;
        }
    }

    std::string latestStudent = "—";
    std::string progressText = "—";
    if (studentTrend != 0)
    {
        bool hasFirst = false;
        double firstAverage = 0.0;
        double lastAverage = 0.0;
        for (size_t i = 0; i < studentTrend->points.size(); ++i)
        {
            const TrendPoint &p = studentTrend->points[i];
            if (!p.hasAverage)
                continue;
            if (!hasFirst)
            {
                firstAverage = p.average;
                hasFirst = true;
            }
            lastAverage = p.average;
            latestStudent = formatFixed(p.average, 2);
        }
        if (hasFirst)
            progressText = formatFixed(lastAverage - firstAverage, 2) + " 分";
    }

    html << "<div class=\"grid\">\n"
         << reporthtml::card(
                "学期次数",
                reporthtml::intText(static_cast<int>(classTrend.points.size())),
                "次")
         << reporthtml::card("班级最新平均",
                             hasClass ? formatFixed(latestClass, 2) : "—")
         << reporthtml::card("班级最新平均绩点",
                             hasClass ? formatFixed(latestClassGpa, 2) : "—")
         << reporthtml::card("学生最新平均", latestStudent)
         << reporthtml::card("首末变化", progressText) << "</div>\n";

    html << "<section class=\"card\" style=\"margin-bottom:16px\">"
         << "<h2>学期平均分趋势</h2>" << lineChartSvg(classTrend, studentTrend)
         << "</section>\n";

    html << "<section class=\"card\"><h2>趋势明细</h2>\n"
         << "<table><thead><tr><th>学期</th><th>日期</th><th>课程数</th>"
         << "<th>学生平均分</th><th>学生绩点</th><th>班级平均分</th>"
         << "<th>班级平均绩点</th><th>实考人数</th></tr></thead><tbody>\n";

    for (size_t i = 0; i < classTrend.points.size(); ++i)
    {
        const TrendPoint &p = classTrend.points[i];
        std::string studentAverage = "—";
        std::string studentGpa = "—";
        if (studentTrend != 0)
        {
            for (size_t k = 0; k < studentTrend->points.size(); ++k)
            {
                const TrendPoint &sp = studentTrend->points[k];
                if (sp.examId != p.examId)
                    continue;
                if (sp.hasAverage)
                {
                    studentAverage = formatFixed(sp.average, 2);
                    studentGpa = formatFixed(sp.gpa, 2);
                }
                break;
            }
        }

        html << "<tr><td>" << escapeHtml(p.examName) << "</td><td>"
             << escapeHtml(p.examDate) << "</td><td>" << p.courseCount
             << "</td><td>" << studentAverage << "</td><td>" << studentGpa
             << "</td><td>" << (p.hasAverage ? formatFixed(p.average, 2) : "—")
             << "</td><td>" << (p.hasAverage ? formatFixed(p.gpa, 2) : "—")
             << "</td><td>" << p.participantCount << "</td></tr>\n";
    }
    html << "</tbody></table></section>\n";

    if (progress != 0)
    {
        html << "<section class=\"card\" style=\"margin-top:16px\"><h2>进步榜："
             << escapeHtml(progress->previousExamName) << " → "
             << escapeHtml(progress->currentExamName) << "</h2>\n"
             << "<p class=\"meta\">按学期整体平均分比较；只比较两个学期课程成绩齐全的学生。"
             << "</p>\n<table><thead><tr><th>名次</th><th>学号</th><th>姓名</th>"
             << "<th>前一次平均</th><th>后一次平均</th><th>平均分变化</th>"
             << "<th>前一次绩点</th><th>后一次绩点</th></tr></thead><tbody>\n";
        for (size_t i = 0; i < progress->rows.size(); ++i)
        {
            const ProgressRow &row = progress->rows[i];
            html << "<tr><td>" << row.rank << "</td><td>"
                 << escapeHtml(row.studentId) << "</td><td>"
                 << escapeHtml(row.studentName) << "</td><td>"
                 << formatFixed(row.previousAverage, 2) << "</td><td>"
                 << formatFixed(row.currentAverage, 2) << "</td><td>"
                 << (row.delta >= 0.0 ? "+" : "") << formatFixed(row.delta, 2)
                 << "</td><td>"
                 << formatFixed(row.previousGpa, 2) << "</td><td>"
                 << formatFixed(row.currentGpa, 2) << "</td></tr>\n";
        }
        html << "</tbody></table></section>\n";

        if (!progress->excluded.empty())
        {
            html << "<div class=\"note\"><strong>未参与进步榜：</strong>";
            for (size_t i = 0; i < progress->excluded.size(); ++i)
                html << (i == 0 ? "" : "；")
                     << escapeHtml(progress->excluded[i]);
            html << "</div>\n";
        }
    }

    html << "<div class=\"note\"><strong>口径说明：</strong>个人趋势与班级趋势均按"
         << "学期整体计算：平均分为该学期全部正常成绩的算术平均，绩点为正常成绩"
         << "按学分加权（Σ学分×绩点 / Σ学分）；班级平均按班级全部正常成绩记录统计。"
         << "进步榜比较学生在两个学期的学期平均分，要求两学期所有课程均有正常成绩。"
         << "缺考与未录入不计入平均分和绩点，单独标记。</div>\n";

    html << reporthtml::pageFoot();
    return html.str();
}

} // namespace gradehub
