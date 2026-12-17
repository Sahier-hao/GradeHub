// ============================================================
//  TeacherSession.cpp
// ============================================================

#include "TeacherSession.h"

#include <iostream>
#include <sstream>

#include "../core/FileIO.h"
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
    std::cout << "【成绩录入】\n";
    std::cout << "  1. 录入 / 修正成绩\n";
    std::cout << "  6. 标记 / 取消缺考\n";
    std::cout << " 11. 批量导入本班成绩（TXT）\n";
    std::cout << "【统计分析】\n";
    std::cout << "  2. 刷新排名（总分 / 平均分 / 单科，升降序）\n";
    std::cout << "  3. 班级统计（平均、最高、最低、及格率、五档分布）\n";
    std::cout << "  4. 生成可视化报表（饼图 + 分数段柱状图）\n";
    std::cout << "  5. 趋势与进步榜（个人 / 班级 / 两次考试对比）\n";
    std::cout << "  9. 学业预警与奖学金建议\n";
    std::cout << " 12. 多条件组合筛选（多列排序）\n";
    std::cout << " 13. 任教班级横向对比\n";
    std::cout << "【班级与账号】\n";
    std::cout << "  7. 学生信息查询 / 检索 / 编辑\n";
    std::cout << "  8. 批量导出班级数据\n";
    std::cout << " 10. 修改登录密码\n";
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
    case 7:
        return handleStudentManagement();
    case 8:
        return handleExports();
    case 9:
        return handleAssessments();
    case 10:
        return handlePasswordChange();
    case 11:
        return handleBatchImport();
    case 12:
        return handleScreen();
    case 13:
        return handleCompare();
    default:
        std::cout << "无效选项。\n";
        return true;
    }
}

bool TeacherSession::handleScoreEntry()
{
    std::string classId, examId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseAnySubject(subjectId))
        return true;
    if (!chooseExamForSubject(subjectId, "选择该课程的考核", examId))
        return true;

    while (true)
    {
        printRoster(classId, examId, subjectId);
        std::string studentId;
        if (!chooseStudent(classId, studentId, false))
        {
            skipNextPause_ = true;
            return true;
        }

        const ScoreRecord *record = repo_.findScore(studentId, examId, subjectId);
        std::cout << "\n当前记录：";
        if (record == 0)
            std::cout << "未录入\n";
        else if (record->isNormal())
            std::cout << record->getScore() << " 分\n";
        else
            std::cout << "缺考\n";

        int score = 0;
        if (!readInt("新成绩（0-100，输入 -1 取消本次修改）: ", score))
            return false;
        if (score == -1)
            continue;

        Result result = grades_.setScore(user_, classId, examId, studentId,
                                         subjectId, score);
        if (!result.success)
        {
            std::cout << "修改失败：" << result.message << "\n";
            continue;
        }

        std::cout << result.message << "\n";
        StudentExamReport report;
        Result query = grades_.queryForStudent(user_, studentId, examId, report);
        if (query.success)
            printStudentReport(report);
    }
}

bool TeacherSession::chooseMetric(RankMetric &metric)
{
    std::cout << "\n排名口径：\n"
              << "  1. 总分\n"
              << "  2. 平均分\n"
              << "  3. 单科\n"
              << "  0. 返回\n";
    int choice = 0;
    if (!readIntInRange("请选择口径（0 返回）: ", 0, 3, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    metric = choice == 1 ? RankMetric::Total
                         : (choice == 2 ? RankMetric::Average
                                        : RankMetric::Subject);
    return true;
}

bool TeacherSession::chooseOrder(SortOrder &order)
{
    std::cout << "\n展示顺序：\n"
              << "  1. 降序（高分在前）\n"
              << "  2. 升序（低分在前，名次仍按降序固定）\n"
              << "  0. 返回\n";
    int choice = 0;
    if (!readIntInRange("请选择顺序（0 返回）: ", 0, 2, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return false;
    }
    order = choice == 1 ? SortOrder::Descending : SortOrder::Ascending;
    return true;
}

bool TeacherSession::handleRanking()
{
    std::string classId, examId, subjectId;
    if (!chooseClass(classId))
        return true;

    RankMetric metric = RankMetric::Total;
    if (!chooseMetric(metric))
        return true;

    if (metric == RankMetric::Subject)
    {
        if (!chooseAnySubject(subjectId))
            return true;
        if (!chooseExamForSubject(subjectId, "选择该课程的考核", examId))
            return true;
    }
    else
    {
        if (!chooseExam(examId))
            return true;
    }

    SortOrder order = SortOrder::Descending;
    if (!chooseOrder(order))
        return true;

    while (true)
    {
        RankingResult result;
        Result build = rankings_.build(user_, classId, examId, metric,
                                       subjectId, order, result);
        if (!build.success)
        {
            std::cout << "排名失败：" << build.message << "\n";
            return true;
        }
        printRanking(result);

        std::cout << "\n快捷操作：  1. 切换升/降序    2. 切换排名口径    "
                     "0. 返回教师菜单\n";
        int action = 0;
        if (!readIntInRange("请选择: ", 0, 2, action))
            return false;
        if (action == 0)
        {
            skipNextPause_ = true;
            return true;
        }
        if (action == 1)
        {
            order = (order == SortOrder::Descending) ? SortOrder::Ascending
                                                     : SortOrder::Descending;
            continue;
        }
        RankMetric nextMetric = metric;
        if (!chooseMetric(nextMetric))
            continue;
        if (nextMetric == RankMetric::Subject)
        {
            std::string nextSubject = subjectId;
            if (!chooseAnySubject(nextSubject))
                continue;
            std::string nextExam = examId;
            if (!chooseExamForSubject(nextSubject, "选择该课程的考核", nextExam))
                continue;
            metric = nextMetric;
            subjectId = nextSubject;
            examId = nextExam;
        }
        else
        {
            std::string nextExam = examId;
            if (!chooseExam(nextExam))
                continue;
            metric = nextMetric;
            subjectId.clear();
            examId = nextExam;
        }
    }
}

bool TeacherSession::handleStatistics()
{
    std::string classId, examId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseAnySubject(subjectId))
        return true;
    if (!chooseExamForSubject(subjectId, "选择该课程的考核", examId))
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
    if (!chooseAnySubject(subjectId))
        return true;
    if (!chooseExamForSubject(subjectId, "选择该课程的考核", examId))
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
    offerOpenHtmlReport(path);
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
                  << "    课程："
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
        {
            skipNextPause_ = true;
            return true;
        }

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
            std::string rawInput;
            if (!readLine("学号 / 姓名（直接回车只生成班级趋势）: ", rawInput))
                return false;
            rawInput = trimText(rawInput);
            std::string studentId;
            if (!rawInput.empty())
            {
                std::vector<const Student *> classStudents =
                    repo_.studentsOfClass(classId);
                std::string resolveErr;
                if (!resolveStudentInput(classStudents, rawInput, studentId,
                                         resolveErr))
                {
                    std::cout << "该学生不属于所选班级，无法生成趋势报表。\n";
                    continue;
                }
            }

            std::string path;
            Result result = reports_.generateTrend(user_, classId, subjectId,
                                                   studentId, path);
            if (!result.success)
            {
                std::cout << "报表生成失败：" << result.message << "\n";
            }
            else
            {
                std::cout << "\n" << result.message << "\n"
                          << "请用浏览器打开该 HTML 文件查看趋势折线、明细和进步榜。\n";
                offerOpenHtmlReport(path);
            }
        }
        else
        {
            std::cout << "无效选项。\n";
        }
    }
}

bool TeacherSession::handleAbsence()
{
    std::string classId, examId, subjectId;
    if (!chooseClass(classId))
        return true;
    if (!chooseAnySubject(subjectId))
        return true;
    if (!chooseExamForSubject(subjectId, "选择该课程的考核", examId))
        return true;

    while (true)
    {
        printRoster(classId, examId, subjectId);
        std::string studentId;
        if (!chooseStudent(classId, studentId, false))
        {
            skipNextPause_ = true;
            return true;
        }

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
                  << "  0. 取消本次操作\n";
        int action = 0;
        if (!readIntInRange("请选择操作: ", 0, 2, action))
            return false;
        if (action == 0)
            continue;

        Result result = grades_.setAbsent(user_, classId, examId, studentId,
                                          subjectId, action == 1);
        if (!result.success)
            std::cout << "操作失败：" << result.message << "\n";
        else
            std::cout << result.message << "\n";
    }
}

bool TeacherSession::handleStudentManagement()
{
    std::string classId;
    if (!chooseClass(classId))
        return true;

    while (true)
    {
        const ClassGroup *cls = repo_.findClass(classId);
        printHeader("学生信息查询 / 检索 / 编辑");
        std::cout << "当前班级："
                  << (cls != 0 ? cls->getName() : classId) << "（" << classId
                  << "）\n"
                  << "  1. 查看全部学生 / 按关键字模糊检索\n"
                  << "  2. 连续编辑学生信息（输入 0 结束编辑）\n"
                  << "  3. 切换班级\n"
                  << "  0. 返回教师菜单\n";

        int action = 0;
        if (!readIntInRange("请选择操作: ", 0, 3, action))
            return false;
        if (action == 0)
        {
            skipNextPause_ = true;
            return true;
        }

        if (action == 3)
        {
            std::string nextClass;
            if (chooseClass(nextClass))
                classId = nextClass;
            continue;
        }

        if (action == 1)
        {
            std::string keyword;
            if (!readLine("检索关键字（学号/姓名/性别/电话，直接回车列出全部）: ",
                          keyword))
                return false;

            std::vector<const Student *> matches;
            Result searched =
                students_.searchStudents(user_, classId, keyword, matches);
            if (!searched.success)
                std::cout << "检索失败：" << searched.message << "\n";
            else
                printStudentList(matches, "学生检索结果");
            continue;
        }

        // 选项 2：连续编辑学生信息，每次编辑后自动刷新列表并继续下一名，直到输入 0 结束。
        while (true)
        {
            std::vector<const Student *> allStudents;
            Result listed = students_.listStudents(user_, classId, allStudents);
            if (!listed.success)
            {
                std::cout << "读取班级名单失败：" << listed.message << "\n";
                break;
            }
            printStudentList(allStudents, "当前班级学生列表");
            if (allStudents.empty())
                break;

            std::string studentId;
            while (true)
            {
                std::string input;
                if (!readLine("请输入要编辑的序号 / 学号 / 姓名（输入 0 结束编辑）: ",
                              input))
                    return false;
                input = trimText(input);
                if (input == "0")
                {
                    studentId.clear();
                    break;
                }
                if (input.empty())
                    continue;
                std::string resolveErr;
                if (resolveStudentInput(allStudents, input, studentId,
                                        resolveErr))
                    break;
                std::cout << resolveErr << "\n";
            }
            if (studentId.empty())
                break;

            StudentProfile profile;
            Result profileResult =
                students_.getStudentProfile(user_, studentId, profile);
            if (!profileResult.success)
            {
                std::cout << "读取学生档案失败：" << profileResult.message
                          << "\n";
                continue;
            }
            const Student &current = profile.student;

            std::cout << "\n当前信息：\n"
                      << "学号：" << current.getId() << "（不可修改）\n"
                      << "姓名：" << current.getName() << "\n"
                      << "性别：" << current.getGender() << "\n"
                      << "年级：" << current.getGrade() << "（随班级备案）\n"
                      << "班级：" << profile.classGroup.getName()
                      << "（不可在此迁移）\n"
                      << "联系方式：" << current.getPhone() << "\n";

            std::string name, gender, phone;
            if (!readLine("新姓名（直接回车保持不变）: ", name))
                return false;
            if (!readLine("新性别（男/女/其他，直接回车保持不变）: ", gender))
                return false;
            if (!readLine("新联系方式（直接回车保持不变）: ", phone))
                return false;
            if (trimText(name).empty())
                name = current.getName();
            if (trimText(gender).empty())
                gender = current.getGender();
            if (trimText(phone).empty())
                phone = current.getPhone();

            Student updated(current.getId(), name, gender, current.getGrade(),
                            current.getClassId(), phone);
            Result result = students_.updateStudent(user_, updated);
            if (!result.success)
                std::cout << "修改失败：" << result.message << "\n";
            else
                std::cout << result.message << "\n";
        }
    }
}

bool TeacherSession::handleExports()
{
    std::string classId;
    if (!chooseClass(classId))
        return true;

    std::cout << "\n导出内容：\n"
              << "  1. 班级学生信息\n"
              << "  2. 全科成绩单\n"
              << "  3. 排名表\n"
              << "  4. 统计报表\n"
              << "  0. 返回\n";
    int choice = 0;
    if (!readIntInRange("请选择: ", 0, 4, choice))
        return false;
    if (choice == 0)
    {
        skipNextPause_ = true;
        return true;
    }

    std::string examId, path;
    if (choice >= 2 && !chooseExam(examId))
        return true;

    Result result = Result::fail("未选择导出类型");
    if (choice == 1)
        result = exports_.exportClassStudents(user_, classId, path);
    else if (choice == 2)
        result = exports_.exportClassGrades(user_, classId, examId, path);
    else if (choice == 3)
        result = exports_.exportClassRankings(user_, classId, examId, path);
    else
        result = exports_.exportClassStatistics(user_, classId, examId, path);

    if (!result.success)
        std::cout << "导出失败：" << result.message << "\n";
    else
        std::cout << result.message << "\n";
    return true;
}

bool TeacherSession::handleAssessments()
{
    std::string classId, examId;
    if (!chooseClass(classId))
        return true;
    if (!chooseFinalExam(examId))
        return true;

    AssessmentBoard board;
    Result result = academics_.assessClass(user_, classId, examId, board);
    if (!result.success)
    {
        std::cout << "学业评定失败：" << result.message << "\n";
        return true;
    }
    printAssessmentBoard(board);
    return true;
}

bool TeacherSession::handleBatchImport()
{
    std::string path, defaultExam;
    if (!readLine("导入文件路径: ", path))
        return true;
    if (!readLine("默认考试编号（3 列文件必填，4/5 列可留空）: ", defaultExam))
        return true;

    int count = 0;
    std::string report;
    Result result = importer_.importScores(user_, trimText(path),
                                           trimText(defaultExam), count, report);
    if (result.success)
        std::cout << report << "\n";
    else
        std::cout << "导入失败：" << result.message << "\n";
    return true;
}

bool TeacherSession::handleScreen()
{
    ScreenFilter filter;
    std::string input;

    printAvailableFilterHints();
    if (!readLine("班级编号（空=全部任教班级）: ", input))
        return true;
    if (!trimText(input).empty())
        filter.classIds.push_back(trimText(input));
    if (!readLine("课程编号（空=全部）: ", input))
        return true;
    if (!trimText(input).empty())
        filter.subjectIds.push_back(trimText(input));
    if (!readLine("考试编号（空=全部）: ", input))
        return true;
    filter.examId = trimText(input);
    if (!readLine("关键字（学号/姓名，空=不限）: ", input))
        return true;
    filter.keyword = trimText(input);
    if (!readLine("状态 normal/absent/missing（空=全部）: ", input))
        return true;
    filter.status = toLowerAscii(trimText(input));
    if (!readLine("最低分（空=0）: ", input))
        return true;
    if (!trimText(input).empty())
    {
        std::istringstream iss(trimText(input));
        iss >> filter.minScore;
    }
    if (!readLine("最高分（空=100）: ", input))
        return true;
    if (!trimText(input).empty())
    {
        std::istringstream iss(trimText(input));
        iss >> filter.maxScore;
    }
    if (!readLine("排序字段 1学号 2姓名 3班级 4课程 5分数 6考试，可逗号多列（空=默认）: ",
                  input))
        return true;

    std::vector<int> fields;
    std::string fieldText = trimText(input);
    if (!fieldText.empty())
    {
        std::istringstream iss(fieldText);
        std::string piece;
        while (std::getline(iss, piece, ','))
        {
            std::istringstream one(trimText(piece));
            int field = 0;
            if (one >> field && field >= 1 && field <= 6)
                fields.push_back(field);
            else
            {
                std::cout << "排序字段非法（应为 1-6）：" << piece << "\n";
                return true;
            }
        }
    }

    std::vector<ScreenSortKey> keys;
    if (!fields.empty())
    {
        int direction = 0;
        if (!readIntInRange("方向 1 升序 / 2 降序: ", 1, 2, direction))
            return true;
        for (size_t i = 0; i < fields.size(); ++i)
            keys.push_back(ScreenSortKey(fields[i], direction == 1));
    }

    std::vector<ScreenRow> rows;
    Result result = screen_.screen(user_, filter, keys, rows);
    if (!result.success)
    {
        std::cout << "筛选失败：" << result.message << "\n";
        return true;
    }

    std::cout << padRight("学号", 14) << padRight("姓名", 12)
              << padRight("班级", 14) << padRight("考试", 12)
              << padRight("课程", 12) << padRight("状态", 8) << "分数\n";
    printRule('-');
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const ScreenRow &row = rows[i];
        std::cout << padRight(row.studentId, 14) << padRight(row.studentName, 12)
                  << padRight(row.className, 14) << padRight(row.examId, 12)
                  << padRight(row.subjectName, 12)
                  << padRight(ScreenService::statusText(row), 8)
                  << (ScreenService::statusText(row) == "正常"
                          ? std::to_string(row.score)
                          : std::string("—"))
                  << "\n";
    }
    std::cout << "共 " << rows.size() << " 条。\n";
    if (rows.empty())
        return true;

    int doExport = 0;
    if (!readIntInRange("导出筛选结果 TXT？1 导出 / 0 跳过: ", 0, 1, doExport))
        return true;
    if (doExport == 0)
        return true;

    std::string dir = logs_.exportDir() + "/筛选结果";
    std::string error;
    if (!fileio::ensureDirectory(dir, error))
    {
        std::cout << "导出失败：" << error << "\n";
        return true;
    }
    std::string path = dir + "/筛选结果_" + formatNowStamp() + ".txt";
    Result exported = screen_.exportRows(user_, rows, path);
    std::cout << (exported.success ? "" : "导出失败：") << exported.message
              << "\n";
    return true;
}

bool TeacherSession::handleCompare()
{
    std::string examId, subjectId;
    if (!chooseAnySubject(subjectId))
        return true;
    if (!chooseExamForSubject(subjectId, "选择该课程的考核", examId))
        return true;

    const Teacher *teacher = repo_.findTeacher(user_.linkId);
    if (teacher == 0 || teacher->getClassIds().empty())
    {
        std::cout << "当前教师没有可对比的任教班级。\n";
        return true;
    }

    std::vector<ClassCompareRow> rows;
    Result result = compare_.compareClasses(user_, examId, subjectId,
                                            teacher->getClassIds(), rows);
    if (!result.success)
    {
        std::cout << "对比失败：" << result.message << "\n";
        return true;
    }

    std::cout << padRight("班级", 16) << padRight("人数", 6) << padRight("实考", 6)
              << padRight("平均分", 10) << padRight("及格率", 10)
              << padRight("优秀率", 10) << padRight("最高", 8) << "最低\n";
    printRule('-');
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const ClassCompareRow &row = rows[i];
        std::cout << padRight(row.className, 16)
                  << padRight(std::to_string(row.studentCount), 6)
                  << padRight(std::to_string(row.participantCount), 6)
                  << padRight(row.hasScores ? formatFixed(row.average, 2) : "—",
                              10)
                  << padRight(row.hasScores ? formatFixed(row.passRate, 1) + "%"
                                            : "—",
                              10)
                  << padRight(row.hasScores
                                  ? formatFixed(row.excellentRate * 100, 1) + "%"
                                  : "—",
                              10)
                  << padRight(row.hasScores ? formatFixed(row.highest, 0) : "—", 8)
                  << (row.hasScores ? formatFixed(row.lowest, 0) : "—") << "\n";
    }
    std::cout << "共 " << rows.size() << " 个任教班级，按平均分降序。\n";
    return true;
}

} // namespace gradehub
