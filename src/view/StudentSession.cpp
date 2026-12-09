// ============================================================
//  StudentSession.cpp
// ============================================================

#include "StudentSession.h"

#include <iostream>

#include "ConsoleUtil.h"

namespace gradehub
{

std::string StudentSession::roleTitle() const
{
    return "学生";
}

void StudentSession::printMenu() const
{
    std::cout << "  1. 查看指定考试成绩（各科、总分、平均分）\n";
    std::cout << "  2. 查看个人成绩趋势\n";
    std::cout << "  0. 退出登录\n";
}

bool StudentSession::handle(int choice)
{
    if (choice == 1)
    {
        std::string examId;
        if (!chooseExam(examId))
            return true;

        StudentExamReport report;
        Result result = grades_.queryForStudent(user_, user_.linkId, examId,
                                                report);
        if (!result.success)
        {
            std::cout << "查询失败：" << result.message << "\n";
            return true;
        }
        printStudentReport(report);
        return true;
    }

    if (choice == 2)
    {
        std::string subjectId;
        if (!chooseAnySubject(subjectId))
            return true;

        StudentTrend trend;
        Result result = trends_.studentTrend(user_, user_.linkId, subjectId,
                                             trend);
        if (!result.success)
        {
            std::cout << "查询失败：" << result.message << "\n";
            return true;
        }
        printStudentTrend(trend);
        return true;
    }

    std::cout << "无效选项。\n";
    return true;
}

} // namespace gradehub
