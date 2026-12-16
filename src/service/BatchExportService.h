// ============================================================
//  BatchExportService.h
//  说明：（四）1 批量导出。把学生信息、全科成绩单、排名表、统计报表、
//        操作日志五类数据一次性导出为 TXT，并按类型分目录存储
//        （分类目录由各个 ExportService/LogService 实例的目录决定）。
//        读写逻辑复用 ExportService 与 LogService，不另写一套统计口径。
// ============================================================

#ifndef GRADEHUB_SERVICE_BATCHEXPORTSERVICE_H
#define GRADEHUB_SERVICE_BATCHEXPORTSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "LogService.h"
#include "RankingService.h"
#include "SessionUser.h"
#include "StatisticsService.h"
#include "TrendService.h"

namespace gradehub
{

class BatchExportService
{
public:
    BatchExportService(const Repository &repo, const RankingService &rankings,
                       const StatisticsService &stats, const TrendService &trends,
                       LogService &logs, const std::string &exportDir);

    // 五类导出分别调用；outPaths 返回本类生成的绝对/相对路径（按班级顺序）。
    Result exportStudentInfo(const SessionUser &actor,
                             std::vector<std::string> &outPaths) const;
    Result exportGrades(const SessionUser &actor, const std::string &examId,
                        std::vector<std::string> &outPaths) const;
    Result exportRankings(const SessionUser &actor, const std::string &examId,
                          std::vector<std::string> &outPaths) const;
    Result exportStatistics(const SessionUser &actor, const std::string &examId,
                            std::vector<std::string> &outPaths) const;
    Result exportOperationLogs(const SessionUser &actor,
                               std::vector<std::string> &outPaths) const;

    // 一次导出五类；examId 用于成绩单/排名表/统计报表。
    Result exportAll(const SessionUser &actor, const std::string &examId,
                     std::vector<std::string> &outPaths) const;

private:
    std::vector<std::string> targetClassIds(const SessionUser &actor) const;
    Result requireTeacherOrAdmin(const SessionUser &actor) const;

    const Repository &repo_;
    const RankingService &rankings_;
    const StatisticsService &stats_;
    const TrendService &trends_;
    LogService &logs_;
    std::string exportDir_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_BATCHEXPORTSERVICE_H
