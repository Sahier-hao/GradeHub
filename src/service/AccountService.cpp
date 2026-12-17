// ============================================================
//  AccountService.cpp
// ============================================================

#include "AccountService.h"

#include <set>
#include <sstream>

#include "../core/TextUtil.h"

namespace gradehub
{

void AccountService::logEvent(const SessionUser &actor,
                              const std::string &action,
                              const std::string &target,
                              const std::string &result,
                              const std::string &detail) const
{
    if (logger_ == 0)
        return;
    logger_->record(actor.username, roleToToken(actor.role), action, target,
                    result, detail);
}

Result AccountService::requireAdmin(const SessionUser &actor,
                                    const std::string &action) const
{
    if (actor.isAdmin())
        return Result::ok();
    logEvent(actor, action, "-", "失败", "越权：非管理员");
    return Result::fail("越权：仅超级管理员可以管理账号");
}

Result AccountService::commit(const std::vector<Account> &snapshot,
                              const std::string &okMessage)
{
    std::string error;
    if (!repo_.save(error))
    {
        // 保存失败回滚内存，与 GradeService 的“失败不抛异常”约定一致。
        repo_.data().accounts = snapshot;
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
    Result guard = requireAdmin(actor, "新建账号");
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
    Result result = commit(snapshot, message);
    logEvent(actor, "新建账号", username, result.success ? "成功" : "失败",
             result.success ? roleToToken(candidate.getRole()) : result.message);
    return result;
}

Result AccountService::resetPassword(const SessionUser &actor,
                                     const std::string &username,
                                     const std::string &newPassword)
{
    Result guard = requireAdmin(actor, "重置密码");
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
    Result result = commit(snapshot, "已重置密码：" + name);
    logEvent(actor, "重置密码", name, result.success ? "成功" : "失败",
             result.success ? std::string() : result.message);
    return result;
}

Result AccountService::setAccountEnabled(const SessionUser &actor,
                                         const std::string &username,
                                         bool enabled)
{
    Result guard = requireAdmin(actor, enabled ? "启用账号" : "禁用账号");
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
    Result result =
        commit(snapshot, (enabled ? "已启用账号：" : "已禁用账号：") + name);
    logEvent(actor, enabled ? "启用账号" : "禁用账号", name,
             result.success ? "成功" : "失败",
             result.success ? std::string() : result.message);
    return result;
}

Result AccountService::deleteAccount(const SessionUser &actor,
                                     const std::string &username)
{
    Result guard = requireAdmin(actor, "删除账号");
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
    {
        logEvent(actor, "删除账号", name, "失败", reason);
        return Result::fail("拒绝删除：" + reason);
    }

    if (repo_.data().accounts[index].getRole() == Role::Admin &&
        repo_.data().accounts[index].getEnabled() && enabledAdminCount() <= 1)
        return Result::fail("至少要保留一个启用的管理员账号");

    std::vector<Account> snapshot = repo_.data().accounts;
    repo_.data().accounts.erase(
        repo_.data().accounts.begin() + static_cast<long>(index));
    Result result = commit(snapshot, "已删除账号：" + name);
    logEvent(actor, "删除账号", name, result.success ? "成功" : "失败",
             result.success ? std::string() : result.message);
    return result;
}

Result AccountService::batchCreateMissingAccounts(
    const SessionUser &actor, const std::string &defaultPassword,
    int &createdCount)
{
    createdCount = 0;
    Result guard = requireAdmin(actor, "批量新建账号");
    if (!guard.success)
        return guard;

    if (defaultPassword.size() < 6 || defaultPassword.size() > 20)
        return Result::fail("初始密码长度必须为 6-20 个字符");

    std::set<std::string> linkedStudents;
    std::set<std::string> linkedTeachers;
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        const Account &a = repo_.data().accounts[i];
        if (a.getRole() == Role::Student && !a.getLinkId().empty())
            linkedStudents.insert(a.getLinkId());
        else if (a.getRole() == Role::Teacher && !a.getLinkId().empty())
            linkedTeachers.insert(a.getLinkId());
    }

    std::vector<Account> snapshot = repo_.data().accounts;
    for (size_t i = 0; i < repo_.data().students.size(); ++i)
    {
        const Student &s = repo_.data().students[i];
        if (linkedStudents.find(s.getId()) != linkedStudents.end())
            continue;
        std::string username = "s" + s.getId();
        if (repo_.findAccount(username) != 0)
            continue;
        repo_.data().accounts.push_back(Account(username, defaultPassword,
                                                Role::Student, s.getId(),
                                                s.getName(), true));
        linkedStudents.insert(s.getId());
        ++createdCount;
    }

    for (size_t i = 0; i < repo_.data().teachers.size(); ++i)
    {
        const Teacher &t = repo_.data().teachers[i];
        if (linkedTeachers.find(t.getId()) != linkedTeachers.end())
            continue;
        std::string username = t.getId();
        if (repo_.findAccount(username) != 0)
            continue;
        repo_.data().accounts.push_back(Account(username, defaultPassword,
                                                Role::Teacher, t.getId(),
                                                t.getName(), true));
        linkedTeachers.insert(t.getId());
        ++createdCount;
    }

    if (createdCount == 0)
        return Result::ok("所有学生和教师均已有对应账号，无需新增");

    std::ostringstream oss;
    oss << "已批量创建 " << createdCount << " 个默认账号";
    Result result = commit(snapshot, oss.str());
    if (!result.success)
        createdCount = 0;
    logEvent(actor, "批量新建账号", "-", result.success ? "成功" : "失败",
             result.success ? oss.str() : result.message);
    return result;
}

Result AccountService::batchSetAccountsEnabled(
    const SessionUser &actor, const std::vector<std::string> &usernames,
    bool enabled, int &updatedCount)
{
    updatedCount = 0;
    const char *action = enabled ? "批量启用账号" : "批量禁用账号";
    Result guard = requireAdmin(actor, action);
    if (!guard.success)
        return guard;

    std::vector<std::string> targets;
    std::set<std::string> seen;
    for (size_t i = 0; i < usernames.size(); ++i)
    {
        std::string name = trimText(usernames[i]);
        if (name.empty() || seen.find(name) != seen.end())
            continue;
        seen.insert(name);
        targets.push_back(name);
    }
    if (targets.empty())
        return Result::fail("请至少指定一个账号");

    int disabledAdmins = 0;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        const Account *acc = repo_.findAccount(targets[i]);
        if (acc == 0)
            return Result::fail("账号不存在：" + targets[i]);
        if (!enabled)
        {
            if (targets[i] == actor.username)
                return Result::fail("不能禁用当前登录的账号：" + targets[i]);
            if (acc->getRole() == Role::Admin && acc->getEnabled())
                ++disabledAdmins;
        }
    }
    if (!enabled && enabledAdminCount() - disabledAdmins < 1)
        return Result::fail("至少要保留一个启用的管理员账号");

    std::vector<Account> snapshot = repo_.data().accounts;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        Account *acc = findMutable(targets[i]);
        if (acc != 0 && acc->getEnabled() != enabled)
        {
            acc->setEnabled(enabled);
            ++updatedCount;
        }
    }

    std::ostringstream oss;
    oss << (enabled ? "已批量启用 " : "已批量禁用 ") << updatedCount
        << " 个账号";
    Result result = commit(snapshot, oss.str());
    if (!result.success)
        updatedCount = 0;
    logEvent(actor, action, "-", result.success ? "成功" : "失败",
             result.success ? oss.str() : result.message);
    return result;
}

Result AccountService::batchDeleteAccounts(
    const SessionUser &actor, const std::vector<std::string> &usernames,
    int &deletedCount)
{
    deletedCount = 0;
    Result guard = requireAdmin(actor, "批量删除账号");
    if (!guard.success)
        return guard;

    std::vector<std::string> targets;
    std::set<std::string> seen;
    for (size_t i = 0; i < usernames.size(); ++i)
    {
        std::string name = trimText(usernames[i]);
        if (name.empty() || seen.find(name) != seen.end())
            continue;
        seen.insert(name);
        targets.push_back(name);
    }
    if (targets.empty())
        return Result::fail("请至少指定一个账号");

    int removedEnabledAdmins = 0;
    for (size_t i = 0; i < targets.size(); ++i)
    {
        const Account *acc = repo_.findAccount(targets[i]);
        if (acc == 0)
            return Result::fail("账号不存在：" + targets[i]);
        if (targets[i] == actor.username)
            return Result::fail("不能删除当前登录的账号：" + targets[i]);
        std::string reason;
        if (isReferenced(*acc, reason))
            return Result::fail("拒绝删除 " + targets[i] + "：" + reason);
        if (acc->getRole() == Role::Admin && acc->getEnabled())
            ++removedEnabledAdmins;
    }
    if (enabledAdminCount() - removedEnabledAdmins < 1)
        return Result::fail("至少要保留一个启用的管理员账号");

    std::vector<Account> snapshot = repo_.data().accounts;
    std::vector<Account> remaining;
    remaining.reserve(repo_.data().accounts.size());
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        const Account &a = repo_.data().accounts[i];
        if (seen.find(a.getUsername()) != seen.end())
            ++deletedCount;
        else
            remaining.push_back(a);
    }
    repo_.data().accounts.swap(remaining);

    std::ostringstream oss;
    oss << "已批量删除 " << deletedCount << " 个账号";
    Result result = commit(snapshot, oss.str());
    if (!result.success)
        deletedCount = 0;
    logEvent(actor, "批量删除账号", "-", result.success ? "成功" : "失败",
             result.success ? oss.str() : result.message);
    return result;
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
    if (newPassword.size() < 6 || newPassword.size() > 20)
        return Result::fail("新密码长度必须为 6-20 个字符");
    if (newPassword == oldPassword)
        return Result::fail("新密码不能与原密码相同");

    std::vector<Account> snapshot = repo_.data().accounts;
    target->setPassword(newPassword);
    // 不记录密码本身，只记录“谁改了自己的密码”。
    Result result = commit(snapshot, "密码已修改");
    logEvent(actor, "修改密码", actor.username,
             result.success ? "成功" : "失败",
             result.success ? std::string() : result.message);
    return result;
}

Result AccountService::listAccounts(const SessionUser &actor, bool filterByRole,
                                    Role role,
                                    std::vector<const Account *> &out) const
{
    out.clear();
    Result guard = requireAdmin(actor, "查看账号列表");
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
