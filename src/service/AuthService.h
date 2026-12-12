// ============================================================
//  AuthService.h
//  说明：账号密码登录。账号由管理员统一创建，本模块不提供注册。
// ============================================================

#ifndef GRADEHUB_SERVICE_AUTHSERVICE_H
#define GRADEHUB_SERVICE_AUTHSERVICE_H

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"

namespace gradehub
{

class AuthService
{
public:
    explicit AuthService(const Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    // 成功时 account 指向仓库中的账号对象；失败时 message 为统一提示。
    Result login(const std::string &username, const std::string &password,
                 const Account *&account) const;

private:
    const Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_AUTHSERVICE_H
