// ============================================================
//  ReportService.h
//  说明：（四）2 可视化报表 +（五）1 趋势 HTML。报表是离线静态文件，
//        SVG 直接内嵌，不引用 CDN、脚本或外部图片；打开后可回看当次
//        班级、考试、科目和统计口径。
// ============================================================

#ifndef GRADEHUB_SERVICE_REPORTSERVICE_H
#define GRADEHUB_SERVICE_REPORTSERVICE_H

#include <string>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"
#include "StatisticsService.h"
#include "TrendService.h"

namespace gradehub
{

class ReportService
{
public:
    ReportService(const Repository &repo, const StatisticsService &stats,
                  const TrendService &trends, const std::string &reportDir,
                  ILogger *logger = 0);

    // 生成“成绩分布”报表：饼图 + 分数段柱状图 + 统计卡片 + 明细表。
    Result generateDistribution(const SessionUser &user,
                                const std::string &classId,
                                const std::string &examId,
                                const std::string &subjectId,
                                std::string &outPath) const;

    // 生成“趋势与进步榜”报表；studentId 为空时只画班级趋势。
    Result generateTrend(const SessionUser &user, const std::string &classId,
                         const std::string &subjectId,
                         const std::string &studentId,
                         std::string &outPath) const;

private:
    std::string buildDistributionHtml(const SubjectStatistics &stats) const;
    std::string buildTrendHtml(const ClassTrend &classTrend,
                               const StudentTrend *studentTrend,
                               const ProgressBoard *progress) const;

    std::string pieSvg(const Distribution &distribution) const;
    std::string barSvg(const Distribution &distribution) const;
    std::string lineChartSvg(const ClassTrend &classTrend,
                             const StudentTrend *studentTrend) const;

    const Repository &repo_;
    const StatisticsService &stats_;
    const TrendService &trends_;
    std::string reportDir_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_REPORTSERVICE_H
