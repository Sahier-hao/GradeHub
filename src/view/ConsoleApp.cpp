// ============================================================
//  ConsoleApp.cpp
// ============================================================

#include "ConsoleApp.h"

#include <iostream>
#include <memory>

#include "AdminSession.h"
#include "ConsoleUtil.h"
#include "StudentSession.h"
#include "TeacherSession.h"

namespace gradehub
{

void ConsoleApp::run()
{
    while (true)
    {
        printRule();
        std::cout << "========== GradeHub 学生成绩管理系统 ==========\n";
        std::cout << "  1. 登录\n";
        std::cout << "  0. 退出\n";
        std::cout << "演示账号：学生 s20260013 / 123456；教师 t001 / 123456；"
                     "管理员 admin / 123456\n";

        int choice = 0;
        if (!readInt("请选择: ", choice))
            break;
        if (choice == 0)
            break;
        if (choice != 1)
        {
            std::cout << "无效选项。\n";
            continue;
        }
        loginAndRun();
    }
    std::cout << "再见。\n";
}

void ConsoleApp::loginAndRun()
{
    std::string username, password;
    if (!readLine("账号: ", username))
        return;
    if (!readPassword("密码: ", password))
        return;

    const Account *account = 0;
    Result result = ctx_.auth.login(username, password, account);
    if (!result.success)
    {
        std::cout << "登录失败：" << result.message << "\n";
        return;
    }

    // 登录成功已由 AuthService 统一记入 LogService，LoginHistoryService 直接投影查询，不再重复写第二份文件。
    SessionUser user(account->getUsername(), account->getRole(),
                     account->getLinkId(), account->getDisplayName());

    std::unique_ptr<UserSession> session;
    if (user.isAdmin())
    {
        session.reset(new AdminSession(user, ctx_));
    }
    else if (user.isStudent())
    {
        session.reset(new StudentSession(user, ctx_));
    }
    else if (user.isTeacher())
    {
        session.reset(new TeacherSession(user, ctx_));
    }
    else
    {
        std::cout << "未知角色，拒绝登录。\n";
        return;
    }

    session->run();
}

} // namespace gradehub
