// ============================================================
//  LoginHistoryService.cpp
//  说明：登录记录采用 UTF-8 制表符分隔文本，字段依次为：
//        时间 / 账号 / 角色 / 绑定编号 / 显示名。
// ============================================================

#include "LoginHistoryService.h"

#include "../core/FileIO.h"
#include "../core/TextUtil.h"

#include <ctime>
#include <sstream>

namespace gradehub
{

namespace
{

std::string nowText()
{
    std::time_t current = std::time(0);
    std::tm *local = std::localtime(&current);
    if (local == 0)
        return "未知时间";

    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", local) == 0)
        return "未知时间";
    return buffer;
}

std::string safeField(const std::string &text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i] == '\t' || out[i] == '\n' || out[i] == '\r')
            out[i] = ' ';
    }
    return out;
}

std::vector<std::string> splitLine(const std::string &line)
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

} // namespace

LoginHistoryService::LoginHistoryService(const std::string &logDir)
    : logDir_(logDir)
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

    std::string content;
    if (!fileio::readFile(logPath(), content, error))
        return Result::fail("读取登录记录失败：" + error);

    std::ostringstream line;
    line << nowText() << '\t' << safeField(user.username) << '\t'
         << safeField(roleToChinese(user.role)) << '\t'
         << safeField(user.linkId) << '\t' << safeField(user.displayName)
         << '\n';
    if (!fileio::writeFile(logPath(), ensureUtf8Bom(content + line.str()),
                           error))
        return Result::fail("写入登录记录失败：" + error);
    return Result::ok();
}

Result LoginHistoryService::recent(
    const SessionUser &user, int limit, std::vector<LoginHistoryEntry> &out) const
{
    out.clear();
    if (limit <= 0)
        return Result::fail("查询条数必须大于 0");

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
        std::vector<std::string> fields = splitLine(line);
        if (fields.size() < 5 || fields[1] != user.username)
            continue;

        LoginHistoryEntry entry;
        entry.time = fields[0];
        entry.role = fields[2];
        entry.displayName = fields[4];
        out.push_back(entry);
    }

    while (out.size() > static_cast<size_t>(limit))
        out.erase(out.begin());
    return Result::ok();
}

} // namespace gradehub
