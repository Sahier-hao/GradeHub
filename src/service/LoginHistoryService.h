// ============================================================
//  LoginHistoryService.h
//  说明：（一）1 学生查看个人登录记录。登录成功后写入独立日志目录，
//        不记录密码；查询只返回当前账号自己的最近记录。
// ============================================================

#ifndef GRADEHUB_SERVICE_LOGINHISTORYSERVICE_H
#define GRADEHUB_SERVICE_LOGINHISTORYSERVICE_H

#include <string>
#include <vector>

#include "../core/Result.h"
#include "SessionUser.h"

namespace gradehub
{

struct LoginHistoryEntry
{
    std::string time;
    std::string role;
    std::string displayName;
};

class LoginHistoryService
{
public:
    explicit LoginHistoryService(const std::string &logDir);

    Result recordLogin(const SessionUser &user) const;
    Result recent(const SessionUser &user, int limit,
                  std::vector<LoginHistoryEntry> &out) const;

private:
    std::string logPath() const;

    std::string logDir_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_LOGINHISTORYSERVICE_H
