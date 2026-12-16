// ============================================================
//  LogService.h
//  说明：（四）3 全流程操作日志。日志写在独立 logs/ 目录，按天分文件，
//        TSV 七列：时间、账号、角色、动作、对象、结果、备注。
//        检索按角色收敛：管理员全量、教师只看自己、学生只看自己的登录记录。
// ============================================================

#ifndef GRADEHUB_SERVICE_LOGSERVICE_H
#define GRADEHUB_SERVICE_LOGSERVICE_H

#include <string>
#include <vector>

#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

struct LogEntry
{
    std::string time;
    std::string username;
    std::string role;
    std::string action;
    std::string target;
    std::string result;
    std::string detail;
};

struct LogFilter
{
    std::string fromDate; // yyyy-MM-dd，空表示不限
    std::string toDate;
    std::string action;   // 动作关键字，精确匹配，空表示不限
    std::string keyword;  // 账号/对象/备注模糊匹配
};

class LogService : public ILogger
{
public:
    explicit LogService(const std::string &logDir, const std::string &exportDir = "exports")
        : logDir_(logDir), exportDir_(exportDir) {}

    // 追加写一条日志。日志失败不影响主流程，失败原因记在 lastError()。
    virtual void record(const std::string &username, const std::string &role,
                        const std::string &action, const std::string &target,
                        const std::string &result,
                        const std::string &detail) const;

    // 检索：管理员全量，教师只看自己，学生只看自己的登录记录。
    Result query(const SessionUser &actor, const LogFilter &filter,
                 std::vector<LogEntry> &out) const;

    // 导出：学生拒绝；教师只能导出自己的记录；管理员可导出全量。
    Result exportRows(const SessionUser &actor,
                      const std::vector<LogEntry> &rows,
                      const std::string &path) const;

    // 权限化清空：仅管理员；清空后写入一条“清空日志”自身记录。
    Result clear(const SessionUser &actor);

    std::string dir() const { return logDir_; }
    // 日志导出所在的分类根目录，供批量导出复用同一套分类存储约定。
    std::string exportDir() const { return exportDir_; }
    std::string lastError() const { return lastError_; }

    // 供界面层生成“按时间戳分类存储”的导出文件名。
    std::string exportPathFor(const std::string &type) const;

private:
    bool append(const LogEntry &entry, std::string &error) const;
    bool visibleTo(const SessionUser &actor, const LogEntry &entry) const;
    static std::string nowText();
    static std::string sanitize(const std::string &text);

    std::string logDir_;
    std::string exportDir_;
    mutable std::string lastError_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_LOGSERVICE_H
