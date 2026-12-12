// ============================================================
//  AuthService.cpp
// ============================================================

#include "AuthService.h"

#include "../core/TextUtil.h"

namespace gradehub
{

Result AuthService::login(const std::string &username,
                          const std::string &password,
                          const Account *&account) const
{
    account = 0;

    std::string name = trimText(username);
    if (name.empty())
    {
        if (logger_ != 0)
            logger_->record(name, "-", "登录", "-", "失败", "账号不能为空");
        return Result::fail("账号不能为空");
    }
    if (password.empty())
    {
        if (logger_ != 0)
            logger_->record(name, "-", "登录", "-", "失败", "密码不能为空");
        return Result::fail("密码不能为空");
    }

    const Account *found = repo_.findAccount(name);
    // 账号不存在、密码错误、账号被禁用使用同一提示，避免泄露账号状态。
    if (found == 0 || found->getPassword() != password || !found->getEnabled())
    {
        if (logger_ != 0)
            logger_->record(name, "-", "登录", "-", "失败", "账号或密码错误");
        return Result::fail("账号或密码错误");
    }

    if (logger_ != 0)
        logger_->record(found->getUsername(), roleToToken(found->getRole()),
                        "登录", "-", "成功", "");

    account = found;
    return Result::ok("登录成功");
}

} // namespace gradehub
