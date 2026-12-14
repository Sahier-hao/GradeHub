// ============================================================
//  AuthService.h
//  说明：账号密码登录与学生/教师自改密码。账号由管理员统一创建，
//        本模块不提供注册或重置他人密码。
// ============================================================

#ifndef GRADEHUB_SERVICE_AUTHSERVICE_H
#define GRADEHUB_SERVICE_AUTHSERVICE_H

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

class AuthService
{
public:
    explicit AuthService(Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    // 成功时 account 指向仓库中的账号对象；失败时 message 为统一提示。
    Result login(const std::string &username, const std::string &password,
                 const Account *&account) const;

    // 学生/教师只允许修改自己的密码；保存失败时恢复原密码。
    Result changePassword(const SessionUser &user, const std::string &oldPassword,
                          const std::string &newPassword);

private:
    Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_AUTHSERVICE_H
