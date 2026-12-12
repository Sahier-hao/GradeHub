// ============================================================
//  ReportService.cpp
//  说明：报表生成入口与“成绩分布”HTML。图表绘制在 ReportCharts.cpp，
//        趋势 HTML 在 ReportTrendHtml.cpp，公共片段在 ReportHtmlUtil.*。
// ============================================================

#include "ReportService.h"

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
#include "ReportHtmlUtil.h"

#include <sstream>
#include <vector>

namespace gradehub
{

ReportService::ReportService(const Repository &repo,
                             const StatisticsService &stats,
                             const TrendService &trends,
                             const std::string &reportDir, ILogger *logger)
    : repo_(repo), stats_(stats), trends_(trends), reportDir_(reportDir),
      logger_(logger)
{
    if (reportDir_.empty())
        reportDir_ = "reports";
    while (reportDir_.size() > 1 &&
           (reportDir_[reportDir_.size() - 1] == '/' ||
            reportDir_[reportDir_.size() - 1] == '\\'))
        reportDir_.erase(reportDir_.size() - 1);
}

Result ReportService::generateDistribution(const SessionUser &user,
                                           const std::string &classId,
                                           const std::string &examId,
                                           const std::string &subjectId,
                                           std::string &outPath) const
{
    SubjectStatistics stats;
    Result computed = stats_.compute(user, classId, examId, subjectId, stats);
    if (!computed.success)
        return computed;

    std::string error;
    if (!fileio::ensureDirectory(reportDir_, error))
        return Result::fail("无法创建报表目录: " + error);

    std::string base = reportDir_ + "/成绩分布_" +
                       sanitizeFileName(stats.className) + "_" +
                       sanitizeFileName(stats.examName) + "_" +
                       sanitizeFileName(stats.subjectName) + "_" + reporthtml::nowStamp();
    std::string path = base + ".html";
    int suffix = 2;
    while (fileio::pathExists(path))
    {
        path = base + "_" + reporthtml::intText(suffix) + ".html";
        ++suffix;
    }
    if (!fileio::writeFile(path, buildDistributionHtml(stats), error))
        return Result::fail("报表写入失败: " + error);

    outPath = path;
    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), "生成报表",
                        path, "成功", "成绩分布报表");
    }
    return Result::ok("报表已生成: " + path);
}

Result ReportService::generateTrend(const SessionUser &user,
                                    const std::string &classId,
                                    const std::string &subjectId,
                                    const std::string &studentId,
                                    std::string &outPath) const
{
    ClassTrend classTrend;
    Result computed = trends_.classTrend(user, classId, subjectId, classTrend);
    if (!computed.success)
        return computed;

    StudentTrend studentTrend;
    bool hasStudent = !studentId.empty();
    if (hasStudent)
    {
        Result studentResult = trends_.studentTrend(user, studentId, subjectId,
                                                    studentTrend);
        if (!studentResult.success)
            return studentResult;
        if (studentTrend.classId != classId)
            return Result::fail("该学生不属于所选班级，无法生成班级趋势报表");
    }

    ProgressBoard progress;
    bool hasProgress = false;
    const TrendPoint *first = 0;
    const TrendPoint *last = 0;
    for (size_t i = 0; i < classTrend.points.size(); ++i)
    {
        if (!classTrend.points[i].hasClassAverage)
            continue;
        if (first == 0)
            first = &classTrend.points[i];
        last = &classTrend.points[i];
    }
    if (first != 0 && last != 0 && first->examId != last->examId)
    {
        Result progressResult = trends_.progressBoard(
            user, classId, subjectId, first->examId, last->examId, progress);
        hasProgress = progressResult.success;
    }

    std::string error;
    if (!fileio::ensureDirectory(reportDir_, error))
        return Result::fail("无法创建报表目录: " + error);

    std::string base = reportDir_ + "/成绩趋势_" +
                       sanitizeFileName(classTrend.className) + "_" +
                       sanitizeFileName(classTrend.subjectName);
    if (hasStudent)
        base += "_" + sanitizeFileName(studentTrend.studentName);
    base += "_" + reporthtml::nowStamp();
    std::string path = base + ".html";
    int suffix = 2;
    while (fileio::pathExists(path))
    {
        path = base + "_" + reporthtml::intText(suffix) + ".html";
        ++suffix;
    }

    std::string html = buildTrendHtml(classTrend,
                                      hasStudent ? &studentTrend : 0,
                                      hasProgress ? &progress : 0);
    if (!fileio::writeFile(path, html, error))
        return Result::fail("报表写入失败: " + error);

    outPath = path;
    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), "生成报表",
                        path, "成功", "趋势报表");
    }
    return Result::ok("报表已生成: " + path);
}

std::string ReportService::buildDistributionHtml(
    const SubjectStatistics &stats) const
{
    std::ostringstream html;
    html << reporthtml::pageHead("成绩分布报表 · " + stats.className + " · " +
                     stats.subjectName);

    html << "<div class=\"eyebrow\">GRADE DISTRIBUTION</div>\n"
         << "<h1>成绩分布报表</h1>\n"
         << "<p class=\"sub\">" << escapeHtml(stats.className) << " · "
         << escapeHtml(stats.examName) << " · "
         << escapeHtml(stats.subjectName) << "</p>\n"
         << "<p class=\"meta\">生成时间：" << escapeHtml(reporthtml::nowReadable())
         << " ｜ 满分：" << stats.fullMark << " ｜ 及格线："
         << stats.passMark << " 分 ｜ 数据来源：文本数据仓库</p>\n";

    html << "<div class=\"grid\">\n"
         << reporthtml::card("班级人数", reporthtml::intText(stats.classStudentCount), "人")
         << reporthtml::card("实考人数", reporthtml::intText(stats.participantCount), "统计分母")
         << reporthtml::card("平均分", stats.hasScores
                                             ? formatFixed(stats.average, 2)
                                             : "—")
         << reporthtml::card("最高分", stats.hasScores
                                             ? formatFixed(stats.highest, 0)
                                             : "—")
         << reporthtml::card("最低分", stats.hasScores
                                             ? formatFixed(stats.lowest, 0)
                                             : "—")
         << reporthtml::card("及格人数", reporthtml::intText(stats.passCount), "人")
         << reporthtml::card("不及格人数", reporthtml::intText(stats.failCount), "人")
         << reporthtml::card("及格率",
                             stats.hasScores
                                 ? formatFixed(stats.passRate, 1) + "%"
                                 : "—")
         << reporthtml::card("缺考", reporthtml::intText(stats.absentCount), "不计入分母")
         << reporthtml::card("未录入", reporthtml::intText(stats.missingCount), "不计入分母")
         << "</div>\n";

    html << "<div class=\"chart-grid\">\n"
         << "<section class=\"card\"><h2>成绩分布饼图</h2>"
         << pieSvg(stats.distribution) << "</section>\n"
         << "<section class=\"card\"><h2>分数段柱状图</h2>"
         << barSvg(stats.distribution) << "</section>\n"
         << "</div>\n";

    html << "<section class=\"card\"><h2>学生明细</h2>\n"
         << "<table><thead><tr><th>学号</th><th>姓名</th><th>状态</th>"
         << "<th>分数</th><th>判定</th></tr></thead><tbody>\n";

    std::vector<const Student *> students = repo_.studentsOfClass(stats.classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        const ScoreRecord *record = repo_.findScore(student->getId(),
                                                    stats.examId,
                                                    stats.subjectId);
        std::string scoreText = "—";
        std::string verdict = "不参与统计";
        std::string badge;
        if (record == 0)
        {
            badge = "<span class=\"badge missing\">未录入</span>";
        }
        else if (!record->isNormal())
        {
            badge = "<span class=\"badge absent\">缺考</span>";
        }
        else
        {
            scoreText = reporthtml::intText(record->getScore());
            bool pass = record->getScore() >= stats.passMark;
            verdict = pass ? "<span class=\"badge pass\">及格</span>"
                           : "<span class=\"badge fail\">不及格</span>";
            badge = "<span class=\"badge pass\">正常</span>";
        }

        html << "<tr><td>" << escapeHtml(student->getId()) << "</td><td>"
             << escapeHtml(student->getName()) << "</td><td>" << badge
             << "</td><td>" << scoreText << "</td><td>" << verdict
             << "</td></tr>\n";
    }
    html << "</tbody></table></section>\n";

    html << "<div class=\"note\"><strong>统计口径：</strong>及格线为 "
         << stats.passMark << " 分；平均分、最高分、最低分、及格率的分母均为"
         << "实考人数 " << stats.participantCount << " 人。0 分属于正常成绩，"
         << "计入统计；缺考 " << stats.absentCount << " 人、未录入 "
         << stats.missingCount << " 人单独标记，不计入分母。</div>\n";

    if (!stats.absentStudents.empty() || !stats.missingStudents.empty())
    {
        html << "<div class=\"two\" style=\"margin-top:16px\">\n";
        html << "<section class=\"card\"><h2>缺考名单</h2><p class=\"sub\">";
        if (stats.absentStudents.empty())
            html << "无";
        else
            for (size_t i = 0; i < stats.absentStudents.size(); ++i)
                html << (i == 0 ? "" : "、")
                     << escapeHtml(stats.absentStudents[i]);
        html << "</p></section>\n";

        html << "<section class=\"card\"><h2>未录入名单</h2><p class=\"sub\">";
        if (stats.missingStudents.empty())
            html << "无";
        else
            for (size_t i = 0; i < stats.missingStudents.size(); ++i)
                html << (i == 0 ? "" : "、")
                     << escapeHtml(stats.missingStudents[i]);
        html << "</p></section>\n</div>\n";
    }

    html << reporthtml::pageFoot();
    return html.str();
}

} // namespace gradehub
