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
    std::cout << "  3. 查看个人信息\n";
    std::cout << "  4. 查看绩点与班级排名\n";
    std::cout << "  5. 导出个人成绩报表\n";
    std::cout << "  6. 查看个人登录记录\n";
    std::cout << "  7. 修改登录密码\n";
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
    const Student *student = repo_.findStudent(user_.linkId);
    if (student == 0)
    {
        std::cout << "个人信息不存在。\n";
        return true;
    }
    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
    {
        std::cout << "学生所在班级不存在。\n";
        return true;
    }
    printStudentProfile(*student, *cls);
    return true;
}

bool StudentSession::handleAcademic() const
{
    std::string examId;
    if (!chooseExam(examId))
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

bool StudentSession::handleExport() const
{
    std::cout << "\n导出范围：\n"
              << "  1. 全部成绩\n"
              << "  2. 指定单科成绩\n"
              << "  0. 返回\n";
    int choice = 0;
    if (!readIntInRange("请选择: ", 0, 2, choice))
        return false;
    if (choice == 0)
        return true;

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

bool StudentSession::handlePasswordChange() const
{
    std::string oldPassword, newPassword, confirmed;
    if (!readLine("原密码: ", oldPassword))
        return false;
    if (!readLine("新密码（6-20 个字符）: ", newPassword))
        return false;
    if (!readLine("再次输入新密码: ", confirmed))
        return false;
    if (newPassword != confirmed)
    {
        std::cout << "两次输入的新密码不一致。\n";
        return true;
    }

    Result result = auth_.changePassword(user_, oldPassword, newPassword);
    std::cout << (result.success ? "修改成功：" : "修改失败：")
              << result.message << "\n";
    return true;
}

} // namespace gradehub
