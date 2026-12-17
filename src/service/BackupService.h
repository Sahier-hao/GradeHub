// ============================================================
//  BackupService.h
//  说明：非功能需求（四）3 数据备份与恢复。
//        仅超级管理员可执行全量数据快照备份与校验恢复：
//        备份时先把 7 张表完整写入独立带时间戳目录；恢复时先用临时
//        Repository 加载并跑完完整性校验，确认无误后再原子替换正式数据。
// ============================================================

#ifndef GRADEHUB_SERVICE_BACKUPSERVICE_H
#define GRADEHUB_SERVICE_BACKUPSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

struct BackupInfo
{
    std::string name;
    std::string path;
};

class BackupService
{
public:
    BackupService(Repository &repo, const std::string &backupDir,
                  ILogger *logger = 0);

    Result createBackup(const SessionUser &actor, std::string &outPath) const;
    Result listBackups(const SessionUser &actor,
                       std::vector<BackupInfo> &out) const;
    Result restoreBackup(const SessionUser &actor,
                         const std::string &backupPath);

    const std::string &backupDir() const { return backupDir_; }

private:
    void logEvent(const SessionUser &actor, const std::string &action,
                  const std::string &target, const std::string &result,
                  const std::string &detail) const;

    Repository &repo_;
    std::string backupDir_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_BACKUPSERVICE_H
