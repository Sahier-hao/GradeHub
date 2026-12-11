// ============================================================
//  ConsoleApp.cpp
// ============================================================

#include "ConsoleApp.h"

#include <iostream>
#include <memory>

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
        std::cout << "演示账号：学生 s20260013 / 123456；教师 t001 / 123456\n";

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
    if (!readLine("密码: ", password))
        return;

    const Account *account = 0;
    Result result = auth_.login(username, password, account);
    if (!result.success)
    {
        std::cout << "登录失败：" << result.message << "\n";
        return;
    }

    SessionUser user(account->getUsername(), account->getRole(),
                     account->getLinkId(), account->getDisplayName());

    Result historyResult = loginHistory_.recordLogin(user);
    if (!historyResult.success)
        std::cout << "提示：登录记录写入失败：" << historyResult.message << "\n";

    if (user.isAdmin())
    {
        std::cout << "管理员模块暂未接入，"
                     "请使用学生或教师账号演示。\n";
        return;
    }

    std::unique_ptr<UserSession> session;
    if (user.isStudent())
    {
        session.reset(new StudentSession(user, repo_, grades_, rankings_, stats_,
                                         trends_, reports_, auth_, students_,
                                         academics_, exports_, loginHistory_));
    }
    else if (user.isTeacher())
    {
        session.reset(new TeacherSession(user, repo_, grades_, rankings_, stats_,
                                         trends_, reports_, auth_, students_,
                                         academics_, exports_, loginHistory_));
    }
    else
    {
        std::cout << "未知角色，拒绝登录。\n";
        return;
    }

    session->run();
}

} // namespace gradehub
