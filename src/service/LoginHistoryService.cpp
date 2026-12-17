// ============================================================
//  LoginHistoryService.cpp
//  说明：登录记录采用 UTF-8 制表符分隔文本，字段依次为：
//        时间 / 账号 / 角色 / 绑定编号 / 显示名。
//        首次建档写入 UTF-8 BOM，后续以追加方式写入单行，避免全量重写；
//        当注入了统一 LogService 时可自动合并检索本人成功登录记录。
// ============================================================

#include "LoginHistoryService.h"

#include "../core/FileIO.h"
#include "../core/TextUtil.h"

#include <sstream>

namespace gradehub
{

LoginHistoryService::LoginHistoryService(const std::string &logDir,
                                         const LogService *auditLogs)
    : logDir_(logDir), auditLogs_(auditLogs)
{
    if (logDir_.empty())
        logDir_ = "logs";
    while (logDir_.size() > 1 &&
           (logDir_[logDir_.size() - 1] == '/' ||
            logDir_[logDir_.size() - 1] == '\\'))
        logDir_.erase(logDir_.size() - 1);
}

std::string LoginHistoryService::logPath() const
{
    return logDir_ + "/login-history.txt";
}

Result LoginHistoryService::recordLogin(const SessionUser &user) const
{
    std::string error;
    if (!fileio::ensureDirectory(logDir_, error))
        return Result::fail("无法创建登录记录目录：" + error);

    std::ostringstream line;
    line << formatNowReadable() << '\t' << sanitizeTsvField(user.username)
         << '\t' << sanitizeTsvField(roleToChinese(user.role)) << '\t'
         << sanitizeTsvField(user.linkId) << '\t'
         << sanitizeTsvField(user.displayName) << '\n';

    const std::string path = logPath();
    if (!fileio::pathExists(path))
    {
        if (!fileio::writeFile(path, utf8Bom() + line.str(), error))
            return Result::fail("写入登录记录失败：" + error);
    }
    else
    {
        if (!fileio::appendFile(path, line.str(), error))
            return Result::fail("追加登录记录失败：" + error);
    }
    return Result::ok();
}

Result LoginHistoryService::recent(
    const SessionUser &user, int limit, std::vector<LoginHistoryEntry> &out) const
{
    out.clear();
    if (limit <= 0)
        return Result::fail("查询条数必须大于 0");

    // 1. 先读取独立登录记录文件（兼容直接调用 recordLogin 的场景与历史数据）
    std::string content;
    std::string error;
    if (!fileio::readFile(logPath(), content, error))
        return Result::fail("读取登录记录失败：" + error);
    if (hasUtf8Bom(content))
        content.erase(0, 3);

    std::istringstream input(content);
    std::string line;
    while (std::getline(input, line))
    {
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        std::vector<std::string> fields = splitTsvLine(line);
        if (fields.size() < 5 || fields[1] != user.username)
            continue;

        LoginHistoryEntry entry;
        entry.time = fields[0];
        entry.role = fields[2];
        entry.displayName = fields[4];
        out.push_back(entry);
    }

    // 2. 若未单独写 login-history.txt 且绑定了统一 LogService，直接投影本人登录日志
    if (out.empty() && auditLogs_ != 0)
    {
        LogFilter filter;
        filter.action = "登录";
        std::vector<LogEntry> logRows;
        Result queried = auditLogs_->query(user, filter, logRows);
        if (!queried.success)
            return queried;

        const std::string roleLabel = roleToChinese(user.role);
        for (size_t i = 0; i < logRows.size(); ++i)
        {
            if (logRows[i].username != user.username ||
                logRows[i].action != "登录" ||
                logRows[i].result != "成功")
                continue;

            LoginHistoryEntry entry;
            entry.time = logRows[i].time;
            entry.role = roleLabel;
            entry.displayName = user.displayName;
            out.push_back(entry);
        }
    }

    if (out.size() > static_cast<size_t>(limit))
    {
        out.erase(out.begin(),
                  out.begin() + static_cast<long>(out.size() -
                                                  static_cast<size_t>(limit)));
    }
    return Result::ok();
}

} // namespace gradehub
