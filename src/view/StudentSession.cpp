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
    std::cout << "【学业查询】\n";
    std::cout << "  1. 查看成绩（按课程看各次考核 / 按考试看各科与总分）\n";
    std::cout << "  2. 查看个人成绩趋势\n";
    std::cout << "  3. 查看个人信息\n";
    std::cout << "  4. 查看绩点与班级排名\n";
    std::cout << "【导出与账号】\n";
    std::cout << "  5. 导出个人成绩报表\n";
    std::cout << "  6. 查看个人登录记录\n";
    std::cout << "  7. 修改登录密码\n";
    std::cout << "  0. 退出登录\n";
}

bool StudentSession::handle(int choice)
{
    if (choice == 1)
    {
        std::cout << "\n查看方式：\n"
                  << "  1. 按课程（先选课程，再看该课程各次考核）\n"
                  << "  2. 按考试（一次查看该考试各课程、总分、平均分）\n"
                  << "  0. 返回\n";
        int mode = 0;
        if (!readIntInRange("请选择（0 返回）: ", 0, 2, mode))
            return false;
        if (mode == 0)
        {
            skipNextPause_ = true;
            return true;
        }

        if (mode == 1)
        {
            std::string subjectId;
            if (!chooseAnySubject(subjectId))
                return true;

            StudentCourseReport report;
            Result result = grades_.queryCourseForStudent(
                user_, user_.linkId, subjectId, report);
            if (!result.success)
            {
                std::cout << "查询失败：" << result.message << "\n";
                return true;
            }
            printStudentCourseReport(report);
            return true;
        }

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

    if (choice == 3)
        return handleProfile();
    if (choice == 4)
        return handleAcademic();
    if (choice == 5)
        return handleExport();
    if (choice == 6)
        return handleLoginHistory();
    if (choice == 7)
        return handlePasswordChange();

    std::cout << "无效选项。\n";
    return true;
}

bool StudentSession::handleProfile() const
{
    StudentProfile profile;
    Result result = students_.getStudentProfile(user_, user_.linkId, profile);
    if (!result.success)
    {
        std::cout << "个人信息查询失败：" << result.message << "\n";
        return true;
    }
    printStudentProfile(profile.student, profile.classGroup);
    return true;
}

bool StudentSession::handleAcademic()
{
    std::string examId;
    if (!chooseFinalExam(examId))
        return true;

    AcademicOverview overview;
    Result result = academics_.assessStudent(user_, examId, overview);
    if (!result.success)
    {
        std::cout << "学业数据查询失败：" << result.message << "\n";
        return true;
    }
    printAcademicOverview(overview);
    return true;
}

bool StudentSession::handleExport()
{
    std::cout << "\n导出范围：\n"
              << "  1. 全部成绩\n"
              << "  2. 指定单科成绩\n"
              << "  0. 返回\n";
    int choice = 0;
    if (!readIntInRange("请选择: ", 0, 2, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return true;
    }

    std::string subjectId;
    if (choice == 2 && !chooseAnySubject(subjectId))
        return true;

    std::string path;
    Result result = exports_.exportStudentReport(user_, subjectId, path);
    if (!result.success)
        std::cout << "导出失败：" << result.message << "\n";
    else
        std::cout << result.message << "\n";
    return true;
}

bool StudentSession::handleLoginHistory() const
{
    std::vector<LoginHistoryEntry> entries;
    Result result = loginHistory_.recent(user_, 10, entries);
    if (!result.success)
    {
        std::cout << "登录记录读取失败：" << result.message << "\n";
        return true;
    }
    printLoginHistory(entries);
    return true;
}

} // namespace gradehub
