// ============================================================
//  LogService.cpp
// ============================================================

#include "LogService.h"

#include <ctime>
#include <sstream>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"

namespace gradehub
{

namespace
{

std::vector<std::string> splitTab(const std::string &line)
{
    std::vector<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i)
    {
        if (line[i] == '\t')
        {
            fields.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(line[i]);
        }
    }
    fields.push_back(current);
    return fields;
}

bool parseLine(const std::string &line, LogEntry &entry)
{
    if (line.empty())
        return false;
    std::vector<std::string> fields = splitTab(line);
    if (fields.size() < 6)
        return false;
    entry.time = fields[0];
    entry.username = fields[1];
    entry.role = fields[2];
    entry.action = fields[3];
    entry.target = fields[4];
    entry.result = fields[5];
    entry.detail = fields.size() > 6 ? fields[6] : std::string();
    return true;
}

} // namespace

std::string LogService::nowText()
{
    std::time_t now = std::time(0);
    std::tm *local = std::localtime(&now);
    if (local == 0)
        return std::string();
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", local);
    return std::string(buffer);
}

std::string LogService::sanitize(const std::string &text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i] == '\t' || out[i] == '\r' || out[i] == '\n')
            out[i] = ' ';
    }
    return out;
}

std::string LogService::exportPathFor(const std::string &type) const
{
    std::time_t now = std::time(0);
    std::tm *local = std::localtime(&now);
    char stamp[32] = {0};
    if (local != 0)
        std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", local);
    return exportDir_ + "/" + type + "_" + std::string(stamp) + ".txt";
}

bool LogService::append(const LogEntry &entry, std::string &error) const
{
    if (!fileio::ensureDirectory(logDir_, error))
        return false;

    std::string date = entry.time.size() >= 10 ? entry.time.substr(0, 10)
                                               : std::string("unknown");
    std::string path = logDir_ + "/" + date + ".log";

    std::ostringstream oss;
    oss << sanitize(entry.time) << '\t' << sanitize(entry.username) << '\t'
        << sanitize(entry.role) << '\t' << sanitize(entry.action) << '\t'
        << sanitize(entry.target) << '\t' << sanitize(entry.result) << '\t'
        << sanitize(entry.detail) << '\n';
    return fileio::appendFile(path, oss.str(), error);
}

void LogService::record(const std::string &username, const std::string &role,
                        const std::string &action, const std::string &target,
                        const std::string &result,
                        const std::string &detail) const
{
    LogEntry entry;
    entry.time = nowText();
    entry.username = username;
    entry.role = role;
    entry.action = action;
    entry.target = target;
    entry.result = result;
    entry.detail = detail;

    std::string error;
    if (!append(entry, error))
        lastError_ = error;
}

bool LogService::visibleTo(const SessionUser &actor, const LogEntry &entry) const
{
    if (actor.isAdmin())
        return true;
    if (entry.username != actor.username)
        return false;
    if (actor.isStudent())
        return entry.action == "登录";
    return actor.isTeacher();
}

Result LogService::query(const SessionUser &actor, const LogFilter &filter,
                         std::vector<LogEntry> &out) const
{
    out.clear();
    if (!actor.isAdmin() && !actor.isTeacher() && !actor.isStudent())
        return Result::fail("越权：未知角色不能查看操作日志");

    std::vector<std::string> files;
    std::string error;
    if (!fileio::listFiles(logDir_, ".log", files, error))
        return Result::fail("日志读取失败：" + error);

    for (size_t i = 0; i < files.size(); ++i)
    {
        std::string content;
        if (!fileio::readFile(files[i], content, error))
            return Result::fail("日志读取失败：" + error);

        size_t begin = 0;
        while (begin <= content.size())
        {
            size_t end = content.find('\n', begin);
            if (end == std::string::npos)
                end = content.size();
            std::string line = content.substr(begin, end - begin);
            begin = end + 1;

            LogEntry entry;
            if (!parseLine(trimText(line), entry))
                continue;
            if (entry.time.size() < 10)
                continue;
            std::string date = entry.time.substr(0, 10);
            if (!filter.fromDate.empty() && date < filter.fromDate)
                continue;
            if (!filter.toDate.empty() && date > filter.toDate)
                continue;
            if (!filter.action.empty() && entry.action != filter.action)
                continue;
            if (!filter.keyword.empty())
            {
                std::string haystack = entry.username + " " + entry.target +
                                       " " + entry.detail;
                if (haystack.find(filter.keyword) == std::string::npos)
                    continue;
            }
            if (!visibleTo(actor, entry))
                continue;
            out.push_back(entry);
        }
    }
    return Result::ok();
}

Result LogService::exportRows(const SessionUser &actor,
                              const std::vector<LogEntry> &rows,
                              const std::string &path) const
{
    if (actor.isStudent())
        return Result::fail("越权：学生不能导出操作日志");

    for (size_t i = 0; i < rows.size(); ++i)
    {
        if (!visibleTo(actor, rows[i]))
            return Result::fail("越权：不能导出他人账号的操作日志");
    }

    std::ostringstream oss;
    oss << "\xEF\xBB\xBF" << "时间\t账号\t角色\t动作\t对象\t结果\t备注\n";
    for (size_t i = 0; i < rows.size(); ++i)
    {
        oss << rows[i].time << '\t' << rows[i].username << '\t' << rows[i].role
            << '\t' << rows[i].action << '\t' << rows[i].target << '\t'
            << rows[i].result << '\t' << rows[i].detail << '\n';
    }

    std::string error;
    if (!fileio::writeFile(path, oss.str(), error))
        return Result::fail("导出失败：" + error);

    std::ostringstream detail;
    detail << rows.size() << " 条";
    record(actor.username, roleToToken(actor.role), "日志导出", path, "成功",
           detail.str());
    return Result::ok("已导出 " + detail.str() + "到 " + path);
}

Result LogService::clear(const SessionUser &actor)
{
    if (!actor.isAdmin())
        return Result::fail("越权：仅超级管理员可以清空操作日志");

    std::vector<std::string> files;
    std::string error;
    if (!fileio::listFiles(logDir_, ".log", files, error))
        return Result::fail("日志清空失败：" + error);

    for (size_t i = 0; i < files.size(); ++i)
    {
        if (!fileio::removeFile(files[i]))
            return Result::fail("日志清空失败：" + files[i]);
    }

    // 清空动作本身要留痕，否则审计链断在这里。
    record(actor.username, roleToToken(actor.role), "清空日志", logDir_, "成功",
           "");
    return Result::ok("操作日志已清空，并保留一条清空记录");
}

} // namespace gradehub
