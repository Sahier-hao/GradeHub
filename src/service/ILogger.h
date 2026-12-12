// ============================================================
//  ILogger.h
//  说明：（四）3 操作日志的抽象接口。服务层只依赖这个接口记录行为，
//        具体落盘由 LogService 实现，测试可以换成内存实现。
// ============================================================

#ifndef GRADEHUB_SERVICE_ILOGGER_H
#define GRADEHUB_SERVICE_ILOGGER_H

#include <string>

namespace gradehub
{

class ILogger
{
public:
    virtual ~ILogger() {}

    // 记录一条操作。role 用文本（student/teacher/admin/-），失败登录时用 "-"。
    // 约定：绝不传入密码明文。
    virtual void record(const std::string &username, const std::string &role,
                        const std::string &action, const std::string &target,
                        const std::string &result,
                        const std::string &detail) const = 0;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_ILOGGER_H
