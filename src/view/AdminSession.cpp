// ============================================================
//  AdminSession.cpp
// ============================================================

#include "AdminSession.h"

#include <iostream>
#include <sstream>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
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
    std::cout << "【账号管理】\n";
    std::cout << "  1. 账号列表（全部 / 按角色）\n";
    std::cout << "  2. 新建账号（单个 / 批量初始化）\n";
    std::cout << "  3. 重置账号密码\n";
    std::cout << "  4. 启用 / 禁用账号（支持批量）\n";
    std::cout << "  5. 删除账号（支持批量）\n";
    std::cout << "  6. 修改本人密码\n";
    std::cout << "【数据与备份】\n";
    std::cout << "  8. 数据管理（班级 / 学生 / 课程 / 学期 / 教师 / 成绩）\n";
    std::cout << " 10. 批量导入导出（成绩 TXT / 五类数据 TXT）\n";
    std::cout << " 12. 数据备份与恢复\n";
    std::cout << "【统计、筛选与审计】\n";
    std::cout << "  9. 多班级横向对比\n";
    std::cout << " 11. 多条件组合筛选（多列排序）\n";
    std::cout << "  7. 操作日志（检索 / 导出 / 清空）\n";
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
    case 12:
        return handleBackups();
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
    std::cout << "  1. 全部账号\n  2. 学生账号\n  3. 教师账号\n  4. 管理员账号\n"
              << "  0. 返回\n";
    if (!readIntInRange("请选择筛选（0 返回）: ", 0, 4, filter))
        return true;
    if (filter == 0)
    {
        skipNextPause_ = true;
        return true;
    }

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
    int mode = 0;
    std::cout << "  1. 新建单个账号\n"
              << "  2. 批量初始化尚未建号的学生/教师账号\n"
              << "  0. 返回\n";
    if (!readIntInRange("请选择方式: ", 0, 2, mode))
        return true;
    if (mode == 0)
    {
        skipNextPause_ = true;
        return true;
    }

    if (mode == 2)
    {
        std::string defaultPassword;
        if (!readPassword("统一初始密码（6-20 个字符）: ", defaultPassword))
            return true;
        int created = 0;
        Result result = accounts_.batchCreateMissingAccounts(
            user_, defaultPassword, created);
        std::cout << (result.success ? "" : "批量新建失败：") << result.message
                  << "\n";
        return true;
    }

    std::string username, password, linkId, displayName;
    if (!readLine("账号: ", username))
        return true;
    if (!readPassword("初始密码: ", password))
        return true;

    int roleChoice = 0;
    std::cout << "  1. 学生\n  2. 教师\n  3. 管理员\n  0. 返回\n";
    if (!readIntInRange("请选择角色（0 返回）: ", 0, 3, roleChoice))
        return true;
    if (roleChoice == 0)
    {
        skipNextPause_ = true;
        return true;
    }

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
    if (!readPassword("新密码: ", password))
        return true;

    Result result = accounts_.resetPassword(user_, username, password);
    std::cout << (result.success ? "" : "重置失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleToggleEnabled()
{
    std::string raw;
    if (!readLine("账号（支持逗号分隔多个账号批量操作）: ", raw))
        return true;
    std::vector<std::string> targets;
    std::istringstream iss(raw);
    std::string piece;
    while (std::getline(iss, piece, ','))
    {
        std::string name = trimText(piece);
        if (!name.empty())
            targets.push_back(name);
    }
    if (targets.empty())
    {
        std::cout << "账号不能为空。\n";
        return true;
    }

    int action = 0;
    std::cout << "  1. 启用\n  2. 禁用\n  0. 返回\n";
    if (!readIntInRange("请选择操作（0 返回）: ", 0, 2, action))
        return true;
    if (action == 0)
    {
        skipNextPause_ = true;
        return true;
    }

    Result result = Result::ok();
    if (targets.size() == 1)
    {
        result = accounts_.setAccountEnabled(user_, targets[0], action == 1);
    }
    else
    {
        int updated = 0;
        result = accounts_.batchSetAccountsEnabled(user_, targets, action == 1,
                                                   updated);
    }
    std::cout << (result.success ? "" : "操作失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleDelete()
{
    std::string raw;
    if (!readLine("要删除的账号（支持逗号分隔多个账号批量删除）: ", raw))
        return true;
    std::vector<std::string> targets;
    std::istringstream iss(raw);
    std::string piece;
    while (std::getline(iss, piece, ','))
    {
        std::string name = trimText(piece);
        if (!name.empty())
            targets.push_back(name);
    }
    if (targets.empty())
    {
        std::cout << "账号不能为空。\n";
        return true;
    }

    int confirm = 0;
    if (!readIntInRange("确认删除？1 确认 / 0 取消: ", 0, 1, confirm))
        return true;
    if (confirm != 1)
    {
        std::cout << "已取消。\n";
        return true;
    }

    Result result = Result::ok();
    if (targets.size() == 1)
    {
        result = accounts_.deleteAccount(user_, targets[0]);
    }
    else
    {
        int deleted = 0;
        result = accounts_.batchDeleteAccounts(user_, targets, deleted);
    }
    std::cout << (result.success ? "" : "删除失败：") << result.message << "\n";
    return true;
}

bool AdminSession::handleChangeOwnPassword()
{
    return UserSession::handlePasswordChange();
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
    std::cout << "  1. 检索日志\n  2. 清空日志（仅管理员）\n  0. 返回\n";
    if (!readIntInRange("请选择操作（0 返回）: ", 0, 2, action))
        return true;
    if (action == 0)
    {
        skipNextPause_ = true;
        return true;
    }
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
    while (true)
    {
        printHeader("数据管理");
        int choice = 0;
        std::cout << "  1. 班级\n  2. 学生\n  3. 课程\n  4. 学期\n"
                  << "  5. 教师\n  6. 成绩（录入/修改/删除/清空）\n  0. 返回主菜单\n";
        if (!readIntInRange("请选择数据类别: ", 0, 6, choice))
            return false;
        if (choice == 0)
        {
            skipNextPause_ = true;
            return true;
        }

        bool cont = true;
        if (choice == 1)
            cont = handleClassData();
        else if (choice == 2)
            cont = handleStudentData();
        else if (choice == 3)
            cont = handleSubjectData();
        else if (choice == 4)
            cont = handleExamData();
        else if (choice == 5)
            cont = handleTeacherData();
        else if (choice == 6)
            cont = handleScoreData();
        if (!cont)
            return false;
    }
}

bool AdminSession::handleClassData()
{
    while (true)
    {
        printHeader("班级数据管理");
        int action = 0;
        std::cout << "  1. 新增班级\n  2. 修改班级\n  3. 删除班级\n"
                  << "  4. 查看班级列表\n  0. 返回上级\n";
        if (!readIntInRange("请选择操作: ", 0, 4, action))
            return false;
        if (action == 0)
            return true;
        if (action == 4)
        {
            std::cout << padRight("编号", 12) << padRight("名称", 16)
                      << padRight("年级", 8) << "班主任\n";
            printRule('-');
            for (size_t i = 0; i < repo_.data().classes.size(); ++i)
            {
                const ClassGroup &c = repo_.data().classes[i];
                std::cout << padRight(c.getId(), 12)
                          << padRight(c.getName(), 16)
                          << padRight(std::to_string(c.getGrade()), 8)
                          << (c.getHeadTeacherId().empty()
                                  ? "—"
                                  : c.getHeadTeacherId())
                          << "\n";
            }
            continue;
        }

        std::string id, name, head;
        int grade = 0;

        if (action == 3)
        {
            if (!readLine("班级编号（0 取消）: ", id))
                return false;
            id = trimText(id);
            if (id == "0" || id.empty())
                continue;
            Result result = dataAdmin_.removeClass(user_, id);
            std::cout << (result.success ? "" : "删除失败：") << result.message
                      << "\n";
            continue;
        }

        if (!readLine("班级编号（0 取消）: ", id))
            return false;
        id = trimText(id);
        if (id == "0" || id.empty())
            continue;

        if (action == 2)
        {
            const ClassGroup *current = repo_.findClass(id);
            if (current == 0)
            {
                std::cout << "班级不存在：" << id << "\n";
                continue;
            }
            name = current->getName();
            grade = current->getGrade();
            head = current->getHeadTeacherId();
            if (!readKeepText("班级名称", name, name) ||
                !readKeepInt("年级", grade, grade) ||
                !readKeepText("班主任教师编号", head, head))
                return false;
        }
        else
        {
            if (!readLine("班级名称: ", name))
                return false;
            if (!readInt("年级: ", grade))
                return false;
            if (!readLine("班主任教师编号（可空）: ", head))
                return false;
        }

        ClassGroup item(id, trimText(name), grade, trimText(head));
        Result result = action == 2 ? dataAdmin_.updateClass(user_, item)
                                    : dataAdmin_.addClass(user_, item);
        std::cout << (result.success ? "" : "操作失败：") << result.message
                  << "\n";
    }
}

bool AdminSession::handleStudentData()
{
    while (true)
    {
        printHeader("学生数据管理");
        int action = 0;
        std::cout << "  1. 新增学生\n  2. 修改学生\n  3. 删除学生\n"
                  << "  4. 查看学生列表\n  0. 返回上级\n";
        if (!readIntInRange("请选择操作: ", 0, 4, action))
            return false;
        if (action == 0)
            return true;
        if (action == 4)
        {
            std::vector<const Student *> all;
            all.reserve(repo_.data().students.size());
            for (size_t i = 0; i < repo_.data().students.size(); ++i)
                all.push_back(&repo_.data().students[i]);
            printStudentList(all, "全部学生列表");
            continue;
        }

        std::string id;
        if (!readLine("学号（0 取消）: ", id))
            return false;
        id = trimText(id);
        if (id == "0" || id.empty())
            continue;

        if (action == 3)
        {
            Result result = dataAdmin_.removeStudent(user_, id);
            std::cout << (result.success ? "" : "删除失败：") << result.message
                      << "\n";
            continue;
        }

        std::string name, gender, classId, phone;
        int grade = 0;

        if (action == 2)
        {
            const Student *current = repo_.findStudent(id);
            if (current == 0)
            {
                std::cout << "学生不存在：" << id << "\n";
                continue;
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
                return false;
        }
        else
        {
            if (!readLine("姓名: ", name))
                return false;
            if (!readLine("性别: ", gender))
                return false;
            if (!readInt("年级: ", grade))
                return false;
            if (!readLine("班级编号: ", classId))
                return false;
            if (!readLine("联系电话: ", phone))
                return false;
        }

        Student item(id, trimText(name), trimText(gender), grade,
                     trimText(classId), trimText(phone));
        Result result = action == 2 ? dataAdmin_.updateStudent(user_, item)
                                    : dataAdmin_.addStudent(user_, item);
        std::cout << (result.success ? "" : "操作失败：") << result.message
                  << "\n";
    }
}

bool AdminSession::handleSubjectData()
{
    while (true)
    {
        printHeader("课程数据管理");
        int action = 0;
        std::cout << "  1. 新增课程\n  2. 修改课程\n  3. 删除课程\n"
                  << "  4. 查看课程列表\n  0. 返回上级\n";
        if (!readIntInRange("请选择操作: ", 0, 4, action))
            return false;
        if (action == 0)
            return true;
        if (action == 4)
        {
            std::cout << padRight("编号", 12) << padRight("名称", 18)
                      << padRight("满分", 8) << padRight("及格线", 8) << "学分\n";
            printRule('-');
            for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
            {
                const Subject &s = repo_.data().subjects[i];
                std::cout << padRight(s.getId(), 12)
                          << padRight(s.getName(), 18)
                          << padRight(std::to_string(s.getFullMark()), 8)
                          << padRight(std::to_string(s.getPassMark()), 8)
                          << s.getCredit() << "\n";
            }
            continue;
        }

        std::string id;
        if (!readLine("课程编号（0 取消）: ", id))
            return false;
        id = trimText(id);
        if (id == "0" || id.empty())
            continue;

        if (action == 3)
        {
            Result result = dataAdmin_.removeSubject(user_, id);
            std::cout << (result.success ? "" : "删除失败：") << result.message
                      << "\n";
            continue;
        }

        std::string name;
        int fullMark = 100;
        int passMark = 60;
        double credit = 1.0;
        std::string creditText;

        if (action == 2)
        {
            const Subject *current = repo_.findSubject(id);
            if (current == 0)
            {
                std::cout << "课程不存在：" << id << "\n";
                continue;
            }
            name = current->getName();
            fullMark = current->getFullMark();
            passMark = current->getPassMark();
            credit = current->getCredit();
            if (!readKeepText("课程名称", name, name) ||
                !readKeepInt("满分", fullMark, fullMark) ||
                !readKeepInt("及格线", passMark, passMark) ||
                !readKeepText("学分", formatFixed(credit, 1), creditText))
                return false;
            {
                std::istringstream iss(creditText);
                double value = 0.0;
                if (iss >> value && value > 0.0)
                    credit = value;
                else
                    std::cout << "学分非法，保留原值。\n";
            }
        }
        else
        {
            if (!readLine("课程名称: ", name))
                return false;
            if (!readInt("满分: ", fullMark))
                return false;
            if (!readInt("及格线: ", passMark))
                return false;
            if (!readLine("学分（如 3 或 3.5，回车默认 1.0）: ", creditText))
                return false;
            creditText = trimText(creditText);
            if (!creditText.empty())
            {
                std::istringstream iss(creditText);
                double value = 0.0;
                if (!(iss >> value) || value <= 0.0)
                {
                    std::cout << "学分非法。\n";
                    continue;
                }
                credit = value;
            }
        }

        Subject item(id, trimText(name), fullMark, passMark, credit);
        Result result = action == 2 ? dataAdmin_.updateSubject(user_, item)
                                    : dataAdmin_.addSubject(user_, item);
        std::cout << (result.success ? "" : "操作失败：") << result.message
                  << "\n";
    }
}

bool AdminSession::handleExamData()
{
    while (true)
    {
        printHeader("学期数据管理");
        int action = 0;
        std::cout << "  1. 新增学期\n  2. 修改学期\n  3. 删除学期\n"
                  << "  4. 查看学期成绩列表\n  0. 返回上级\n";
        if (!readIntInRange("请选择操作: ", 0, 4, action))
            return false;
        if (action == 0)
            return true;
        if (action == 4)
        {
            std::cout << padRight("编号", 12) << padRight("日期", 14)
                      << padRight("名称", 32) << "课程\n";
            printRule('-');
            for (size_t i = 0; i < repo_.data().exams.size(); ++i)
            {
                const Exam &e = repo_.data().exams[i];
                std::ostringstream subs;
                for (size_t k = 0; k < e.getSubjectIds().size(); ++k)
                    subs << (k > 0 ? "," : "") << e.getSubjectIds()[k];
                std::cout << padRight(e.getId(), 12) << padRight(e.getDate(), 14)
                          << padRight(e.getName(), 32) << subs.str() << "\n";
            }
            continue;
        }

        std::string id;
        if (!readLine("学期编号（0 取消）: ", id))
            return false;
        id = trimText(id);
        if (id == "0" || id.empty())
            continue;

        if (action == 3)
        {
            Result result = dataAdmin_.removeExam(user_, id);
            std::cout << (result.success ? "" : "删除失败：") << result.message
                      << "\n";
            continue;
        }

        std::string name, date, subjectText;

        if (action == 2)
        {
            const Exam *current = repo_.findExam(id);
            if (current == 0)
            {
                std::cout << "学期不存在：" << id << "\n";
                continue;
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
            if (!readKeepText("学期名称", name, name) ||
                !readKeepText("学期日期 yyyy-MM-dd", date, date) ||
                !readKeepText("课程编号列表（逗号分隔）", subjectText,
                              subjectText))
                return false;
        }
        else
        {
            if (!readLine("学期名称: ", name))
                return false;
            if (!readLine("学期日期 yyyy-MM-dd: ", date))
                return false;
            if (!readLine("课程编号列表（逗号分隔）: ", subjectText))
                return false;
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
        Result result = action == 2 ? dataAdmin_.updateExam(user_, item)
                                    : dataAdmin_.addExam(user_, item);
        std::cout << (result.success ? "" : "操作失败：") << result.message
                  << "\n";
    }
}

bool AdminSession::handleTeacherData()
{
    while (true)
    {
        printHeader("教师数据管理");
        int action = 0;
        std::cout << "  1. 新增教师\n  2. 修改教师\n  3. 删除教师\n"
                  << "  4. 查看教师列表\n  0. 返回上级\n";
        if (!readIntInRange("请选择操作: ", 0, 4, action))
            return false;
        if (action == 0)
            return true;
        if (action == 4)
        {
            std::cout << padRight("编号", 12) << padRight("姓名", 14)
                      << "任教班级\n";
            printRule('-');
            for (size_t i = 0; i < repo_.data().teachers.size(); ++i)
            {
                const Teacher &t = repo_.data().teachers[i];
                std::ostringstream cls;
                for (size_t k = 0; k < t.getClassIds().size(); ++k)
                    cls << (k > 0 ? "," : "") << t.getClassIds()[k];
                std::cout << padRight(t.getId(), 12) << padRight(t.getName(), 14)
                          << cls.str() << "\n";
            }
            continue;
        }

        std::string id;
        if (!readLine("教师编号（0 取消）: ", id))
            return false;
        id = trimText(id);
        if (id == "0" || id.empty())
            continue;

        if (action == 3)
        {
            Result result = dataAdmin_.removeTeacher(user_, id);
            std::cout << (result.success ? "" : "删除失败：") << result.message
                      << "\n";
            continue;
        }

        std::string name, classText;
        if (action == 2)
        {
            const Teacher *current = repo_.findTeacher(id);
            if (current == 0)
            {
                std::cout << "教师不存在：" << id << "\n";
                continue;
            }
            name = current->getName();
            for (size_t i = 0; i < current->getClassIds().size(); ++i)
                classText += (i > 0 ? "," : "") + current->getClassIds()[i];
            if (!readKeepText("教师姓名", name, name) ||
                !readKeepText("任教班级列表（逗号分隔）", classText, classText))
                return false;
        }
        else
        {
            if (!readLine("教师姓名: ", name))
                return false;
            if (!readLine("任教班级列表（逗号分隔）: ", classText))
                return false;
        }

        std::vector<std::string> classIds;
        std::istringstream iss(classText);
        std::string piece;
        while (std::getline(iss, piece, ','))
        {
            piece = trimText(piece);
            if (!piece.empty())
                classIds.push_back(piece);
        }

        Teacher item(id, trimText(name), classIds);
        Result result = action == 2 ? dataAdmin_.updateTeacher(user_, item)
                                    : dataAdmin_.addTeacher(user_, item);
        std::cout << (result.success ? "" : "操作失败：") << result.message
                  << "\n";
    }
}

bool AdminSession::handleScoreData()
{
    while (true)
    {
        printHeader("成绩数据管理");
        int action = 0;
        std::cout << "  1. 连续录入 / 修正单科成绩\n"
                  << "  2. 删除单条成绩记录\n"
                  << "  3. 清空指定学生全部成绩（清理无效数据）\n"
                  << "  0. 返回上级\n";
        if (!readIntInRange("请选择操作: ", 0, 3, action))
            return false;
        if (action == 0)
            return true;

        if (action == 3)
        {
            std::string studentId;
            if (!readLine("学号（0 取消）: ", studentId))
                return false;
            studentId = trimText(studentId);
            if (studentId == "0" || studentId.empty())
                continue;
            int confirm = 0;
            if (!readIntInRange("确认清空该生全部成绩？1 确认 / 0 取消: ", 0, 1,
                                confirm))
                return false;
            if (confirm != 1)
            {
                std::cout << "已取消。\n";
                continue;
            }
            int removed = 0;
            Result result =
                dataAdmin_.clearStudentScores(user_, studentId, removed);
            std::cout << (result.success ? "" : "操作失败：") << result.message
                      << "\n";
            continue;
        }

        std::string classId, examId, subjectId;
        if (!chooseClass(classId) || !chooseAnySubject(subjectId) ||
            !chooseExamForSubject(subjectId, "选择学期", examId))
            continue;

        while (true)
        {
            printRoster(classId, examId, subjectId);
            std::string studentId;
            if (!chooseStudent(classId, studentId, false))
                break;

            if (action == 2)
            {
                Result result =
                    dataAdmin_.removeScore(user_, studentId, examId, subjectId);
                std::cout << (result.success ? "" : "删除失败：")
                          << result.message << "\n";
                continue;
            }

            int score = 0;
            if (!readInt("新成绩（0-100，-1 表示标记缺考，-2 跳过本次）: ",
                         score))
                return false;
            if (score == -2)
                continue;
            Result result =
                score == -1
                    ? grades_.setAbsent(user_, classId, examId, studentId,
                                        subjectId, true)
                    : grades_.setScore(user_, classId, examId, studentId,
                                       subjectId, score);
            std::cout << (result.success ? "" : "保存失败：") << result.message
                      << "\n";
        }
    }
}

bool AdminSession::handleCompare()
{
    std::string examId, subjectId;
    if (!chooseAnySubject(subjectId))
        return true;
    if (!chooseExamForSubject(subjectId, "选择学期", examId))
        return true;

    std::vector<ClassCompareRow> rows;
    Result result = compare_.compareClasses(user_, examId, subjectId,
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
    std::cout << "共 " << rows.size() << " 个班级，按平均分降序。\n";
    return true;
}

bool AdminSession::handleBatch()
{
    int action = 0;
    std::cout << "  1. 批量导入成绩（TXT）\n";
    std::cout << "  2. 批量导出五类数据（TXT）\n";
    std::cout << "  0. 返回\n";
    if (!readIntInRange("请选择操作: ", 0, 2, action))
        return true;
    if (action == 0)
    {
        skipNextPause_ = true;
        return true;
    }

    if (action == 1)
    {
        std::string path, defaultExam;
        if (!readLine("导入文件路径: ", path))
            return true;
        if (!readLine("默认学期编号（3 列文件必填，4/5 列可留空）: ", defaultExam))
            return true;
        int count = 0;
        std::string report;
        Result result = importer_.importScores(user_, trimText(path),
                                               trimText(defaultExam), count,
                                               report);
        if (result.success)
            std::cout << report << "\n";
        else
            std::cout << "导入失败：" << result.message << "\n";
        return true;
    }

    std::string examId;
    if (!chooseExam(examId))
        return true;
    std::vector<std::string> paths;
    Result result = batchExports_.exportAll(user_, examId, paths);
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
    ScreenFilter filter;
    std::string input;

    printAvailableFilterHints();
    if (!readLine("班级编号（空=全部）: ", input))
        return true;
    if (!trimText(input).empty())
        filter.classIds.push_back(trimText(input));
    if (!readLine("课程编号（空=全部）: ", input))
        return true;
    if (!trimText(input).empty())
        filter.subjectIds.push_back(trimText(input));
    if (!readLine("学期编号（空=全部）: ", input))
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
    if (!readLine("排序字段 1学号 2姓名 3班级 4课程 5分数 6学期，可逗号多列（空=默认）: ",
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
              << padRight("班级", 14) << padRight("学期", 12)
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
    if (keys.empty())
    {
        std::cout << "排序：默认（班级 → 学号 → 学期 → 课程）\n";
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
    std::string path = dir + "/筛选结果_" + formatNowStamp() + ".txt";
    Result exported = screen_.exportRows(user_, rows, path);
    std::cout << (exported.success ? "" : "导出失败：") << exported.message
              << "\n";
    return true;
}

bool AdminSession::handleBackups()
{
    while (true)
    {
        printHeader("数据备份与恢复");
        int action = 0;
        std::cout << "  1. 立即备份系统全部数据（" << backups_.backupDir()
                  << "）\n"
                  << "  2. 查看已有备份并恢复\n"
                  << "  0. 返回主菜单\n";
        if (!readIntInRange("请选择操作: ", 0, 2, action))
            return false;
        if (action == 0)
        {
            skipNextPause_ = true;
            return true;
        }

        if (action == 1)
        {
            std::string outPath;
            Result result = backups_.createBackup(user_, outPath);
            std::cout << (result.success ? "" : "备份失败：") << result.message
                      << "\n";
            continue;
        }

        std::vector<BackupInfo> list;
        Result listed = backups_.listBackups(user_, list);
        if (!listed.success)
        {
            std::cout << "读取备份列表失败：" << listed.message << "\n";
            continue;
        }
        if (list.empty())
        {
            std::cout << "当前没有任何备份目录。\n";
            continue;
        }

        std::cout << "\n可用备份：\n";
        for (size_t i = 0; i < list.size(); ++i)
            std::cout << "  " << (i + 1) << ". " << list[i].name << "（"
                      << list[i].path << "）\n";

        int pick = 0;
        if (!readIntInRange("请选择要恢复的备份序号（0 取消）: ", 0,
                            static_cast<int>(list.size()), pick))
            return false;
        if (pick == 0)
            continue;

        int confirm = 0;
        if (!readIntInRange("确认用该备份覆盖当前数据？1 确认 / 0 取消: ", 0, 1,
                            confirm))
            return false;
        if (confirm != 1)
        {
            std::cout << "已取消恢复。\n";
            continue;
        }

        Result restored = backups_.restoreBackup(
            user_, list[static_cast<size_t>(pick - 1)].path);
        std::cout << (restored.success ? "" : "恢复失败：") << restored.message
                  << "\n";
    }
}

} // namespace gradehub
