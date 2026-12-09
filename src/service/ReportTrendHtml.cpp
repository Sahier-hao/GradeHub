// ============================================================
//  ReportTrendHtml.cpp
//  说明：趋势与进步榜 HTML。折线由 ReportCharts.cpp 的 lineChartSvg 绘制，
//        本文件只负责卡片、明细表和进步榜排版。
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
    html << reporthtml::pageHead("成绩趋势与进步榜 · " + classTrend.className +
                                 " · " + classTrend.subjectName);

    html << "<div class=\"eyebrow\">TREND &amp; PROGRESS</div>\n"
         << "<h1>成绩趋势与进步榜</h1>\n"
         << "<p class=\"sub\">" << escapeHtml(classTrend.className) << " · "
         << escapeHtml(classTrend.subjectName);
    if (studentTrend != 0)
        html << " · " << escapeHtml(studentTrend->studentName);
    html << "</p>\n<p class=\"meta\">生成时间："
         << escapeHtml(reporthtml::nowReadable()) << " ｜ 科目："
         << escapeHtml(classTrend.subjectName)
         << " ｜ 数据来源：文本数据仓库</p>\n";

    double latestClass = 0.0;
    bool hasClass = false;
    for (size_t i = 0; i < classTrend.points.size(); ++i)
    {
        if (classTrend.points[i].hasClassAverage)
        {
            latestClass = classTrend.points[i].classAverage;
            hasClass = true;
        }
    }

    std::string latestStudent = "—";
    std::string progressText = "—";
    if (studentTrend != 0)
    {
        bool hasFirst = false;
        int firstScore = 0;
        int lastScore = 0;
        for (size_t i = 0; i < studentTrend->points.size(); ++i)
        {
            const TrendPoint &p = studentTrend->points[i];
            if (p.hasRecord && p.status == ScoreStatus::Normal)
            {
                if (!hasFirst)
                {
                    firstScore = p.score;
                    hasFirst = true;
                }
                lastScore = p.score;
                latestStudent = reporthtml::intText(p.score);
            }
            else if (p.hasRecord && p.status == ScoreStatus::Absent)
            {
                latestStudent = "缺考";
            }
            else if (!p.hasRecord)
            {
                latestStudent = "未录入";
            }
        }
        if (hasFirst)
            progressText = reporthtml::signedText(lastScore - firstScore) + " 分";
    }

    html << "<div class=\"grid\">\n"
         << reporthtml::card(
                "考试次数",
                reporthtml::intText(static_cast<int>(classTrend.points.size())),
                "次")
         << reporthtml::card("班级最新平均",
                             hasClass ? formatFixed(latestClass, 2) : "—")
         << reporthtml::card("学生最新成绩", latestStudent)
         << reporthtml::card("首末变化", progressText) << "</div>\n";

    html << "<section class=\"card\" style=\"margin-bottom:16px\">"
         << "<h2>成绩趋势</h2>" << lineChartSvg(classTrend, studentTrend)
         << "</section>\n";

    html << "<section class=\"card\"><h2>趋势明细</h2>\n"
         << "<table><thead><tr><th>考试</th><th>日期</th><th>学生成绩</th>"
         << "<th>状态</th><th>班级平均</th><th>实考人数</th></tr></thead><tbody>\n";

    for (size_t i = 0; i < classTrend.points.size(); ++i)
    {
        const TrendPoint &p = classTrend.points[i];
        std::string studentScore = "—";
        std::string status = "—";
        if (studentTrend != 0)
        {
            for (size_t k = 0; k < studentTrend->points.size(); ++k)
            {
                const TrendPoint &sp = studentTrend->points[k];
                if (sp.examId != p.examId)
                    continue;
                if (!sp.hasRecord)
                {
                    status = "<span class=\"badge missing\">未录入</span>";
                }
                else if (sp.status == ScoreStatus::Absent)
                {
                    status = "<span class=\"badge absent\">缺考</span>";
                }
                else
                {
                    studentScore = reporthtml::intText(sp.score);
                    status = "<span class=\"badge pass\">正常</span>";
                }
                break;
            }
        }

        html << "<tr><td>" << escapeHtml(p.examName) << "</td><td>"
             << escapeHtml(p.examDate) << "</td><td>" << studentScore
             << "</td><td>" << status << "</td><td>"
             << (p.hasClassAverage ? formatFixed(p.classAverage, 2) : "—")
             << "</td><td>" << p.participantCount << "</td></tr>\n";
    }
    html << "</tbody></table></section>\n";

    if (progress != 0)
    {
        html << "<section class=\"card\" style=\"margin-top:16px\"><h2>进步榜："
             << escapeHtml(progress->previousExamName) << " → "
             << escapeHtml(progress->currentExamName) << "</h2>\n"
             << "<p class=\"meta\">同一班级、同一科目；只比较两次考试均有正常成绩的学生。"
             << "</p>\n<table><thead><tr><th>名次</th><th>学号</th><th>姓名</th>"
             << "<th>前一次</th><th>后一次</th><th>差值</th></tr></thead><tbody>\n";
        for (size_t i = 0; i < progress->rows.size(); ++i)
        {
            const ProgressRow &row = progress->rows[i];
            html << "<tr><td>" << row.rank << "</td><td>"
                 << escapeHtml(row.studentId) << "</td><td>"
                 << escapeHtml(row.studentName) << "</td><td>"
                 << row.previousScore << "</td><td>" << row.currentScore
                 << "</td><td>" << reporthtml::signedText(row.delta)
                 << "</td></tr>\n";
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

    html << "<div class=\"note\"><strong>口径说明：</strong>个人趋势与班级趋势均使用"
         << "同一科目、同一及格线的正常成绩；班级平均分的分母为该次考试该科的实考人数。"
         << "进步榜差值 = 后一次成绩 - 前一次成绩，按差值降序，同分同名次。"
         << "缺考与未录入不参与平均值和进步榜，单独标记。</div>\n";

    html << reporthtml::pageFoot();
    return html.str();
}

} // namespace gradehub
