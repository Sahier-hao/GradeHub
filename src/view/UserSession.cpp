// ============================================================
//  UserSession.cpp
//  说明：会话公共流程与“选择班级/考试/科目/学生”的交互。
// ============================================================

#include "UserSession.h"

#include <iostream>

#include "../core/TextUtil.h"
#include "ConsoleUtil.h"

namespace gradehub
{

void UserSession::run()
{
    while (true)
    {
        printSessionHeader();
        printMenu();
        int choice = 0;
        if (!readInt("请选择: ", choice))
        {
            std::cout << "\n输入结束，退出登录。\n";
            return;
        }
        if (choice == 0)
        {
            std::cout << "已退出登录。\n";
            return;
        }
        if (!handle(choice))
            return;
    }
}

void UserSession::printSessionHeader() const
{
    printRule();
    std::cout << "[" << roleTitle() << "] " << user_.displayName;
    if (!user_.linkId.empty())
        std::cout << "（" << user_.linkId << "）";
    else
        std::cout << "（账号 " << user_.username << "）";
    if (user_.isStudent())
    {
        const Student *student = repo_.findStudent(user_.linkId);
        if (student != 0)
        {
            const ClassGroup *cls = repo_.findClass(student->getClassId());
            if (cls != 0)
                std::cout << "    班级：" << cls->getName();
        }
    }
    else if (user_.isTeacher())
    {
        const Teacher *teacher = repo_.findTeacher(user_.linkId);
        if (teacher != 0)
        {
            std::cout << "    任教班级：";
            for (size_t i = 0; i < teacher->getClassIds().size(); ++i)
            {
                const ClassGroup *cls = repo_.findClass(teacher->getClassIds()[i]);
                if (i > 0)
                    std::cout << "、";
                std::cout << (cls != 0 ? cls->getName() : teacher->getClassIds()[i]);
            }
        }
    }
    std::cout << "\n";
}

bool UserSession::handlePasswordChange() const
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

bool UserSession::chooseClass(std::string &classId) const
{
    std::vector<const ClassGroup *> visible;
    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
    {
        const ClassGroup &cls = repo_.data().classes[i];
        if (user_.isAdmin())
        {
            visible.push_back(&cls);
            continue;
        }
        const Teacher *teacher = repo_.findTeacher(user_.linkId);
        if (teacher != 0 && teacher->teaches(cls.getId()))
            visible.push_back(&cls);
    }

    if (visible.empty())
    {
        std::cout << "当前账号没有可操作的班级。\n";
        return false;
    }

    std::cout << "\n可选班级：\n";
    for (size_t i = 0; i < visible.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << visible[i]->getName() << "（"
                  << visible[i]->getId() << "）\n";

    int choice = 0;
    if (!readIntInRange("请选择班级: ", 1,
                        static_cast<int>(visible.size()), choice))
        return false;
    classId = visible[static_cast<size_t>(choice - 1)]->getId();
    return true;
}

bool UserSession::chooseExam(std::string &examId) const
{
    std::vector<Exam> exams = trends_.sortedExams();
    if (exams.empty())
    {
        std::cout << "暂无考试记录。\n";
        return false;
    }

    std::cout << "\n可选考试：\n";
    for (size_t i = 0; i < exams.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << exams[i].getName() << "（"
                  << exams[i].getDate() << "）\n";

    int choice = 0;
    if (!readIntInRange("请选择考试: ", 1, static_cast<int>(exams.size()),
                        choice))
        return false;
    examId = exams[static_cast<size_t>(choice - 1)].getId();
    return true;
}

bool UserSession::chooseSubject(const std::string &examId,
                                std::string &subjectId) const
{
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
    {
        std::cout << "考试不存在。\n";
        return false;
    }

    std::vector<const Subject *> subjects;
    for (size_t i = 0; i < exam->getSubjectIds().size(); ++i)
    {
        const Subject *subject = repo_.findSubject(exam->getSubjectIds()[i]);
        if (subject != 0)
            subjects.push_back(subject);
    }
    if (subjects.empty())
    {
        std::cout << "该考试没有配置科目。\n";
        return false;
    }

    std::cout << "\n可选科目：\n";
    for (size_t i = 0; i < subjects.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << subjects[i]->getName() << "（及格线 "
                  << subjects[i]->getPassMark() << "）\n";

    int choice = 0;
    if (!readIntInRange("请选择科目: ", 1, static_cast<int>(subjects.size()),
                        choice))
        return false;
    subjectId = subjects[static_cast<size_t>(choice - 1)]->getId();
    return true;
}

bool UserSession::chooseAnySubject(std::string &subjectId) const
{
    if (repo_.data().subjects.empty())
    {
        std::cout << "暂无科目。\n";
        return false;
    }

    std::cout << "\n可选科目：\n";
    for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
        std::cout << "  " << (i + 1) << ". "
                  << repo_.data().subjects[i].getName() << "（及格线 "
                  << repo_.data().subjects[i].getPassMark() << "）\n";

    int choice = 0;
    if (!readIntInRange("请选择科目: ", 1,
                        static_cast<int>(repo_.data().subjects.size()), choice))
        return false;
    subjectId = repo_.data().subjects[static_cast<size_t>(choice - 1)].getId();
    return true;
}

bool UserSession::chooseExamForSubject(const std::string &subjectId,
                                       const std::string &prompt,
                                       std::string &examId) const
{
    std::vector<Exam> exams = trends_.sortedExams();
    std::vector<Exam> filtered;
    for (size_t i = 0; i < exams.size(); ++i)
        if (exams[i].includesSubject(subjectId))
            filtered.push_back(exams[i]);

    if (filtered.empty())
    {
        std::cout << "该科目没有可用考试。\n";
        return false;
    }

    std::cout << "\n" << prompt << "：\n";
    for (size_t i = 0; i < filtered.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << filtered[i].getName() << "（"
                  << filtered[i].getDate() << "）\n";

    int choice = 0;
    if (!readIntInRange("请选择考试: ", 1, static_cast<int>(filtered.size()),
                        choice))
        return false;
    examId = filtered[static_cast<size_t>(choice - 1)].getId();
    return true;
}

bool UserSession::chooseStudent(const std::string &classId,
                                std::string &studentId) const
{
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    if (students.empty())
    {
        std::cout << "该班暂无学生。\n";
        return false;
    }

    std::cout << "\n班级学生：\n";
    for (size_t i = 0; i < students.size(); ++i)
        std::cout << "  " << students[i]->getId() << "  " << students[i]->getName()
                  << "\n";

    while (true)
    {
        std::string input;
        if (!readLine("请输入学号（0 取消）: ", input))
            return false;
        input = trimText(input);
        if (input == "0")
            return false;
        for (size_t i = 0; i < students.size(); ++i)
        {
            if (students[i]->getId() == input)
            {
                studentId = input;
                return true;
            }
        }
        std::cout << "该学号不在所选班级，请重新输入。\n";
    }
}

void UserSession::printRoster(const std::string &classId,
                              const std::string &examId,
                              const std::string &subjectId) const
{
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    int passMark = subject != 0 ? subject->getPassMark() : 60;

    std::cout << "\n当前名单（" << (subject != 0 ? subject->getName() : subjectId)
              << "，及格线 " << passMark << "）：\n";
    std::cout << padRight("学号", 12) << padRight("姓名", 12)
              << padRight("成绩", 10) << "状态\n";
    for (size_t i = 0; i < students.size(); ++i)
    {
        const ScoreRecord *record = repo_.findScore(students[i]->getId(), examId,
                                                    subjectId);
        std::string scoreText = "—";
        bool hasRecord = record != 0;
        ScoreStatus status = ScoreStatus::Normal;
        if (record != 0)
        {
            status = record->getStatus();
            if (record->isNormal())
                scoreText = formatFixed(record->getScore(), 0);
        }
        std::cout << padRight(students[i]->getId(), 12)
                  << padRight(students[i]->getName(), 12)
                  << padRight(scoreText, 10)
                  << scoreStatusText(hasRecord, status) << "\n";
    }
}

} // namespace gradehub
