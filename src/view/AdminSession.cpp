// ============================================================
//  AdminSession.cpp
// ============================================================

#include "AdminSession.h"

#include <ctime>
#include <iostream>
#include <sstream>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
#include "../service/BatchExportService.h"
#include "../service/CompareService.h"
#include "../service/DataAdminService.h"
#include "../service/ImportService.h"
#include "../service/ScreenService.h"
#include "ConsoleUtil.h"

namespace gradehub
{

namespace
{

std::string roleLabel(Role role)
{
    if (role == Role::Student)
        return "学生";
    if (role == Role::Teacher)
        return "教师";
    return "管理员";
}

} // namespace

std::string AdminSession::roleTitle() const
{
    return "超级管理员";
}

void AdminSession::printMenu() const
{
    std::cout << "  1. 账号列表（全部 / 按角色）\n";
    std::cout << "  2. 新建账号\n";
    std::cout << "  3. 重置账号密码\n";
    std::cout << "  4. 启用 / 禁用账号\n";
    std::cout << "  5. 删除账号\n";
    std::cout << "  6. 修改本人密码\n";
    std::cout << "  7. 操作日志（检索 / 导出 / 清空）\n";
    std::cout << "  8. 数据管理（班级 / 学生 / 科目 / 考试）\n";
    std::cout << "  9. 多班级横向对比\n";
    std::cout << " 10. 批量导入导出（成绩 TXT / 五类数据 TXT）\n";
    std::cout << " 11. 多条件组合筛选（多列排序）\n";
    std::cout << "  0. 退出登录\n";
}

bool AdminSession::handle(int choice)
{
    switch (choice)
    {
    case 1:
        return handleList();
    case 2:
        return handleCreate();
    case 3:
        return handleResetPassword();
    case 4:
        return handleToggleEnabled();
    case 5:
        return handleDelete();
    case 6:
        return handleChangeOwnPassword();
    case 7:
        return handleLogs();
    case 8:
        return handleDataAdmin();
    case 9:
        return handleCompare();
    case 10:
        return handleBatch();
    case 11:
        return handleScreen();
    default:
        std::cout << "无效选项。\n";
        return true;
    }
}

bool AdminSession::readUsername(const std::string &prompt,
                                std::string &username) const
{
    if (!readLine(prompt, username))
        return false;
    username = trimText(username);
    if (username.empty())
        std::cout << "账号不能为空。\n";
    return true;
}

void AdminSession::printAccounts(const std::vector<const Account *> &rows) const
{
    if (rows.empty())
    {
        std::cout << "（没有符合条件的账号）\n";
        return;
    }

    std::cout << padRight("账号", 16) << padRight("角色", 8) << padRight("绑定", 14)
              << padRight("显示名", 16) << "状态\n";
    printRule('-');
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const Account &a = *rows[i];
        std::cout << padRight(a.getUsername(), 16)
                  << padRight(roleLabel(a.getRole()), 8)
                  << padRight(a.getLinkId().empty() ? "—" : a.getLinkId(), 14)
                  << padRight(a.getDisplayName(), 16)
                  << (a.getEnabled() ? "启用" : "禁用") << "\n";
    }
}

bool AdminSession::handleList()
{
    int filter = 0;
    std::cout << "  1. 全部账号\n  2. 学生账号\n  3. 教师账号\n  4. 管理员账号\n";
    if (!readIntInRange("请选择筛选: ", 1, 4, filter))
        return true;

    std::vector<const Account *> rows;
    Result result = accounts_.listAccounts(user_, filter != 1,
                                           filter == 2   ? Role::Student
                                           : filter == 3 ? Role::Teacher
                                                         : Role::Admin,
                                           rows);
    if (!result.success)
    {
        std::cout << "查询失败：" << result.message << "\n";
        return true;
    }

    printAccounts(rows);
    std::cout << "共 " << rows.size() << " 个账号。\n";
    return true;
}

bool AdminSession::handleCreate()
{
    std::string username, password, linkId, displayName;
    if (!readLine("账号: ", username))
        return true;
    if (!readLine("初始密码: ", password))
        return true;

    int roleChoice = 0;
    std::cout << "  1. 学生\n  2. 教师\n  3. 管理员\n";
    if (!readIntInRange("请选择角色: ", 1, 3, roleChoice))
        return true;

    Role role = roleChoice == 1   ? Role::Student
                : roleChoice == 2 ? Role::Teacher
                                  : Role::Admin;

    if (role == Role::Student)
    {
        if (!readLine("绑定学号: ", linkId))
            return true;
    }
    else if (role == Role::Teacher)
    {
        if (!readLine("绑定教师编号: ", linkId))
            return true;
    }

    if (!readLine("显示名: ", displayName))
        return true;

    Result result = accounts_.createAccount(
        user_, Account(trimText(username), password, role, trimText(linkId),
                       trimText(displayName)));
    std::cout << (result.success ? "" : "新建失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleResetPassword()
{
    std::string username, password;
    if (!readUsername("要重置的账号: ", username))
        return true;
    if (username.empty())
        return true;
    if (!readLine("新密码: ", password))
        return true;

    Result result = accounts_.resetPassword(user_, username, password);
    std::cout << (result.success ? "" : "重置失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleToggleEnabled()
{
    std::string username;
    if (!readUsername("账号: ", username))
        return true;
    if (username.empty())
        return true;

    int action = 0;
    std::cout << "  1. 启用\n  2. 禁用\n";
    if (!readIntInRange("请选择操作: ", 1, 2, action))
        return true;

    Result result = accounts_.setAccountEnabled(user_, username, action == 1);
    std::cout << (result.success ? "" : "操作失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleDelete()
{
    std::string username;
    if (!readUsername("要删除的账号: ", username))
        return true;
    if (username.empty())
        return true;

    int confirm = 0;
    if (!readIntInRange("确认删除？1 确认 / 0 取消: ", 0, 1, confirm))
        return true;
    if (confirm != 1)
    {
        std::cout << "已取消。\n";
        return true;
    }

    Result result = accounts_.deleteAccount(user_, username);
    std::cout << (result.success ? "" : "删除失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleChangeOwnPassword()
{
    std::string oldPassword, newPassword;
    if (!readLine("原密码: ", oldPassword))
        return true;
    if (!readLine("新密码: ", newPassword))
        return true;

    Result result = accounts_.changeOwnPassword(user_, oldPassword, newPassword);
    std::cout << (result.success ? "" : "修改失败：") << result.message << "\n";
    return true;
}

void AdminSession::printLogRows(const std::vector<LogEntry> &rows) const
{
    if (rows.empty())
    {
        std::cout << "（没有符合条件的日志）\n";
        return;
    }

    std::cout << padRight("时间", 21) << padRight("账号", 14)
              << padRight("动作", 12) << padRight("对象", 18)
              << padRight("结果", 6) << "备注\n";
    printRule('-');
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const LogEntry &e = rows[i];
        std::cout << padRight(e.time, 21) << padRight(e.username, 14)
                  << padRight(e.action, 12) << padRight(e.target, 18)
                  << padRight(e.result, 6) << e.detail << "\n";
    }
    std::cout << "共 " << rows.size() << " 条。\n";
}

bool AdminSession::handleLogs()
{
    int action = 0;
    std::cout << "  1. 检索日志\n  2. 清空日志（仅管理员）\n";
    if (!readIntInRange("请选择操作: ", 1, 2, action))
        return true;
    if (action == 2)
        return handleLogClear();
    return handleLogQuery();
}

bool AdminSession::handleLogQuery()
{
    LogFilter filter;
    std::string input;
    if (!readLine("起始日期 yyyy-MM-dd（空表示不限）: ", input))
        return true;
    filter.fromDate = trimText(input);
    if (!readLine("结束日期 yyyy-MM-dd（空表示不限）: ", input))
        return true;
    filter.toDate = trimText(input);
    if (!readLine("动作（如 登录/成绩修改/新建账号，空表示不限）: ", input))
        return true;
    filter.action = trimText(input);
    if (!readLine("关键字（账号/对象/备注，空表示不限）: ", input))
        return true;
    filter.keyword = trimText(input);

    std::vector<LogEntry> rows;
    Result result = logs_.query(user_, filter, rows);
    if (!result.success)
    {
        std::cout << "检索失败：" << result.message << "\n";
        return true;
    }
    printLogRows(rows);

    if (rows.empty())
        return true;

    int doExport = 0;
    if (!readIntInRange("导出为 TXT？1 导出 / 0 跳过: ", 0, 1, doExport))
        return true;
    if (doExport != 1)
        return true;

    std::string path = logs_.exportPathFor("操作日志");
    Result exportResult = logs_.exportRows(user_, rows, path);
    std::cout << (exportResult.success ? "" : "导出失败：")
              << exportResult.message << "\n";
    return true;
}

bool AdminSession::handleLogClear()
{
    int confirm = 0;
    if (!readIntInRange("确认清空全部操作日志？1 确认 / 0 取消: ", 0, 1, confirm))
        return true;
    if (confirm != 1)
    {
        std::cout << "已取消。\n";
        return true;
    }

    Result result = logs_.clear(user_);
    std::cout << (result.success ? "" : "清空失败：") << result.message << "\n";
    return true;
}

bool AdminSession::readKeepText(const std::string &label,
                                const std::string &current,
                                std::string &out) const
{
    std::cout << label << "（当前：" << (current.empty() ? "空" : current)
              << "，回车保留）: ";
    if (!readLine("", out))
        return false;
    out = trimText(out);
    if (out.empty())
        out = current;
    return true;
}

bool AdminSession::readKeepInt(const std::string &label, int current,
                               int &out) const
{
    std::string text;
    std::cout << label << "（当前：" << current << "，回车保留）: ";
    if (!readLine("", text))
        return false;
    text = trimText(text);
    if (text.empty())
    {
        out = current;
        return true;
    }
    std::istringstream iss(text);
    int value = 0;
    if (!(iss >> value))
    {
        std::cout << "不是整数，保留原值。\n";
        out = current;
        return true;
    }
    out = value;
    return true;
}

bool AdminSession::handleDataAdmin()
{
    int choice = 0;
    std::cout << "  1. 班级\n  2. 学生\n  3. 科目\n  4. 考试\n  0. 返回\n";
    if (!readIntInRange("请选择数据类别: ", 0, 4, choice))
        return true;

    if (choice == 1)
        return handleClassData();
    if (choice == 2)
        return handleStudentData();
    if (choice == 3)
        return handleSubjectData();
    if (choice == 4)
        return handleExamData();
    return true;
}

bool AdminSession::handleClassData()
{
    DataAdminService data(repo_, &logs_);

    int action = 0;
    std::cout << "  1. 新增班级\n  2. 修改班级\n  3. 删除班级\n  0. 返回\n";
    if (!readIntInRange("请选择操作: ", 0, 3, action))
        return true;
    if (action == 0)
        return true;

    std::string id, name, head;
    int grade = 0;

    if (action == 3)
    {
        if (!readLine("班级编号: ", id))
            return true;
        Result result = data.removeClass(user_, trimText(id));
        std::cout << (result.success ? "" : "删除失败：") << result.message << "\n";
        return true;
    }

    if (!readLine("班级编号: ", id))
        return true;
    id = trimText(id);

    if (action == 2)
    {
        const ClassGroup *current = repo_.findClass(id);
        if (current == 0)
        {
            std::cout << "班级不存在：" << id << "\n";
            return true;
        }
        name = current->getName();
        grade = current->getGrade();
        head = current->getHeadTeacherId();
        if (!readKeepText("班级名称", name, name) ||
            !readKeepInt("年级", grade, grade) ||
            !readKeepText("班主任教师编号", head, head))
            return true;
    }
    else
    {
        if (!readLine("班级名称: ", name))
            return true;
        if (!readInt("年级: ", grade))
            return true;
        if (!readLine("班主任教师编号（可空）: ", head))
            return true;
    }

    ClassGroup item(id, trimText(name), grade, trimText(head));
    Result result = action == 2 ? data.updateClass(user_, item)
                                : data.addClass(user_, item);
    std::cout << (result.success ? "" : "操作失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleStudentData()
{
    DataAdminService data(repo_, &logs_);

    int action = 0;
    std::cout << "  1. 新增学生\n  2. 修改学生\n  3. 删除学生\n  0. 返回\n";
    if (!readIntInRange("请选择操作: ", 0, 3, action))
        return true;
    if (action == 0)
        return true;

    std::string id;
    if (!readLine("学号: ", id))
        return true;
    id = trimText(id);

    if (action == 3)
    {
        Result result = data.removeStudent(user_, id);
        std::cout << (result.success ? "" : "删除失败：") << result.message << "\n";
        return true;
    }

    std::string name, gender, classId, phone;
    int grade = 0;

    if (action == 2)
    {
        const Student *current = repo_.findStudent(id);
        if (current == 0)
        {
            std::cout << "学生不存在：" << id << "\n";
            return true;
        }
        name = current->getName();
        gender = current->getGender();
        grade = current->getGrade();
        classId = current->getClassId();
        phone = current->getPhone();
        if (!readKeepText("姓名", name, name) ||
            !readKeepText("性别", gender, gender) ||
            !readKeepInt("年级", grade, grade) ||
            !readKeepText("班级编号", classId, classId) ||
            !readKeepText("联系电话", phone, phone))
            return true;
    }
    else
    {
        if (!readLine("姓名: ", name))
            return true;
        if (!readLine("性别: ", gender))
            return true;
        if (!readInt("年级: ", grade))
            return true;
        if (!readLine("班级编号: ", classId))
            return true;
        if (!readLine("联系电话: ", phone))
            return true;
    }

    Student item(id, trimText(name), trimText(gender), grade, trimText(classId),
                 trimText(phone));
    Result result = action == 2 ? data.updateStudent(user_, item)
                                : data.addStudent(user_, item);
    std::cout << (result.success ? "" : "操作失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleSubjectData()
{
    DataAdminService data(repo_, &logs_);

    int action = 0;
    std::cout << "  1. 新增科目\n  2. 修改科目\n  3. 删除科目\n  0. 返回\n";
    if (!readIntInRange("请选择操作: ", 0, 3, action))
        return true;
    if (action == 0)
        return true;

    std::string id;
    if (!readLine("科目编号: ", id))
        return true;
    id = trimText(id);

    if (action == 3)
    {
        Result result = data.removeSubject(user_, id);
        std::cout << (result.success ? "" : "删除失败：") << result.message << "\n";
        return true;
    }

    std::string name;
    int fullMark = 100;
    int passMark = 60;

    if (action == 2)
    {
        const Subject *current = repo_.findSubject(id);
        if (current == 0)
        {
            std::cout << "科目不存在：" << id << "\n";
            return true;
        }
        name = current->getName();
        fullMark = current->getFullMark();
        passMark = current->getPassMark();
        if (!readKeepText("科目名称", name, name) ||
            !readKeepInt("满分", fullMark, fullMark) ||
            !readKeepInt("及格线", passMark, passMark))
            return true;
    }
    else
    {
        if (!readLine("科目名称: ", name))
            return true;
        if (!readInt("满分: ", fullMark))
            return true;
        if (!readInt("及格线: ", passMark))
            return true;
    }

    Subject item(id, trimText(name), fullMark, passMark);
    Result result = action == 2 ? data.updateSubject(user_, item)
                                : data.addSubject(user_, item);
    std::cout << (result.success ? "" : "操作失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleExamData()
{
    DataAdminService data(repo_, &logs_);

    int action = 0;
    std::cout << "  1. 新增考试\n  2. 修改考试\n  3. 删除考试\n  0. 返回\n";
    if (!readIntInRange("请选择操作: ", 0, 3, action))
        return true;
    if (action == 0)
        return true;

    std::string id;
    if (!readLine("考试编号: ", id))
        return true;
    id = trimText(id);

    if (action == 3)
    {
        Result result = data.removeExam(user_, id);
        std::cout << (result.success ? "" : "删除失败：") << result.message << "\n";
        return true;
    }

    std::string name, date, subjectText;

    if (action == 2)
    {
        const Exam *current = repo_.findExam(id);
        if (current == 0)
        {
            std::cout << "考试不存在：" << id << "\n";
            return true;
        }
        name = current->getName();
        date = current->getDate();
        std::ostringstream joined;
        for (size_t i = 0; i < current->getSubjectIds().size(); ++i)
        {
            if (i > 0)
                joined << ",";
            joined << current->getSubjectIds()[i];
        }
        subjectText = joined.str();
        if (!readKeepText("考试名称", name, name) ||
            !readKeepText("考试日期 yyyy-MM-dd", date, date) ||
            !readKeepText("科目编号列表（逗号分隔）", subjectText, subjectText))
            return true;
    }
    else
    {
        if (!readLine("考试名称: ", name))
            return true;
        if (!readLine("考试日期 yyyy-MM-dd: ", date))
            return true;
        if (!readLine("科目编号列表（逗号分隔）: ", subjectText))
            return true;
    }

    std::vector<std::string> subjectIds;
    std::string piece;
    std::istringstream iss(subjectText);
    while (std::getline(iss, piece, ','))
    {
        piece = trimText(piece);
        if (!piece.empty())
            subjectIds.push_back(piece);
    }

    Exam item(id, trimText(name), trimText(date), subjectIds);
    Result result = action == 2 ? data.updateExam(user_, item)
                                : data.addExam(user_, item);
    std::cout << (result.success ? "" : "操作失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleCompare()
{
    CompareService compare(repo_, stats_);

    std::string examId, subjectId;
    if (!chooseExam(examId))
        return true;
    if (!chooseSubject(examId, subjectId))
        return true;

    std::vector<ClassCompareRow> rows;
    Result result = compare.compareClasses(user_, examId, subjectId,
                                           std::vector<std::string>(), rows);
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
                  << padRight(row.hasScores ? formatFixed(row.passRate * 100, 1) + "%"
                                            : "—",
                              10)
                  << padRight(row.hasScores
                                  ? formatFixed(row.excellentRate * 100, 1) + "%"
                                  : "—",
                              10)
                  << padRight(row.hasScores ? formatFixed(row.highest, 0) : "—", 8)
                  << (row.hasScores ? formatFixed(row.lowest, 0) : "—") << "\n";
    }
    std::cout << "共 " << rows.size() << " 个班级，按平均分降序。\n";
    return true;
}

namespace
{

std::string screenStamp()
{
    std::time_t now = std::time(0);
    std::tm *local = std::localtime(&now);
    char buffer[32] = {0};
    if (local != 0)
        std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", local);
    return std::string(buffer);
}

} // namespace

bool AdminSession::handleBatch()
{
    int action = 0;
    std::cout << "  1. 批量导入成绩（TXT）\n";
    std::cout << "  2. 批量导出五类数据（TXT）\n";
    std::cout << "  0. 返回\n";
    if (!readIntInRange("请选择操作: ", 0, 2, action))
        return true;
    if (action == 0)
        return true;

    if (action == 1)
    {
        ImportService importer(repo_, grades_, &logs_);
        std::string path, defaultExam;
        if (!readLine("导入文件路径: ", path))
            return true;
        if (!readLine("默认考试编号（3 列文件必填，4/5 列可留空）: ", defaultExam))
            return true;
        int count = 0;
        std::string report;
        Result result = importer.importScores(user_, trimText(path),
                                              trimText(defaultExam), count,
                                              report);
        if (result.success)
            std::cout << report << "\n";
        else
            std::cout << "导入失败：" << result.message << "\n";
        return true;
    }

    BatchExportService batch(repo_, rankings_, stats_, trends_, logs_,
                             logs_.exportDir());
    std::string examId;
    if (!chooseExam(examId))
        return true;
    std::vector<std::string> paths;
    Result result = batch.exportAll(user_, examId, paths);
    if (!result.success)
    {
        std::cout << "导出失败：" << result.message << "\n";
        return true;
    }
    std::cout << result.message << "\n";
    for (size_t i = 0; i < paths.size(); ++i)
        std::cout << "  " << paths[i] << "\n";
    return true;
}

bool AdminSession::handleScreen()
{
    ScreenService screen(repo_);
    ScreenFilter filter;
    std::string input;

    if (!readLine("班级编号（空=全部）: ", input))
        return true;
    if (!trimText(input).empty())
        filter.classIds.push_back(trimText(input));
    if (!readLine("考试编号（空=全部）: ", input))
        return true;
    filter.examId = trimText(input);
    if (!readLine("科目编号（空=全部）: ", input))
        return true;
    if (!trimText(input).empty())
        filter.subjectIds.push_back(trimText(input));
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
    if (!readLine("排序字段 1学号 2姓名 3班级 4科目 5分数 6考试，可逗号多列（空=默认）: ",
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
    Result result = screen.screen(user_, filter, keys, rows);
    if (!result.success)
    {
        std::cout << "筛选失败：" << result.message << "\n";
        return true;
    }

    std::cout << padRight("学号", 14) << padRight("姓名", 12)
              << padRight("班级", 14) << padRight("考试", 12)
              << padRight("科目", 12) << padRight("状态", 8) << "分数\n";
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
    if (keys.empty())
    {
        std::cout << "排序：默认（班级 → 学号 → 考试 → 科目）\n";
    }
    else
    {
        std::cout << "排序：";
        for (size_t i = 0; i < keys.size(); ++i)
        {
            if (i > 0)
                std::cout << " → ";
            std::cout << ScreenService::fieldName(keys[i].field)
                      << (keys[i].ascending ? " 升序" : " 降序");
        }
        std::cout << "\n";
    }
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
    std::string path = dir + "/筛选结果_" + screenStamp() + ".txt";
    Result exported = screen.exportRows(user_, rows, path);
    std::cout << (exported.success ? "" : "导出失败：") << exported.message
              << "\n";
    return true;
}

} // namespace gradehub
