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

Result AuthService::changePassword(const SessionUser &user,
                                   const std::string &oldPassword,
                                   const std::string &newPassword)
{
    Account *account = repo_.findAccount(user.username);
    if (account == 0 || account->getRole() != user.role ||
        account->getLinkId() != user.linkId)
        return Result::fail("账号信息不存在或登录身份已失效");

    if (account->getPassword() != oldPassword)
        return Result::fail("原密码错误，密码未修改");
    if (newPassword.size() < 6 || newPassword.size() > 20)
        return Result::fail("新密码长度必须为 6-20 个字符");
    if (oldPassword == newPassword)
        return Result::fail("新密码不能与原密码相同");

    std::string snapshot = account->getPassword();
    account->setPassword(newPassword);

    std::string error;
    if (!repo_.save(error))
    {
        account->setPassword(snapshot);
        return Result::fail("保存失败，已保留原密码：" + error);
    }
    if (logger_)
        logger_->record(user.username, roleToToken(user.role), "修改密码", user.username, "成功", "");
    return Result::ok("密码修改成功");
}

} // namespace gradehub
