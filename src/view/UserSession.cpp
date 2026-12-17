// ============================================================
//  UserSession.cpp
//  说明：会话公共流程与“选择班级/考试/科目/学生”的交互。
// ============================================================

#include "UserSession.h"

#include <exception>
#include <iostream>

#include "../core/FileIO.h"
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
        skipNextPause_ = false;
        if (!handle(choice))
            return;
        if (!skipNextPause_)
            pauseIfInteractive();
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
    if (!readPassword("原密码: ", oldPassword))
        return false;
    if (!readPassword("新密码（6-20 个字符）: ", newPassword))
        return false;
    if (!readPassword("再次输入新密码: ", confirmed))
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

bool UserSession::chooseClass(std::string &classId)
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

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选班级：\n";
    for (size_t i = 0; i < visible.size(); ++i)
    {
        std::cout << "  " << (i + 1) << ". " << visible[i]->getName() << "（"
                  << visible[i]->getId() << "）";
        if (visible[i]->getId() == lastClassId_)
        {
            defaultChoice = static_cast<int>(i + 1);
            defaultLabel = visible[i]->getName();
            std::cout << " [上次]";
        }
        std::cout << "\n";
    }
    std::cout << "  0. 返回\n";

    std::string prompt = defaultChoice > 0
                             ? ("请选择班级（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择班级（0 返回）: ";
    int choice = 0;
    if (!readChoiceOrDefault(prompt, 0, static_cast<int>(visible.size()),
                             defaultChoice, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    classId = visible[static_cast<size_t>(choice - 1)]->getId();
    lastClassId_ = classId;
    return true;
}

bool UserSession::chooseExam(std::string &examId)
{
    std::vector<Exam> exams = trends_.sortedExams();
    if (exams.empty())
    {
        std::cout << "暂无考试记录。\n";
        return false;
    }

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选考试：\n";
    for (size_t i = 0; i < exams.size(); ++i)
    {
        std::cout << "  " << (i + 1) << ". " << exams[i].getName() << "（"
                  << exams[i].getDate() << "）";
        if (exams[i].getId() == lastExamId_)
        {
            defaultChoice = static_cast<int>(i + 1);
            defaultLabel = exams[i].getName();
            std::cout << " [上次]";
        }
        std::cout << "\n";
    }
    std::cout << "  0. 返回\n";

    std::string prompt = defaultChoice > 0
                             ? ("请选择考试（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择考试（0 返回）: ";
    int choice = 0;
    if (!readChoiceOrDefault(prompt, 0, static_cast<int>(exams.size()),
                             defaultChoice, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    examId = exams[static_cast<size_t>(choice - 1)].getId();
    lastExamId_ = examId;
    return true;
}

bool UserSession::chooseFinalExam(std::string &examId)
{
    std::vector<Exam> exams = trends_.sortedExams();
    std::vector<Exam> finals;
    for (size_t i = 0; i < exams.size(); ++i)
    {
        if (AcademicService::isFinalExam(exams[i]))
            finals.push_back(exams[i]);
    }

    if (finals.empty())
    {
        std::cout << "暂无期末考试记录，绩点计算与学业预警/奖学金评定仅基于期末考试。\n";
        return false;
    }

    if (finals.size() == 1)
    {
        examId = finals[0].getId();
        std::cout << "\n评定考试：" << finals[0].getName() << "（"
                  << finals[0].getDate() << "，仅基于期末考试）\n";
        return true;
    }

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选期末考试（绩点与学业评定仅计期末）：\n";
    for (size_t i = 0; i < finals.size(); ++i)
    {
        std::cout << "  " << (i + 1) << ". " << finals[i].getName() << "（"
                  << finals[i].getDate() << "）";
        if (finals[i].getId() == lastExamId_)
        {
            defaultChoice = static_cast<int>(i + 1);
            defaultLabel = finals[i].getName();
            std::cout << " [上次]";
        }
        std::cout << "\n";
    }
    std::cout << "  0. 返回\n";

    std::string prompt = defaultChoice > 0
                             ? ("请选择期末考试（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择期末考试（0 返回）: ";
    int choice = 0;
    if (!readChoiceOrDefault(prompt, 0, static_cast<int>(finals.size()),
                             defaultChoice, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    examId = finals[static_cast<size_t>(choice - 1)].getId();
    lastExamId_ = examId;
    return true;
}

bool UserSession::chooseSubject(const std::string &examId,
                                std::string &subjectId)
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

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选科目：\n";
    for (size_t i = 0; i < subjects.size(); ++i)
    {
        std::cout << "  " << (i + 1) << ". " << subjects[i]->getName()
                  << "（及格线 " << subjects[i]->getPassMark() << "）";
        if (subjects[i]->getId() == lastSubjectId_)
        {
            defaultChoice = static_cast<int>(i + 1);
            defaultLabel = subjects[i]->getName();
            std::cout << " [上次]";
        }
        std::cout << "\n";
    }
    std::cout << "  0. 返回\n";

    std::string prompt = defaultChoice > 0
                             ? ("请选择科目（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择科目（0 返回）: ";
    int choice = 0;
    if (!readChoiceOrDefault(prompt, 0, static_cast<int>(subjects.size()),
                             defaultChoice, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    subjectId = subjects[static_cast<size_t>(choice - 1)]->getId();
    lastSubjectId_ = subjectId;
    return true;
}

bool UserSession::chooseAnySubject(std::string &subjectId)
{
    if (repo_.data().subjects.empty())
    {
        std::cout << "暂无科目。\n";
        return false;
    }

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选科目：\n";
    for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
    {
        const Subject &sub = repo_.data().subjects[i];
        std::cout << "  " << (i + 1) << ". " << sub.getName() << "（及格线 "
                  << sub.getPassMark() << "）";
        if (sub.getId() == lastSubjectId_)
        {
            defaultChoice = static_cast<int>(i + 1);
            defaultLabel = sub.getName();
            std::cout << " [上次]";
        }
        std::cout << "\n";
    }
    std::cout << "  0. 返回\n";

    std::string prompt = defaultChoice > 0
                             ? ("请选择科目（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择科目（0 返回）: ";
    int choice = 0;
    if (!readChoiceOrDefault(prompt, 0,
                             static_cast<int>(repo_.data().subjects.size()),
                             defaultChoice, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    subjectId = repo_.data().subjects[static_cast<size_t>(choice - 1)].getId();
    lastSubjectId_ = subjectId;
    return true;
}

bool UserSession::chooseExamForSubject(const std::string &subjectId,
                                       const std::string &prompt,
                                       std::string &examId)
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
    std::cout << "  0. 返回\n";

    int choice = 0;
    if (!readIntInRange("请选择考试（0 返回）: ", 0,
                        static_cast<int>(filtered.size()), choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    examId = filtered[static_cast<size_t>(choice - 1)].getId();
    return true;
}

bool UserSession::resolveStudentInput(
    const std::vector<const Student *> &students, const std::string &input,
    std::string &studentId, std::string &error) const
{
    error.clear();
    // 1. 优先精确匹配学号。
    for (size_t i = 0; i < students.size(); ++i)
    {
        if (students[i]->getId() == input)
        {
            studentId = students[i]->getId();
            return true;
        }
    }

    // 2. 支持按列表序号（1..N）快速选择。
    try
    {
        size_t used = 0;
        int index = std::stoi(input, &used);
        if (used == input.size() && index >= 1 &&
            static_cast<size_t>(index) <= students.size())
        {
            studentId = students[static_cast<size_t>(index - 1)]->getId();
            return true;
        }
    }
    catch (const std::exception &)
    {
        // 非纯数字，继续按姓名匹配。
    }

    // 3. 支持按姓名匹配（唯一命中时直接选中，重名时提示用序号/学号）。
    int nameMatchCount = 0;
    std::string matchedId;
    for (size_t i = 0; i < students.size(); ++i)
    {
        if (students[i]->getName() == input)
        {
            ++nameMatchCount;
            matchedId = students[i]->getId();
        }
    }
    if (nameMatchCount == 1)
    {
        studentId = matchedId;
        return true;
    }
    if (nameMatchCount > 1)
    {
        error = "该班级存在多名同名学生，请改用序号或学号。";
        return false;
    }

    error = "未匹配到该班级学生，请输入列表序号、学号或姓名。";
    return false;
}

bool UserSession::chooseStudent(const std::string &classId,
                                std::string &studentId, bool showList)
{
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    if (students.empty())
    {
        std::cout << "该班暂无学生。\n";
        return false;
    }

    if (showList)
    {
        std::cout << "\n班级学生：\n";
        for (size_t i = 0; i < students.size(); ++i)
            std::cout << "  " << padRight(std::to_string(i + 1) + ".", 5)
                      << padRight(students[i]->getId(), 12)
                      << students[i]->getName() << "\n";
    }

    while (true)
    {
        std::string input;
        if (!readLine("请输入序号 / 学号 / 姓名（0 返回）: ", input))
            return false;
        input = trimText(input);
        if (input == "0")
        {
            skipNextPause_ = true;
            return false;
        }
        if (input.empty())
            continue;

        std::string error;
        if (resolveStudentInput(students, input, studentId, error))
            return true;
        std::cout << error << "\n";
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
    std::cout << padRight("序号", 6) << padRight("学号", 12)
              << padRight("姓名", 12) << padRight("成绩", 10) << "状态\n";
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
        std::cout << padRight(std::to_string(i + 1), 6)
                  << padRight(students[i]->getId(), 12)
                  << padRight(students[i]->getName(), 12)
                  << padRight(scoreText, 10)
                  << scoreStatusText(hasRecord, status) << "\n";
    }
}

void UserSession::printAvailableFilterHints() const
{
    std::cout << "\n【可用编号参考】\n";
    std::cout << "  班级：";
    bool firstClass = true;
    const Teacher *teacher =
        user_.isTeacher() ? repo_.findTeacher(user_.linkId) : 0;
    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
    {
        const ClassGroup &cls = repo_.data().classes[i];
        if (!user_.isAdmin() &&
            (teacher == 0 || !teacher->teaches(cls.getId())))
            continue;
        if (!firstClass)
            std::cout << "，";
        std::cout << cls.getId() << "(" << cls.getName() << ")";
        firstClass = false;
    }
    if (firstClass)
        std::cout << "无";
    std::cout << "\n";

    std::vector<Exam> exams = trends_.sortedExams();
    std::cout << "  考试：";
    for (size_t i = 0; i < exams.size(); ++i)
    {
        if (i > 0)
            std::cout << "，";
        std::cout << exams[i].getId() << "(" << exams[i].getName() << ")";
    }
    if (exams.empty())
        std::cout << "无";
    std::cout << "\n";

    std::cout << "  科目：";
    for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
    {
        const Subject &sub = repo_.data().subjects[i];
        if (i > 0)
            std::cout << "，";
        std::cout << sub.getId() << "(" << sub.getName() << ")";
    }
    if (repo_.data().subjects.empty())
        std::cout << "无";
    std::cout << "\n\n";
}

void UserSession::offerOpenHtmlReport(const std::string &path) const
{
    if (!isInteractiveStdin() || path.empty())
        return;
    std::string answer;
    if (!readLine("是否立即用默认浏览器打开该报表？(y/N): ", answer))
        return;
    std::string lower = toLowerAscii(trimText(answer));
    if (lower == "y" || lower == "yes")
    {
        if (fileio::openInBrowser(path))
            std::cout << "已调用默认浏览器打开报表。\n";
        else
            std::cout << "未能自动打开浏览器，请手动打开：" << path << "\n";
    }
}

} // namespace gradehub
