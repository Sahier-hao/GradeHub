// ============================================================
//  LoginHistoryService.h
//  说明：（一）1 学生查看个人登录记录。支持两种数据源：
//        1. 绑定 LogService 时直接复用统一操作日志中的本人登录记录，避免双写；
//        2. 独立使用时采用追加写（O(1) append）维护带 UTF-8 BOM 的登录历史文件。
// ============================================================

#ifndef GRADEHUB_SERVICE_LOGINHISTORYSERVICE_H
#define GRADEHUB_SERVICE_LOGINHISTORYSERVICE_H

#include <string>
#include <vector>

#include "../core/Result.h"
#include "LogService.h"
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
    explicit LoginHistoryService(const std::string &logDir,
                                 const LogService *auditLogs = 0);

    Result recordLogin(const SessionUser &user) const;
    Result recent(const SessionUser &user, int limit,
                  std::vector<LoginHistoryEntry> &out) const;

private:
    std::string logPath() const;

    std::string logDir_;
    const LogService *auditLogs_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_LOGINHISTORYSERVICE_H
