// ============================================================
//  ConsoleUtil.cpp
// ============================================================

#include "ConsoleUtil.h"

#include <cstdio>
#include <exception>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#include <conio.h>
#include <io.h>
#else
#include <unistd.h>
#endif

#include "../core/TextUtil.h"

namespace gradehub
{

void printRule(char ch, int width)
{
    std::cout << std::string(static_cast<size_t>(width), ch) << "\n";
}

void printHeader(const std::string &title)
{
    std::cout << "\n" << title << "\n";
    printRule('-');
}

bool isInteractiveStdin()
{
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

void pauseIfInteractive(const std::string &prompt)
{
    if (!isInteractiveStdin())
        return;
    std::string ignored;
    readLine(prompt, ignored);
}

bool readLine(const std::string &prompt, std::string &out)
{
    std::cout << prompt;
    std::cout.flush();
    if (!std::getline(std::cin, out))
        return false;
    if (!out.empty() && out[out.size() - 1] == '\r')
        out.erase(out.size() - 1);
    return true;
}

bool readPassword(const std::string &prompt, std::string &out)
{
    if (!isInteractiveStdin())
        return readLine(prompt, out);

#ifdef _WIN32
    std::cout << prompt;
    std::cout.flush();
    out.clear();
    while (true)
    {
        int ch = _getch();
        if (ch == 3) // Ctrl+C
        {
            std::cout << "\n";
            return false;
        }
        if (ch == '\r' || ch == '\n')
        {
            std::cout << "\n";
            return true;
        }
        if (ch == 0 || ch == 224)
        {
            // 方向键/功能键会产生双字节扫描码，丢弃第二字节。
            _getch();
            continue;
        }
        if (ch == '\b' || ch == 127)
        {
            if (!out.empty())
            {
                out.erase(out.size() - 1);
                std::cout << "\b \b";
                std::cout.flush();
            }
            continue;
        }
        if (ch >= 32 && ch <= 126)
        {
            out.push_back(static_cast<char>(ch));
            std::cout << '*';
            std::cout.flush();
        }
    }
#else
    return readLine(prompt, out);
#endif
}

bool readInt(const std::string &prompt, int &out)
{
    while (true)
    {
        std::string line;
        if (!readLine(prompt, line))
            return false;
        line = trimText(line);
        if (line.empty())
        {
            std::cout << "请输入数字。\n";
            continue;
        }
        try
        {
            size_t used = 0;
            int value = std::stoi(line, &used);
            if (used == line.size())
            {
                out = value;
                return true;
            }
        }
        catch (const std::exception &)
        {
            // 落到下面的统一提示。
        }
        std::cout << "请输入数字。\n";
    }
}

bool readIntInRange(const std::string &prompt, int minValue, int maxValue,
                    int &out)
{
    while (true)
    {
        int value = 0;
        if (!readInt(prompt, value))
            return false;
        if (value >= minValue && value <= maxValue)
        {
            out = value;
            return true;
        }
        std::cout << "请输入 " << minValue << " - " << maxValue << " 之间的数字。\n";
    }
}

bool readChoiceOrDefault(const std::string &prompt, int minValue, int maxValue,
                         int defaultValue, int &out)
{
    bool hasDefault = defaultValue >= minValue && defaultValue <= maxValue;
    while (true)
    {
        std::string line;
        if (!readLine(prompt, line))
            return false;
        line = trimText(line);
        if (line.empty())
        {
            if (hasDefault)
            {
                out = defaultValue;
                return true;
            }
            std::cout << "请输入 " << minValue << " - " << maxValue
                      << " 之间的数字。\n";
            continue;
        }
        try
        {
            size_t used = 0;
            int value = std::stoi(line, &used);
            if (used == line.size() && value >= minValue && value <= maxValue)
            {
                out = value;
                return true;
            }
        }
        catch (const std::exception &)
        {
            // 落到统一提示。
        }
        std::cout << "请输入 " << minValue << " - " << maxValue
                  << " 之间的数字。\n";
    }
}

std::string scoreStatusText(bool hasRecord, ScoreStatus status)
{
    if (!hasRecord)
        return "未录入";
    if (status == ScoreStatus::Absent)
        return "缺考";
    return "正常";
}

std::string signedNumber(int value)
{
    std::ostringstream oss;
    if (value > 0)
        oss << "+";
    oss << value;
    return oss.str();
}

std::string metricText(RankMetric metric, double value)
{
    if (metric == RankMetric::Average)
        return formatFixed(value, 2);
    return formatFixed(value, 0);
}

void printDistribution(const Distribution &distribution)
{
    std::cout << "分数段分布（五档，控制台/饼图/柱状图共用同一份计数）：\n";
    for (int i = 4; i >= 0; --i)
    {
        std::string label;
        switch (i)
        {
        case 0:
            label = "0-59";
            break;
        case 1:
            label = "60-69";
            break;
        case 2:
            label = "70-79";
            break;
        case 3:
            label = "80-89";
            break;
        default:
            label = "90-100";
            break;
        }
        std::cout << "  " << padRight(label, 8) << "| ";
        int bars = distribution[i];
        for (int k = 0; k < bars && k < 40; ++k)
            std::cout << '#';
        if (bars > 40)
            std::cout << "...";
        std::cout << " (" << bars << ")\n";
    }
}

void printStudentReport(const StudentExamReport &report)
{
    printHeader("个人成绩");
    std::cout << "学生：" << report.studentName << "（" << report.studentId
              << "）    班级：" << report.className << "\n";
    std::cout << "考试：" << report.examName << "    日期：" << report.examDate
              << "\n\n";

    std::cout << padRight("课程", 16) << padRight("成绩", 10)
              << padRight("状态", 10) << "及格线\n";
    for (size_t i = 0; i < report.subjects.size(); ++i)
    {
        const SubjectScoreView &s = report.subjects[i];
        std::string scoreText;
        std::string statusText;
        std::string passText;
        if (!s.hasRecord)
        {
            scoreText = "—";
            statusText = "未录入";
            passText = "—";
        }
        else if (s.status == ScoreStatus::Absent)
        {
            scoreText = "—";
            statusText = "缺考";
            passText = "—";
        }
        else
        {
            scoreText = formatFixed(s.score, 0);
            statusText = "正常";
            passText = s.score >= s.passMark ? "及格" : "不及格";
        }
        std::cout << padRight(s.subjectName, 16) << padRight(scoreText, 10)
                  << padRight(statusText, 10) << s.passMark;
        if (!passText.empty() && passText != "—")
            std::cout << "（" << passText << "）";
        std::cout << "\n";
    }

    std::cout << "\n已录入课程总分：" << report.total << "    平均分：";
    if (report.normalCount > 0)
        std::cout << formatFixed(report.average, 2);
    else
        std::cout << "—";
    std::cout << "\n";

    if (report.complete)
        std::cout << "状态：该考试所有课程均已正常录入。\n";
    else
        std::cout << "状态：存在缺考或未录入课程，总分/平均分只统计正常成绩；"
                     "缺考 "
                  << report.absentCount << " 科，未录入 " << report.missingCount
                  << " 科。\n";
}

void printStudentCourseReport(const StudentCourseReport &report)
{
    printHeader("课程成绩");
    std::cout << "课程：" << report.subjectName << "    学生：" << report.studentName
              << "（" << report.studentId << "）    班级：" << report.className
              << "\n";
    std::cout << "满分：" << report.fullMark << "    及格线：" << report.passMark
              << "\n\n";

    std::cout << padRight("日期", 13) << padRight("考核", 44)
              << padRight("成绩", 10) << padRight("状态", 10) << "是否及格\n";
    for (size_t i = 0; i < report.exams.size(); ++i)
    {
        const CourseExamScoreView &e = report.exams[i];
        std::string scoreText = "—";
        std::string statusText = "未录入";
        std::string passText = "—";
        if (e.hasRecord && e.status == ScoreStatus::Absent)
        {
            statusText = "缺考";
        }
        else if (e.hasRecord)
        {
            scoreText = formatFixed(e.score, 0);
            statusText = "正常";
            passText = e.score >= report.passMark ? "及格" : "不及格";
        }
        std::cout << padRight(e.examDate, 13) << padRight(e.examName, 44)
                  << padRight(scoreText, 10) << padRight(statusText, 10)
                  << passText << "\n";
    }

    std::cout << "\n正常考核 " << report.normalCount << " 次    平均分：";
    if (report.normalCount > 0)
        std::cout << formatFixed(report.average, 2);
    else
        std::cout << "—";
    if (report.absentCount > 0 || report.missingCount > 0)
    {
        std::cout << "（平均分只统计正常成绩；缺考 " << report.absentCount
                  << " 次，未录入 " << report.missingCount << " 次）";
    }
    std::cout << "\n";
}

void printRanking(const RankingResult &ranking)
{
    printHeader("排名");

    std::string metricName;
    if (ranking.metric == RankMetric::Total)
        metricName = "总分";
    else if (ranking.metric == RankMetric::Average)
        metricName = "平均分";
    else
        metricName = "单科：" + ranking.subjectName;

    std::cout << "班级：" << ranking.className << "    考试："
              << ranking.examName << "\n";
    std::cout << "口径：" << metricName << "    顺序："
              << (ranking.order == SortOrder::Descending ? "降序" : "升序")
              << "（名次按降序规则固定）\n\n";

    std::cout << padRight("名次", 6) << padRight("学号", 12)
              << padRight("姓名", 12) << "成绩\n";
    for (size_t i = 0; i < ranking.rows.size(); ++i)
    {
        const RankRow &row = ranking.rows[i];
        std::cout << padRight(formatFixed(row.rank, 0), 6)
                  << padRight(row.studentId, 12) << padRight(row.studentName, 12)
                  << metricText(ranking.metric, row.metric) << "\n";
    }
    if (ranking.rows.empty())
        std::cout << "（没有可参与排名的学生）\n";

    if (!ranking.excluded.empty())
    {
        std::cout << "\n未参与排名：\n";
        for (size_t i = 0; i < ranking.excluded.size(); ++i)
            std::cout << "  - " << ranking.excluded[i] << "\n";
    }

    std::cout << "\n说明：" << ranking.note << "\n";
}

void printStatistics(const SubjectStatistics &stats)
{
    printHeader("班级统计");
    std::cout << "班级：" << stats.className << "    考试：" << stats.examName
              << "    课程：" << stats.subjectName << "\n";
    std::cout << "班级人数：" << stats.classStudentCount
              << "    实考人数：" << stats.participantCount
              << "    缺考：" << stats.absentCount
              << "    未录入：" << stats.missingCount << "\n\n";

    std::cout << "平均分：" << formatFixed(stats.average, 2)
              << "    最高分：" << formatFixed(stats.highest, 0)
              << "    最低分：" << formatFixed(stats.lowest, 0) << "\n";
    std::cout << "及格人数：" << stats.passCount
              << "    不及格人数：" << stats.failCount
              << "    及格率：" << formatFixed(stats.passRate, 1) << "%\n";
    std::cout << "及格线：" << stats.passMark << " 分（单科及格线）\n\n";

    printDistribution(stats.distribution);

    std::cout << "\n缺考名单：";
    if (stats.absentStudents.empty())
        std::cout << "无";
    else
        for (size_t i = 0; i < stats.absentStudents.size(); ++i)
            std::cout << (i == 0 ? "" : "、") << stats.absentStudents[i];
    std::cout << "\n未录入名单：";
    if (stats.missingStudents.empty())
        std::cout << "无";
    else
        for (size_t i = 0; i < stats.missingStudents.size(); ++i)
            std::cout << (i == 0 ? "" : "、") << stats.missingStudents[i];
    std::cout << "\n";

    std::cout << "\n口径：平均分/最高分/最低分/及格率的分母为实考人数 "
              << stats.participantCount
              << "；0 分是正常成绩，计入统计；缺考与未录入不计入分母，单列。\n";
}

void printStudentTrend(const StudentTrend &trend)
{
    printHeader("个人成绩趋势");
    std::cout << "学生：" << trend.studentName << "（" << trend.studentId
              << "）    班级：" << trend.className
              << "    课程：" << trend.subjectName << "\n\n";

    std::cout << padRight("考试", 38) << padRight("日期", 14)
              << padRight("成绩", 8) << padRight("状态", 10) << "班级平均\n";
    for (size_t i = 0; i < trend.points.size(); ++i)
    {
        const TrendPoint &p = trend.points[i];
        std::string scoreText = "—";
        if (p.hasRecord && p.status == ScoreStatus::Normal)
            scoreText = formatFixed(p.score, 0);
        std::cout << padRight(p.examName, 38) << padRight(p.examDate, 14)
                  << padRight(scoreText, 8)
                  << padRight(scoreStatusText(p.hasRecord, p.status), 10);
        if (p.hasClassAverage)
            std::cout << formatFixed(p.classAverage, 2);
        else
            std::cout << "—";
        std::cout << "\n";
    }
}

void printClassTrend(const ClassTrend &trend)
{
    printHeader("班级成绩趋势");
    std::cout << "班级：" << trend.className << "    课程：" << trend.subjectName
              << "\n\n";

    std::cout << padRight("考试", 38) << padRight("日期", 14)
              << padRight("班级平均", 12) << "实考人数\n";
    for (size_t i = 0; i < trend.points.size(); ++i)
    {
        const TrendPoint &p = trend.points[i];
        std::cout << padRight(p.examName, 38) << padRight(p.examDate, 14)
                  << padRight(p.hasClassAverage ? formatFixed(p.classAverage, 2)
                                                : "—",
                              12)
                  << p.participantCount << "\n";
    }
}

void printProgressBoard(const ProgressBoard &board)
{
    printHeader("进步榜");
    std::cout << "班级：" << board.className << "    课程：" << board.subjectName
              << "\n";
    std::cout << "对比：" << board.previousExamName << " → "
              << board.currentExamName << "\n\n";

    std::cout << padRight("名次", 6) << padRight("学号", 12)
              << padRight("姓名", 12) << padRight("前一次", 10)
              << padRight("后一次", 10) << "差值\n";
    for (size_t i = 0; i < board.rows.size(); ++i)
    {
        const ProgressRow &row = board.rows[i];
        std::cout << padRight(formatFixed(row.rank, 0), 6)
                  << padRight(row.studentId, 12) << padRight(row.studentName, 12)
                  << padRight(formatFixed(row.previousScore, 0), 10)
                  << padRight(formatFixed(row.currentScore, 0), 10)
                  << signedNumber(row.delta) << "\n";
    }
    if (board.rows.empty())
        std::cout << "（没有可比较的学生）\n";

    if (!board.excluded.empty())
    {
        std::cout << "\n未参与进步榜：\n";
        for (size_t i = 0; i < board.excluded.size(); ++i)
            std::cout << "  - " << board.excluded[i] << "\n";
    }

    std::cout << "\n说明：" << board.note << "\n";
}

void printStudentProfile(const Student &student, const ClassGroup &cls)
{
    printHeader("个人信息");
    std::cout << "学号：" << student.getId() << "\n"
              << "姓名：" << student.getName() << "\n"
              << "性别：" << student.getGender() << "\n"
              << "年级：" << student.getGrade() << "\n"
              << "班级：" << cls.getName() << "（" << cls.getId() << "）\n"
              << "联系方式：" << student.getPhone() << "\n"
              << "说明：以上信息由管理员或教师维护，学生端只读。\n";
}

void printStudentList(const std::vector<const Student *> &students,
                      const std::string &title)
{
    printHeader(title);
    std::cout << padRight("序号", 6) << padRight("学号", 14)
              << padRight("姓名", 14) << padRight("性别", 8) << "联系方式\n";
    for (size_t i = 0; i < students.size(); ++i)
    {
        std::cout << padRight(std::to_string(i + 1), 6)
                  << padRight(students[i]->getId(), 14)
                  << padRight(students[i]->getName(), 14)
                  << padRight(students[i]->getGender(), 8)
                  << students[i]->getPhone() << "\n";
    }
    if (students.empty())
        std::cout << "（没有匹配的学生）\n";
}

void printAcademicOverview(const AcademicOverview &overview)
{
    printHeader("个人学业数据");
    std::cout << "学生：" << overview.studentName << "（" << overview.studentId
              << "）    班级：" << overview.className << "\n"
              << "考试：" << overview.examName << "\n\n";

    if (overview.complete)
    {
        std::cout << "绩点：" << formatFixed(overview.gpa, 2)
                  << "    总分排名：" << overview.totalRank << " / "
                  << overview.participantCount
                  << "    平均分排名：" << overview.averageRank << " / "
                  << overview.participantCount << "\n\n";
    }
    else
    {
        std::cout << "绩点：—    排名：—（存在缺考或未录入课程）\n\n";
    }

    std::cout << padRight("课程", 18) << padRight("成绩", 10)
              << padRight("及格线", 10) << "单科排名\n";
    for (size_t i = 0; i < overview.subjects.size(); ++i)
    {
        const SubjectAcademicRow &row = overview.subjects[i];
        std::cout << padRight(row.subjectName, 18)
                  << padRight(formatFixed(row.score, 0), 10)
                  << padRight(formatFixed(row.passMark, 0), 10)
                  << row.rank << "\n";
    }
    std::cout << "\n说明：" << overview.note << "\n";
}

void printAssessmentBoard(const AssessmentBoard &board)
{
    printHeader("学业预警与奖学金建议");
    std::cout << "班级：" << board.className << "    考试：" << board.examName
              << "    可评定人数：" << board.participantCount << "\n\n";
    std::cout << padRight("学号", 14) << padRight("姓名", 14)
              << padRight("绩点", 8) << padRight("挂科", 8)
              << padRight("名次", 8) << padRight("预警", 14)
              << "奖学金建议\n";
    for (size_t i = 0; i < board.rows.size(); ++i)
    {
        const AssessmentRow &row = board.rows[i];
        std::cout << padRight(row.studentId, 14)
                  << padRight(row.studentName, 14)
                  << padRight(formatFixed(row.gpa, 2), 8)
                  << padRight(formatFixed(row.failedCount, 0), 8)
                  << padRight(formatFixed(row.rank, 0), 8)
                  << padRight(warningLevelText(row.warning), 14)
                  << scholarshipLevelText(row.scholarship) << "\n";
    }
    if (board.rows.empty())
        std::cout << "（没有可评定的学生）\n";

    std::cout << "\n奖学金建议名单：";
    bool hasScholarship = false;
    for (size_t i = 0; i < board.rows.size(); ++i)
    {
        if (board.rows[i].scholarship == ScholarshipLevel::None)
            continue;
        std::cout << (hasScholarship ? "；" : "")
                  << board.rows[i].studentName << "（"
                  << scholarshipLevelText(board.rows[i].scholarship) << "）";
        hasScholarship = true;
    }
    if (!hasScholarship)
        std::cout << "无";
    std::cout << "\n";

    if (!board.excluded.empty())
    {
        std::cout << "\n未参与评定：\n";
        for (size_t i = 0; i < board.excluded.size(); ++i)
            std::cout << "  - " << board.excluded[i] << "\n";
    }
    std::cout << "\n评定规则：" << board.note << "\n";
}

void printLoginHistory(const std::vector<LoginHistoryEntry> &entries)
{
    printHeader("个人登录记录");
    if (entries.empty())
    {
        std::cout << "暂无登录记录。\n";
        return;
    }
    std::cout << padRight("登录时间", 24) << padRight("角色", 12)
              << "显示名\n";
    for (size_t i = 0; i < entries.size(); ++i)
        std::cout << padRight(entries[i].time, 24)
                  << padRight(entries[i].role, 12)
                  << entries[i].displayName << "\n";
}

} // namespace gradehub
