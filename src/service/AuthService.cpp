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
        return Result::fail("账号不能为空");
    if (password.empty())
        return Result::fail("密码不能为空");

    const Account *found = repo_.findAccount(name);
    // 账号不存在、密码错误、账号被禁用使用同一提示，避免泄露账号状态。
    if (found == 0 || found->getPassword() != password || !found->getEnabled())
        return Result::fail("账号或密码错误");

    account = found;
    return Result::ok("登录成功");
}

} // namespace gradehub
