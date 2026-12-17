// ============================================================
//  ExportService.h
//  说明：（一）5 个人成绩报表导出 +（二）6 教师班级数据批量导出。
//        文件统一为带 UTF-8 BOM 的制表符分隔 TXT，按业务类别自动分目录
//        分类归档，文件名含业务对象和时间戳；导出行为接入 ILogger 留痕。
// ============================================================

#ifndef GRADEHUB_SERVICE_EXPORTSERVICE_H
#define GRADEHUB_SERVICE_EXPORTSERVICE_H

#include <string>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "RankingService.h"
#include "SessionUser.h"
#include "StatisticsService.h"
#include "TrendService.h"

namespace gradehub
{

class ExportService
{
public:
    ExportService(const Repository &repo, const RankingService &rankings,
                  const StatisticsService &stats, const TrendService &trends,
                  const std::string &exportDir, ILogger *logger = 0);

    // subjectId 为空表示导出全部学期/科目；否则只导出该科目。
    Result exportStudentReport(const SessionUser &user,
                               const std::string &subjectId,
                               std::string &outPath) const;

    Result exportClassStudents(const SessionUser &user,
                               const std::string &classId,
                               std::string &outPath) const;

    Result exportClassGrades(const SessionUser &user,
                             const std::string &classId,
                             const std::string &examId,
                             std::string &outPath) const;

    Result exportClassRankings(const SessionUser &user,
                               const std::string &classId,
                               const std::string &examId,
                               std::string &outPath) const;

    Result exportClassStatistics(const SessionUser &user,
                                 const std::string &classId,
                                 const std::string &examId,
                                 std::string &outPath) const;

private:
    std::string resolveCategoryDir(const std::string &category) const;
    Result writeText(const SessionUser &user, const std::string &category,
                     const std::string &baseName, const std::string &content,
                     std::string &outPath) const;
    void logEvent(const SessionUser &user, const std::string &target,
                  const std::string &result, const std::string &detail) const;

    const Repository &repo_;
    const RankingService &rankings_;
    const StatisticsService &stats_;
    const TrendService &trends_;
    std::string exportDir_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_EXPORTSERVICE_H
