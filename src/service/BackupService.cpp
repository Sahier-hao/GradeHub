// ============================================================
//  BackupService.cpp
// ============================================================

#include "BackupService.h"

#include <sstream>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
#include "../storage/TextDataStore.h"

namespace gradehub
{

namespace
{

std::string baseNameOf(const std::string &path)
{
    size_t pos = path.find_last_of("/\\");
    if (pos == std::string::npos)
        return path;
    return path.substr(pos + 1);
}

} // namespace

BackupService::BackupService(Repository &repo, const std::string &backupDir,
                             ILogger *logger)
    : repo_(repo), backupDir_(backupDir), logger_(logger)
{
    if (backupDir_.empty())
        backupDir_ = "backups";
    while (backupDir_.size() > 1 &&
           (backupDir_[backupDir_.size() - 1] == '/' ||
            backupDir_[backupDir_.size() - 1] == '\\'))
        backupDir_.erase(backupDir_.size() - 1);
}

void BackupService::logEvent(const SessionUser &actor,
                             const std::string &action,
                             const std::string &target,
                             const std::string &result,
                             const std::string &detail) const
{
    if (logger_ != 0)
    {
        logger_->record(actor.username, roleToToken(actor.role), action, target,
                        result, detail);
    }
}

Result BackupService::createBackup(const SessionUser &actor,
                                   std::string &outPath) const
{
    outPath.clear();
    if (!actor.isAdmin())
    {
        logEvent(actor, "数据备份", "-", "失败", "越权：非管理员");
        return Result::fail("越权：仅超级管理员可以备份系统数据");
    }

    std::string error;
    if (!repo_.validate(error))
    {
        logEvent(actor, "数据备份", "-", "失败", error);
        return Result::fail("当前内存数据校验未通过，无法备份：" + error);
    }

    if (!fileio::ensureDirectory(backupDir_, error))
    {
        logEvent(actor, "数据备份", "-", "失败", error);
        return Result::fail("无法创建备份目录：" + error);
    }

    std::string base = backupDir_ + "/backup_" + formatNowStamp();
    std::string dir = base;
    int suffix = 2;
    while (fileio::pathExists(dir))
    {
        std::ostringstream candidate;
        candidate << base << "_" << suffix++;
        dir = candidate.str();
    }

    TextDataStore backupStore(dir);
    if (!backupStore.save(repo_.data(), error))
    {
        logEvent(actor, "数据备份", dir, "失败", error);
        return Result::fail("备份写入失败：" + error);
    }

    outPath = dir;
    logEvent(actor, "数据备份", dir, "成功", "7 张数据表已备份");
    return Result::ok("数据备份成功：" + dir);
}

Result BackupService::listBackups(const SessionUser &actor,
                                  std::vector<BackupInfo> &out) const
{
    out.clear();
    if (!actor.isAdmin())
        return Result::fail("越权：仅超级管理员可以查看数据备份");

    std::vector<std::string> dirs;
    std::string error;
    if (!fileio::listDirectories(backupDir_, dirs, error))
        return Result::fail("读取备份目录失败：" + error);

    for (size_t i = 0; i < dirs.size(); ++i)
    {
        BackupInfo info;
        info.path = dirs[i];
        info.name = baseNameOf(dirs[i]);
        out.push_back(info);
    }
    return Result::ok();
}

Result BackupService::restoreBackup(const SessionUser &actor,
                                    const std::string &backupPath)
{
    if (!actor.isAdmin())
    {
        logEvent(actor, "数据恢复", backupPath, "失败", "越权：非管理员");
        return Result::fail("越权：仅超级管理员可以恢复系统数据");
    }

    if (backupPath.empty() || !fileio::isDirectory(backupPath))
    {
        logEvent(actor, "数据恢复", backupPath, "失败", "备份目录不存在");
        return Result::fail("备份目录不存在：" + backupPath);
    }

    TextDataStore tempStore(backupPath);
    Repository tempRepo(tempStore);
    std::string error;
    if (!tempRepo.load(error))
    {
        logEvent(actor, "数据恢复", backupPath, "失败", error);
        return Result::fail("备份文件校验失败，已终止恢复：" + error);
    }
    if (tempRepo.data().empty())
    {
        logEvent(actor, "数据恢复", backupPath, "失败", "备份目录为空");
        return Result::fail("备份目录中没有任何数据文件：" + backupPath);
    }

    RepositoryData snapshot = repo_.data();
    repo_.data() = tempRepo.data();
    if (!repo_.save(error))
    {
        repo_.data() = snapshot;
        logEvent(actor, "数据恢复", backupPath, "失败", error);
        return Result::fail("恢复写入正式目录失败，已回滚原数据：" + error);
    }

    logEvent(actor, "数据恢复", backupPath, "成功", "系统数据已还原");
    return Result::ok("已从备份恢复系统数据：" + backupPath);
}

} // namespace gradehub
