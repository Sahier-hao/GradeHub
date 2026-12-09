// ============================================================
//  TeacherSession.cpp
// ============================================================

#include "TeacherSession.h"

#include <iostream>

#include "../core/TextUtil.h"
#include "ConsoleUtil.h"

namespace gradehub
{

std::string TeacherSession::roleTitle() const
{
    return "教师";
}

void TeacherSession::printMenu() const
{
    std::cout << "  1. 录入 / 修正成绩\n";
    std::cout << "  2. 刷新排名（总分 / 平均分 / 单科，升降序）\n";
    std::cout << "  3. 班级统计（平均、最高、最低、及格率、五档分布）\n";
    std::cout << "  4. 生成可视化报表（饼图 + 分数段柱状图）\n";
    std::cout << "  5. 趋势与进步榜（个人 / 班级 / 两次考试对比）\n";
    std::cout << "  6. 标记 / 取消缺考\n";
    std::cout << "  0. 退出登录\n";
}

bool TeacherSession::handle(int choice)
{
    switch (choice)
    {
    case 1:
        return handleScoreEntry();
    case 2:
        return handleRanking();
    case 3:
        return handleStatistics();
    case 4:
        return handleReport();
    case 5:
        return handleTrends();
    case 6:
        return handleAbsence();
    default:
        std::cout << "无效选项。\n";
        return true;
    }
}

bool TeacherSession::handleScoreEntry()
{
    std::string classId, examId, subjectId, studentId;
    if (!chooseClass(classId))
        return true;
    if (!chooseExam(examId))
        return true;
    if (!chooseSubject(examId, subjectId))
        return true;

    printRoster(classId, examId, subjectId);
    if (!chooseStudent(classId, studentId))
        return true;

    const ScoreRecord *record = repo_.findScore(studentId, examId, subjectId);
    std::cout << "\n当前记录：";
    if (record == 0)
        std::cout << "未录入\n";
    else if (record->isNormal())
        std::cout << record->getScore() << " 分\n";
    else
        std::cout << "缺考\n";

    int score = 0;
    if (!readInt("新成绩（0-100，输入 -1 取消）: ", score))
        return false;
    if (score == -1)
        return true;

    Result result = grades_.setScore(user_, classId, examId, studentId,
                                     subjectId, score);
    if (!result.success)
    {
        std::cout << "修改失败：" << result.message << "\n";
        return true;
    }

    std::cout << result.message << "\n";
    StudentExamReport report;
    Result query = grades_.queryForStudent(user_, studentId, examId, report);
    if (query.success)
        printStudentReport(report);
    return true;
}

bool TeacherSession::chooseMetric(RankMetric &metric) const
{
    std::cout << "\n排名口径：\n"
              << "  1. 总分\n"
              << "  2. 平均分\n"
              << "  3. 单科\n";
    int choice = 0;
    if (!readIntInRange("请选择口径: ", 1, 3, choice))
        return false;
    metric = choice == 1 ? RankMetric::Total
                         : (choice == 2 ? RankMetric::Average
                                        : RankMetric::Subject);
    return true;
}

bool TeacherSession::chooseOrder(SortOrder &order) const
{
    std::cout << "\n展示顺序：\n"
              << "  1. 降序（高分在前）\n"
              << "  2. 升序（低分在前，名次仍按降序固定）\n";
    int choice = 0;
    if (!readIntInRange("请选择顺序: ", 1, 2, choice))
        return false;
    order = choice == 1 ? SortOrder::Descending : SortOrder::Ascending;
    return true;
}

bool TeacherSession::handleRanking()
{
    std::string classId, examId;
    if (!chooseClass(classId))
        return true;
    if (!chooseExam(examId))
        return true;

    RankMetric metric = RankMetric::Total;
    if (!chooseMetric(metric))
        return true;

    std::string subjectId;
    if (metric == RankMetric::Subject && !chooseSubject(examId, subjectId))
        return true;

    SortOrder order = SortOrder::Descending;
    if (!chooseOrder(order))
        return true;

    RankingResult result;
    Result build = rankings_.build(user_, classId, examId, metric, subjectId,
                                   order, result);
    if (!build.success)
    {
        std::cout << "排名失败：" << build.message << "\n";
        return true;
    }
    printRanking(result);
    return true;
}

bool TeacherSession::handleStatistics()
{
    std::string classId, examId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseExam(examId))
        return true;
    if (!chooseSubject(examId, subjectId))
        return true;

    SubjectStatistics stats;
    Result result = stats_.compute(user_, classId, examId, subjectId, stats);
    if (!result.success)
    {
        std::cout << "统计失败：" << result.message << "\n";
        return true;
    }
    printStatistics(stats);
    return true;
}

bool TeacherSession::handleReport()
{
    std::string classId, examId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseExam(examId))
        return true;
    if (!chooseSubject(examId, subjectId))
        return true;

    SubjectStatistics stats;
    Result computed = stats_.compute(user_, classId, examId, subjectId, stats);
    if (!computed.success)
    {
        std::cout << "统计失败：" << computed.message << "\n";
        return true;
    }
    printStatistics(stats);

    std::string path;
    Result result = reports_.generateDistribution(user_, classId, examId,
                                                  subjectId, path);
    if (!result.success)
    {
        std::cout << "报表生成失败：" << result.message << "\n";
        return true;
    }
    std::cout << "\n" << result.message << "\n"
              << "请用浏览器打开该 HTML 文件查看饼图、柱状图与统计数字。\n";
    return true;
}

bool TeacherSession::handleTrends()
{
    std::string classId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseAnySubject(subjectId))
        return true;

    while (true)
    {
        printHeader("趋势与进步榜");
        std::cout << "班级：" << repo_.findClass(classId)->getName()
                  << "    科目："
                  << repo_.findSubject(subjectId)->getName() << "\n";
        std::cout << "  1. 个人趋势\n";
        std::cout << "  2. 班级趋势\n";
        std::cout << "  3. 进步榜（两次考试对比）\n";
        std::cout << "  4. 生成趋势 HTML\n";
        std::cout << "  0. 返回教师菜单\n";

        int choice = 0;
        if (!readInt("请选择: ", choice))
            return false;
        if (choice == 0)
            return true;

        if (choice == 1)
        {
            std::string studentId;
            if (!chooseStudent(classId, studentId))
                continue;
            StudentTrend trend;
            Result result = trends_.studentTrend(user_, studentId, subjectId,
                                                 trend);
            if (!result.success)
                std::cout << "查询失败：" << result.message << "\n";
            else
                printStudentTrend(trend);
        }
        else if (choice == 2)
        {
            ClassTrend trend;
            Result result = trends_.classTrend(user_, classId, subjectId,
                                               trend);
            if (!result.success)
                std::cout << "查询失败：" << result.message << "\n";
            else
                printClassTrend(trend);
        }
        else if (choice == 3)
        {
            std::string previousExamId, currentExamId;
            if (!chooseExamForSubject(subjectId, "选择前一次考试",
                                      previousExamId))
                continue;
            if (!chooseExamForSubject(subjectId, "选择后一次考试",
                                      currentExamId))
                continue;

            ProgressBoard board;
            Result result = trends_.progressBoard(user_, classId, subjectId,
                                                  previousExamId, currentExamId,
                                                  board);
            if (!result.success)
                std::cout << "进步榜生成失败：" << result.message << "\n";
            else
                printProgressBoard(board);
        }
        else if (choice == 4)
        {
            std::string studentId;
            if (!readLine("学号（直接回车只生成班级趋势）: ", studentId))
                return false;
            studentId = trimText(studentId);
            if (!studentId.empty())
            {
                const Student *student = repo_.findStudent(studentId);
                if (student == 0 || student->getClassId() != classId)
                {
                    std::cout << "该学生不属于所选班级，无法生成趋势报表。\n";
                    continue;
                }
            }

            std::string path;
            Result result = reports_.generateTrend(user_, classId, subjectId,
                                                   studentId, path);
            if (!result.success)
                std::cout << "报表生成失败：" << result.message << "\n";
            else
                std::cout << "\n" << result.message << "\n"
                          << "请用浏览器打开该 HTML 文件查看趋势折线、明细和进步榜。\n";
        }
        else
        {
            std::cout << "无效选项。\n";
        }
    }
}

bool TeacherSession::handleAbsence()
{
    std::string classId, examId, subjectId, studentId;
    if (!chooseClass(classId))
        return true;
    if (!chooseExam(examId))
        return true;
    if (!chooseSubject(examId, subjectId))
        return true;

    printRoster(classId, examId, subjectId);
    if (!chooseStudent(classId, studentId))
        return true;

    const ScoreRecord *record = repo_.findScore(studentId, examId, subjectId);
    std::cout << "\n当前状态：";
    if (record == 0)
        std::cout << "未录入\n";
    else if (record->isNormal())
        std::cout << "正常 " << record->getScore() << " 分\n";
    else
        std::cout << "缺考\n";

    std::cout << "  1. 标记缺考\n"
              << "  2. 取消缺考（回到未录入）\n"
              << "  0. 返回\n";
    int action = 0;
    if (!readIntInRange("请选择操作: ", 0, 2, action))
        return false;
    if (action == 0)
        return true;

    Result result = grades_.setAbsent(user_, classId, examId, studentId,
                                      subjectId, action == 1);
    if (!result.success)
        std::cout << "操作失败：" << result.message << "\n";
    else
        std::cout << result.message << "\n";
    return true;
}

} // namespace gradehub
