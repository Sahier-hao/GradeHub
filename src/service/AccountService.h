// ============================================================
//  AccountService.h
//  说明：（三）1 全局账号管理。批量新增、删除、禁用账号，重置密码，
//        并可修改本人密码。所有写操作都要求管理员身份，服务层校验，
//        不依赖界面层“当前选中了哪个账号”。
// ============================================================

#ifndef GRADEHUB_SERVICE_ACCOUNTSERVICE_H
#define GRADEHUB_SERVICE_ACCOUNTSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

class AccountService
{
public:
    explicit AccountService(Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    // 新建账号：用户名唯一，角色与绑定编号必须匹配（学生绑学号、教师绑教师
    // 编号、管理员不绑定），初始密码不能为空。
    Result createAccount(const SessionUser &actor, const Account &account);

    // 管理员重置任意账号密码。旧密码不需要提供，属于“初始化/重置”语义。
    Result resetPassword(const SessionUser &actor, const std::string &username,
                         const std::string &newPassword);

    // 启用/禁用账号。禁用只影响登录，不删除数据。
    Result setAccountEnabled(const SessionUser &actor,
                             const std::string &username, bool enabled);

    // 删除账号。被学生/教师引用的账号拒绝删除，只能禁用。
    Result deleteAccount(const SessionUser &actor, const std::string &username);

    // 批量初始化：为所有尚无登录账号的学生/教师创建默认账号（studentId -> s+id，teacherId -> id）。
    Result batchCreateMissingAccounts(const SessionUser &actor,
                                      const std::string &defaultPassword,
                                      int &createdCount);

    // 批量启用/禁用账号；整批校验通过后一次提交。
    Result batchSetAccountsEnabled(const SessionUser &actor,
                                   const std::vector<std::string> &usernames,
                                   bool enabled, int &updatedCount);

    // 批量删除账号；整批校验通过后一次提交。
    Result batchDeleteAccounts(const SessionUser &actor,
                               const std::vector<std::string> &usernames,
                               int &deletedCount);

    // 本人修改密码，需要校验旧密码（学生/教师/管理员的账号管理公共部分）。
    Result changeOwnPassword(const SessionUser &actor,
                             const std::string &oldPassword,
                             const std::string &newPassword);

    // 账号列表。管理员可查看全部；filterByRole 为 true 时只看指定角色。
    Result listAccounts(const SessionUser &actor, bool filterByRole, Role role,
                        std::vector<const Account *> &out) const;

private:
    Result requireAdmin(const SessionUser &actor, const std::string &action) const;
    Result commit(const std::vector<Account> &snapshot,
                  const std::string &okMessage);
    Account *findMutable(const std::string &username);
    int enabledAdminCount() const;
    bool isReferenced(const Account &account, std::string &reason) const;

    void logEvent(const SessionUser &actor, const std::string &action,
                  const std::string &target, const std::string &result,
                  const std::string &detail) const;

    Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_ACCOUNTSERVICE_H
