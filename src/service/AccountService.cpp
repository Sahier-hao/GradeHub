// ============================================================
//  AccountService.cpp
// ============================================================

#include "AccountService.h"

#include "../core/TextUtil.h"

namespace gradehub
{

Result AccountService::requireAdmin(const SessionUser &actor) const
{
    if (!actor.isAdmin())
        return Result::fail("越权：仅超级管理员可以管理账号");
    return Result::ok();
}

Result AccountService::commit(const std::vector<Account> &snapshot,
                              const std::string &okMessage)
{
    std::string error;
    if (!repo_.save(error))
    {
        repo_.data().accounts = snapshot; // 保存失败回滚内存，与 GradeService 一致
        return Result::fail("保存失败，账号改动已回滚：" + error);
    }
    return Result::ok(okMessage);
}

Account *AccountService::findMutable(const std::string &username)
{
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        if (repo_.data().accounts[i].getUsername() == username)
            return &repo_.data().accounts[i];
    }
    return 0;
}

int AccountService::enabledAdminCount() const
{
    int count = 0;
    const std::vector<Account> &list = repo_.data().accounts;
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (list[i].getRole() == Role::Admin && list[i].getEnabled())
            ++count;
    }
    return count;
}

bool AccountService::isReferenced(const Account &account,
                                  std::string &reason) const
{
    if (account.getRole() == Role::Student &&
        repo_.findStudent(account.getLinkId()) != 0)
    {
        reason = "该账号绑定了学生 " + account.getLinkId() + "，请改为禁用";
        return true;
    }
    if (account.getRole() == Role::Teacher &&
        repo_.findTeacher(account.getLinkId()) != 0)
    {
        reason = "该账号绑定了教师 " + account.getLinkId() + "，请改为禁用";
        return true;
    }
    return false;
}

Result AccountService::createAccount(const SessionUser &actor,
                                     const Account &account)
{
    Result guard = requireAdmin(actor);
    if (!guard.success)
        return guard;

    std::string username = trimText(account.getUsername());
    if (username.empty())
        return Result::fail("账号不能为空");
    if (username.find_first_of(" \t") != std::string::npos)
        return Result::fail("账号不能包含空格或制表符");
    if (account.getPassword().empty())
        return Result::fail("初始密码不能为空");
    if (repo_.findAccount(username) != 0)
        return Result::fail("账号已存在：" + username);

    Account candidate(username, account.getPassword(), account.getRole(),
                      trimText(account.getLinkId()),
                      trimText(account.getDisplayName()), true);

    if (candidate.getRole() == Role::Student)
    {
        if (repo_.findStudent(candidate.getLinkId()) == 0)
            return Result::fail("学生账号必须绑定已存在的学号：" +
                                candidate.getLinkId());
    }
    else if (candidate.getRole() == Role::Teacher)
    {
        if (repo_.findTeacher(candidate.getLinkId()) == 0)
            return Result::fail("教师账号必须绑定已存在的教师编号：" +
                                candidate.getLinkId());
    }
    else if (!candidate.getLinkId().empty())
    {
        return Result::fail("管理员账号不绑定学号或教师编号");
    }

    std::vector<Account> snapshot = repo_.data().accounts;
    repo_.data().accounts.push_back(candidate);

    std::string message = "已新建账号：" + username + "（" +
                          roleToToken(candidate.getRole()) + "）";
    return commit(snapshot, message);
}

Result AccountService::resetPassword(const SessionUser &actor,
                                     const std::string &username,
                                     const std::string &newPassword)
{
    Result guard = requireAdmin(actor);
    if (!guard.success)
        return guard;

    std::string name = trimText(username);
    Account *target = findMutable(name);
    if (target == 0)
        return Result::fail("账号不存在：" + name);
    if (newPassword.empty())
        return Result::fail("新密码不能为空");

    std::vector<Account> snapshot = repo_.data().accounts;
    target->setPassword(newPassword);
    return commit(snapshot, "已重置密码：" + name);
}

Result AccountService::setAccountEnabled(const SessionUser &actor,
                                         const std::string &username,
                                         bool enabled)
{
    Result guard = requireAdmin(actor);
    if (!guard.success)
        return guard;

    std::string name = trimText(username);
    Account *target = findMutable(name);
    if (target == 0)
        return Result::fail("账号不存在：" + name);

    if (!enabled)
    {
        if (name == actor.username)
            return Result::fail("不能禁用当前登录的账号");
        if (target->getRole() == Role::Admin && enabledAdminCount() <= 1)
            return Result::fail("至少要保留一个启用的管理员账号");
    }

    std::vector<Account> snapshot = repo_.data().accounts;
    target->setEnabled(enabled);
    return commit(snapshot, (enabled ? "已启用账号：" : "已禁用账号：") + name);
}

Result AccountService::deleteAccount(const SessionUser &actor,
                                     const std::string &username)
{
    Result guard = requireAdmin(actor);
    if (!guard.success)
        return guard;

    std::string name = trimText(username);
    if (name == actor.username)
        return Result::fail("不能删除当前登录的账号");

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        if (repo_.data().accounts[i].getUsername() == name)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("账号不存在：" + name);

    std::string reason;
    if (isReferenced(repo_.data().accounts[index], reason))
        return Result::fail("拒绝删除：" + reason);

    if (repo_.data().accounts[index].getRole() == Role::Admin &&
        enabledAdminCount() <= 1 && repo_.data().accounts[index].getEnabled())
        return Result::fail("至少要保留一个启用的管理员账号");

    std::vector<Account> snapshot = repo_.data().accounts;
    repo_.data().accounts.erase(
        repo_.data().accounts.begin() + static_cast<long>(index));
    return commit(snapshot, "已删除账号：" + name);
}

Result AccountService::changeOwnPassword(const SessionUser &actor,
                                         const std::string &oldPassword,
                                         const std::string &newPassword)
{
    Account *target = findMutable(actor.username);
    if (target == 0)
        return Result::fail("账号不存在：" + actor.username);
    if (target->getPassword() != oldPassword)
        return Result::fail("原密码错误");
    if (newPassword.empty())
        return Result::fail("新密码不能为空");
    if (newPassword == oldPassword)
        return Result::fail("新密码不能与原密码相同");

    std::vector<Account> snapshot = repo_.data().accounts;
    target->setPassword(newPassword);
    return commit(snapshot, "密码已修改");
}

Result AccountService::listAccounts(const SessionUser &actor, bool filterByRole,
                                    Role role,
                                    std::vector<const Account *> &out) const
{
    out.clear();
    Result guard = requireAdmin(actor);
    if (!guard.success)
        return guard;

    const std::vector<Account> &list = repo_.data().accounts;
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (filterByRole && list[i].getRole() != role)
            continue;
        out.push_back(&list[i]);
    }
    return Result::ok();
}

} // namespace gradehub
