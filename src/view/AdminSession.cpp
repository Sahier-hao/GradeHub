// ============================================================
//  AdminSession.cpp
// ============================================================

#include "AdminSession.h"

#include <iostream>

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
    std::cout << "  1. 账号列表（全部 / 按角色）\n";
    std::cout << "  2. 新建账号\n";
    std::cout << "  3. 重置账号密码\n";
    std::cout << "  4. 启用 / 禁用账号\n";
    std::cout << "  5. 删除账号\n";
    std::cout << "  6. 修改本人密码\n";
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

    std::string path = LogService::exportPathFor("操作日志");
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

} // namespace gradehub
