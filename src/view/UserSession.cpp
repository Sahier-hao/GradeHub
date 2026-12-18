// ============================================================
//  UserSession.cpp
//  说明：会话公共流程与“选择班级/学期/课程/学生”的交互。
// ============================================================

#include "UserSession.h"

#include <exception>
#include <iostream>
#include <sstream>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
#include "ConsoleUtil.h"

namespace gradehub
{

namespace
{

bool parseInteger(const std::string &text, int &value)
{
    std::istringstream iss(trimText(text));
    if (!(iss >> value))
        return false;
    std::string extra;
    if (iss >> extra)
        return false;
    return true;
}

} // namespace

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

bool UserSession::handleCourseEntryChoice()
{
    std::string classId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseAnySubject(subjectId))
        return true;

    const ClassGroup *cls = repo_.findClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (cls == 0 || subject == 0 || exam == 0)
    {
        std::cout << "班级、课程或学期数据异常，无法批量处理成绩。\n";
        return true;
    }

    while (true)
    {
        printHeader("批量处理本班成绩");
        std::cout << "班级：" << cls->getName() << "    课程：" << subject->getName()
                  << "    学期：" << exam->getName() << "\n";
        std::cout << "  1. 按名单逐个录入\n"
                  << "  2. 从文件批量导入\n"
                  << "  0. 返回\n";
        int choice = 0;
        if (!readIntInRange("请选择: ", 0, 2, choice))
            return false;
        if (choice == 0)
        {
            skipNextPause_ = true;
            return true;
        }
        if (choice == 1)
            runCourseBatchEntry(classId, subjectId);
        else
            runCourseImport(classId, subjectId);
    }
}

bool UserSession::handleCourseImport()
{
    std::string classId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseAnySubject(subjectId))
        return true;
    return runCourseImport(classId, subjectId);
}

bool UserSession::runCourseBatchEntry(const std::string &classId,
                                      const std::string &subjectId)
{
    const ClassGroup *cls = repo_.findClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (cls == 0 || subject == 0 || exam == 0)
    {
        std::cout << "班级、课程或学期数据异常，无法批量录入。\n";
        return true;
    }

    printHeader("批量录入本班成绩");
    std::cout << "班级：" << cls->getName() << "    课程：" << subject->getName()
              << "    学期：" << exam->getName() << "\n";
    printRoster(classId, exam->getId(), subjectId);
    std::cout << "\n按名单顺序逐个录入：输入 0-100 的成绩；输入“缺考”标记缺考；"
                 "直接回车跳过；输入 q 结束。\n";

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    int saved = 0;
    int skipped = 0;
    bool finished = false;
    for (size_t i = 0; i < students.size() && !finished; ++i)
    {
        const Student *student = students[i];
        const ScoreRecord *record =
            repo_.findScore(student->getId(), exam->getId(), subjectId);
        std::string current = "未录入";
        if (record != 0)
            current = record->isNormal()
                          ? "当前 " + std::to_string(record->getScore()) + " 分"
                          : "当前 缺考";

        while (true)
        {
            std::cout << "\n[" << (i + 1) << "/" << students.size() << "] "
                      << student->getName() << "（" << student->getId()
                      << "）  " << current << "\n";
            std::string input;
            if (!readLine("新成绩（0-100，回车跳过，输入缺考，q 结束）: ",
                          input))
                return false;
            input = trimText(input);
            if (input.empty())
            {
                ++skipped;
                break;
            }
            std::string lower = toLowerAscii(input);
            if (lower == "q" || input == "退出" || input == "结束")
            {
                finished = true;
                break;
            }
            if (lower == "缺考" || lower == "absent")
            {
                Result result = grades_.setAbsent(
                    user_, classId, exam->getId(), student->getId(), subjectId,
                    true);
                if (!result.success)
                {
                    std::cout << "保存失败：" << result.message << "\n";
                    continue;
                }
                std::cout << result.message << "\n";
                ++saved;
                break;
            }

            int score = 0;
            if (!parseInteger(input, score) || score < 0 || score > 100)
            {
                std::cout << "输入无效：请输入 0-100 的成绩、缺考、回车跳过或 "
                             "q 结束。\n";
                continue;
            }
            Result result = grades_.setScore(
                user_, classId, exam->getId(), student->getId(), subjectId,
                score);
            if (!result.success)
            {
                std::cout << "保存失败：" << result.message << "\n";
                continue;
            }
            std::cout << result.message << "\n";
            ++saved;
            break;
        }
    }

    std::cout << "\n批量录入结束：保存 " << saved << " 条，跳过 " << skipped
              << " 人。\n";
    printRoster(classId, exam->getId(), subjectId);
    return true;
}

bool UserSession::runCourseImport(const std::string &classId,
                                  const std::string &subjectId)
{
    const ClassGroup *cls = repo_.findClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (cls == 0 || subject == 0 || exam == 0)
    {
        std::cout << "班级、课程或学期数据异常，无法导入。\n";
        return true;
    }

    while (true)
    {
        printHeader("按课程批量导入成绩");
        std::cout << "班级：" << cls->getName() << "    课程：" << subject->getName()
                  << "    学期：" << exam->getName() << "\n";
        std::cout << "  1. 生成导入模板\n"
                  << "  2. 导入填好的成绩文件\n"
                  << "  0. 返回\n";
        int choice = 0;
        if (!readIntInRange("请选择: ", 0, 2, choice))
            return false;
        if (choice == 0)
        {
            skipNextPause_ = true;
            return true;
        }

        if (choice == 1)
        {
            std::string dir = logs_.exportDir() + "/导入模板";
            std::string error;
            if (!fileio::ensureDirectory(dir, error))
            {
                std::cout << "无法创建模板目录：" << error << "\n";
                continue;
            }
            std::string path = dir + "/成绩导入模板_" +
                               sanitizeFileName(cls->getName()) + "_" +
                               sanitizeFileName(subject->getName()) + "_" +
                               formatNowStamp() + ".txt";
            Result result =
                importer_.writeCourseImportTemplate(user_, classId, subjectId,
                                                    path);
            if (!result.success)
                std::cout << "模板生成失败：" << result.message << "\n";
            else
            {
                std::cout << result.message << "\n"
                          << "请打开模板，只改第二列：把【请在此填分数】替换成成绩；"
                             "缺考就写“缺考”。\n"
                          << "填写后按 Ctrl+S 保存，再选择 2 导入该文件。\n";
                if (isInteractiveStdin())
                {
                    std::string answer;
                    if (readLine("是否现在打开模板编辑？(y/N): ", answer) &&
                        (toLowerAscii(trimText(answer)) == "y" ||
                         toLowerAscii(trimText(answer)) == "yes"))
                    {
                        if (!fileio::openInNotepad(path))
                            std::cout << "无法自动打开，请手动打开该文件："
                                      << path << "\n";
                    }
                }
            }
            continue;
        }

        std::string path;
        std::cout << "请确认已把模板第二列的【请在此填分数】替换成成绩并保存。\n";
        if (!readLine("导入文件路径: ", path))
            return false;
        path = trimText(path);
        if (path.empty())
            continue;

        std::vector<CourseImportRow> rows;
        Result preview =
            importer_.previewCourseScores(user_, classId, subjectId, path, rows);
        if (!preview.success)
        {
            std::cout << "预检失败：" << preview.message << "\n";
            if (isInteractiveStdin())
            {
                std::string answer;
                if (readLine("是否现在打开该文件检查？(y/N): ", answer) &&
                    (toLowerAscii(trimText(answer)) == "y" ||
                     toLowerAscii(trimText(answer)) == "yes"))
                {
                    if (!fileio::openInNotepad(path))
                        std::cout << "无法自动打开，请手动打开该文件：" << path
                                  << "\n";
                }
            }
            continue;
        }

        std::cout << "\n导入预检（" << cls->getName() << " / "
                  << subject->getName() << "）：\n";
        std::cout << padRight("行号", 6) << padRight("学号", 12)
                  << padRight("姓名", 12) << padRight("当前", 10)
                  << padRight("新成绩", 10) << "操作\n";
        int newCount = 0;
        int updateCount = 0;
        int absentCount = 0;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const CourseImportRow &row = rows[i];
            std::string currentText = "未录入";
            if (row.hasCurrent)
                currentText = row.currentNormal
                                  ? formatFixed(row.currentScore, 0)
                                  : "缺考";
            std::string newText =
                row.absent ? "缺考" : formatFixed(row.score, 0);
            std::string action;
            if (row.absent)
            {
                action = row.hasCurrent && !row.currentNormal ? "保持缺考"
                                                              : "标记缺考";
                ++absentCount;
            }
            else if (row.hasCurrent)
            {
                action = "修改";
                ++updateCount;
            }
            else
            {
                action = "新增";
                ++newCount;
            }
            std::cout << padRight(std::to_string(row.line), 6)
                      << padRight(row.studentId, 12)
                      << padRight(row.studentName, 12)
                      << padRight(currentText, 10) << padRight(newText, 10)
                      << action << "\n";
        }
        std::cout << "共 " << rows.size() << " 行：新增 " << newCount
                  << "、修改 " << updateCount << "、缺考 " << absentCount
                  << "\n";

        int confirm = 0;
        if (!readIntInRange("确认导入？1 导入 / 0 取消: ", 0, 1, confirm))
            return false;
        if (confirm == 0)
            continue;

        int count = 0;
        std::string report;
        Result imported = importer_.importCourseScores(
            user_, classId, subjectId, path, count, report);
        if (!imported.success)
            std::cout << "导入失败：" << imported.message << "\n";
        else
        {
            std::cout << report << "\n";
            printRoster(classId, exam->getId(), subjectId);
        }
    }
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
        std::cout << "暂无学期成绩。\n";
        return false;
    }

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选学期：\n";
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
                             ? ("请选择学期（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择学期（0 返回）: ";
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

bool UserSession::chooseAcademicYear(std::string &academicYear)
{
    std::vector<std::string> years = academics_.academicYears();
    if (years.empty())
    {
        std::cout << "暂无学年数据。\n";
        return false;
    }

    std::cout << "\n可选学年：\n";
    for (size_t i = 0; i < years.size(); ++i)
        std::cout << "  " << (i + 1) << ". " << years[i] << "\n";
    std::cout << "  0. 返回\n";

    int choice = 0;
    if (!readChoiceOrDefault("请选择学年（0 返回）: ", 0,
                             static_cast<int>(years.size()), -1, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    academicYear = years[static_cast<size_t>(choice - 1)];
    return true;
}

bool UserSession::chooseAnySubject(std::string &subjectId)
{
    if (repo_.data().subjects.empty())
    {
        std::cout << "暂无课程。\n";
        return false;
    }

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选课程：\n";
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
                             ? ("请选择课程（回车沿用：" + defaultLabel +
                                "，0 返回）: ")
                             : "请选择课程（0 返回）: ";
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

bool UserSession::chooseSubjectForExam(const std::string &examId, bool allowAll,
                                       std::string &subjectId)
{
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
    {
        std::cout << "学期不存在。\n";
        return false;
    }

    std::vector<const Subject *> subjects;
    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(subjectIds[i]);
        if (subject != 0)
            subjects.push_back(subject);
    }
    if (subjects.empty())
    {
        std::cout << "该学期没有开设课程。\n";
        return false;
    }

    int defaultChoice = -1;
    std::string defaultLabel;
    std::cout << "\n可选课程：\n";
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
    std::cout << (allowAll ? "  0. 全部课程\n" : "  0. 返回\n");

    std::string prompt;
    if (defaultChoice > 0)
        prompt = allowAll
                     ? "请选择课程（回车沿用：" + defaultLabel +
                           "，0 全部课程）: "
                     : "请选择课程（回车沿用：" + defaultLabel + "，0 返回）: ";
    else
        prompt = allowAll ? "请选择课程（0 全部课程）: "
                          : "请选择课程（0 返回）: ";
    int choice = 0;
    if (!readChoiceOrDefault(prompt, 0, static_cast<int>(subjects.size()),
                             defaultChoice, choice))
        return false;
    if (choice == 0)
    {
        if (allowAll)
        {
            subjectId.clear();
            return true;
        }
        skipNextPause_ = true;
        return false;
    }
    subjectId = subjects[static_cast<size_t>(choice - 1)]->getId();
    lastSubjectId_ = subjectId;
    return true;
}

bool UserSession::resolveExamForSubject(const std::string &subjectId,
                                        std::string &examId)
{
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (exam == 0)
    {
        std::cout << "该课程尚未分配到学期。\n";
        return false;
    }
    examId = exam->getId();
    lastExamId_ = examId;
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

    std::cout << "未录入：";
    bool hasMissing = false;
    for (size_t i = 0; i < students.size(); ++i)
    {
        if (repo_.findScore(students[i]->getId(), examId, subjectId) == 0)
        {
            std::cout << (hasMissing ? "、" : "") << students[i]->getName();
            hasMissing = true;
        }
    }
    if (!hasMissing)
        std::cout << "无";
    std::cout << "    缺考：";
    bool hasAbsent = false;
    for (size_t i = 0; i < students.size(); ++i)
    {
        const ScoreRecord *record =
            repo_.findScore(students[i]->getId(), examId, subjectId);
        if (record != 0 && record->isNormal() == false)
        {
            std::cout << (hasAbsent ? "、" : "") << students[i]->getName();
            hasAbsent = true;
        }
    }
    if (!hasAbsent)
        std::cout << "无";
    std::cout << "\n";
}

bool UserSession::collectScreenFilter(ScreenFilter &filter,
                                      std::vector<ScreenSortKey> &keys)
{
    filter = ScreenFilter();
    keys.clear();
    std::string input;

    // 1. 班级：列出可见班级，回车表示全部。
    std::vector<const ClassGroup *> classes;
    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
    {
        const ClassGroup &cls = repo_.data().classes[i];
        if (user_.isAdmin())
        {
            classes.push_back(&cls);
            continue;
        }
        if (user_.isTeacher())
        {
            const Teacher *teacher = repo_.findTeacher(user_.linkId);
            if (teacher != 0 && teacher->teaches(cls.getId()))
                classes.push_back(&cls);
        }
    }
    if (classes.empty())
    {
        std::cout << "没有可筛选的班级。\n";
        return false;
    }
    while (true)
    {
        std::cout << "\n可选班级（回车=全部班级）：\n";
        for (size_t i = 0; i < classes.size(); ++i)
            std::cout << "  " << (i + 1) << ". " << classes[i]->getName()
                      << "（" << classes[i]->getId() << "）\n";
        std::cout << "  0. 返回\n";
        if (!readLine("请选择班级（回车=全部，0 返回）: ", input))
            return false;
        input = trimText(input);
        if (input == "0")
        {
            skipNextPause_ = true;
            return false;
        }
        if (input.empty())
            break;
        int choice = 0;
        if (!parseInteger(input, choice) || choice < 1 ||
            choice > static_cast<int>(classes.size()))
        {
            std::cout << "选择无效，请重新输入。\n";
            continue;
        }
        filter.classIds.push_back(classes[static_cast<size_t>(choice - 1)]->getId());
        break;
    }

    // 2. 学期：列出全部学期，回车表示全部。
    std::vector<Exam> exams = trends_.sortedExams();
    while (true)
    {
        std::cout << "\n可选学期（回车=全部学期）：\n";
        for (size_t i = 0; i < exams.size(); ++i)
            std::cout << "  " << (i + 1) << ". " << exams[i].getName() << "（"
                      << exams[i].getDate() << "）\n";
        std::cout << "  0. 返回\n";
        if (!readLine("请选择学期（回车=全部，0 返回）: ", input))
            return false;
        input = trimText(input);
        if (input == "0")
        {
            skipNextPause_ = true;
            return false;
        }
        if (input.empty())
            break;
        int choice = 0;
        if (!parseInteger(input, choice) || choice < 1 ||
            choice > static_cast<int>(exams.size()))
        {
            std::cout << "选择无效，请重新输入。\n";
            continue;
        }
        filter.examId = exams[static_cast<size_t>(choice - 1)].getId();
        break;
    }

    // 3. 课程：若已选学期，只列出该学期课程；否则列出全部课程。
    std::vector<const Subject *> subjects;
    if (filter.examId.empty())
    {
        for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
            subjects.push_back(&repo_.data().subjects[i]);
    }
    else
    {
        const Exam *exam = repo_.findExam(filter.examId);
        if (exam != 0)
            for (size_t i = 0; i < exam->getSubjectIds().size(); ++i)
            {
                const Subject *subject =
                    repo_.findSubject(exam->getSubjectIds()[i]);
                if (subject != 0)
                    subjects.push_back(subject);
            }
    }
    while (true)
    {
        std::cout << "\n可选课程（回车=全部课程）：\n";
        for (size_t i = 0; i < subjects.size(); ++i)
            std::cout << "  " << (i + 1) << ". " << subjects[i]->getName() << "\n";
        std::cout << "  0. 返回\n";
        if (!readLine("请选择课程（回车=全部，0 返回）: ", input))
            return false;
        input = trimText(input);
        if (input == "0")
        {
            skipNextPause_ = true;
            return false;
        }
        if (input.empty())
            break;
        int choice = 0;
        if (!parseInteger(input, choice) || choice < 1 ||
            choice > static_cast<int>(subjects.size()))
        {
            std::cout << "选择无效，请重新输入。\n";
            continue;
        }
        filter.subjectIds.push_back(
            subjects[static_cast<size_t>(choice - 1)]->getId());
        break;
    }

    // 4. 关键字（学号/姓名）。
    if (!readLine("学号/姓名关键字（回车跳过）: ", input))
        return false;
    filter.keyword = trimText(input);

    // 5. 状态：用中文菜单代替 normal/absent/... 输入。
    std::cout << "\n状态筛选：\n"
              << "  1. 全部\n"
              << "  2. 正常\n"
              << "  3. 缺考\n"
              << "  4. 未录入\n"
              << "  5. 及格\n"
              << "  6. 不及格\n"
              << "  0. 返回\n";
    int statusChoice = 0;
    if (!readIntInRange("请选择状态: ", 0, 6, statusChoice))
        return false;
    if (statusChoice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    if (statusChoice == 2)
        filter.status = "normal";
    else if (statusChoice == 3)
        filter.status = "absent";
    else if (statusChoice == 4)
        filter.status = "missing";
    else if (statusChoice == 5)
        filter.status = "passed";
    else if (statusChoice == 6)
        filter.status = "failed";

    // 6. 分数段。
    if (!readLine("最低分（回车=0）: ", input))
        return false;
    if (!trimText(input).empty())
    {
        if (!parseInteger(input, filter.minScore) || filter.minScore < 0 ||
            filter.minScore > 100)
        {
            std::cout << "最低分非法，应为 0-100。\n";
            return false;
        }
    }
    if (!readLine("最高分（回车=100）: ", input))
        return false;
    if (!trimText(input).empty())
    {
        if (!parseInteger(input, filter.maxScore) || filter.maxScore < 0 ||
            filter.maxScore > 100)
        {
            std::cout << "最高分非法，应为 0-100。\n";
            return false;
        }
    }
    if (filter.minScore > filter.maxScore)
    {
        std::cout << "最低分不能大于最高分。\n";
        return false;
    }

    // 7. 排序字段：列出字段名称，可逗号多列；0/回车用默认排序。
    std::vector<int> fields;
    while (true)
    {
        std::cout << "\n排序字段：\n"
                  << "  1. 班级\n"
                  << "  2. 学号\n"
                  << "  3. 姓名\n"
                  << "  4. 学期\n"
                  << "  5. 课程\n"
                  << "  6. 分数\n"
                  << "  0. 默认排序\n";
        if (!readLine("排序字段（可逗号多列，回车/0=默认）: ", input))
            return false;
        input = trimText(input);
        if (input.empty() || input == "0")
            break;
        std::istringstream iss(input);
        std::string piece;
        bool valid = true;
        fields.clear();
        while (std::getline(iss, piece, ','))
        {
            int field = 0;
            if (!parseInteger(piece, field) || field < 1 || field > 6)
            {
                valid = false;
                break;
            }
            fields.push_back(field);
        }
        if (!valid || fields.empty())
        {
            std::cout << "排序字段应为 1-6，请重新输入。\n";
            continue;
        }
        break;
    }
    if (!fields.empty())
    {
        int direction = 1;
        if (!readIntInRange("排序方向 1 升序 / 2 降序: ", 1, 2, direction))
            return false;
        for (size_t i = 0; i < fields.size(); ++i)
            keys.push_back(ScreenSortKey(fields[i], direction == 1));
    }
    return true;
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

    std::cout << "  课程：";
    for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
    {
        const Subject &sub = repo_.data().subjects[i];
        if (i > 0)
            std::cout << "，";
        std::cout << sub.getId() << "(" << sub.getName() << ")";
    }
    if (repo_.data().subjects.empty())
        std::cout << "无";
    std::cout << "\n";

    std::vector<Exam> exams = trends_.sortedExams();
    std::cout << "  学期：";
    for (size_t i = 0; i < exams.size(); ++i)
    {
        if (i > 0)
            std::cout << "，";
        std::cout << exams[i].getId() << "(" << exams[i].getName() << ")";
    }
    if (exams.empty())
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
