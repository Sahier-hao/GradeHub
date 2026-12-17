// ============================================================
//  CompareService.h
//  说明：（五）3 多班级横向对比。逐班调用 StatisticsService::compute，
//        再汇总成一张横向表：平均分、及格率、优秀率、最高/最低和五档分布。
//        不复制任何统计公式，避免及格线/分母口径分叉。
// ============================================================

#ifndef GRADEHUB_SERVICE_COMPARESERVICE_H
#define GRADEHUB_SERVICE_COMPARESERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "SessionUser.h"
#include "StatisticsService.h"

namespace gradehub
{

struct ClassCompareRow
{
    std::string classId;
    std::string className;
    int studentCount;
    int participantCount;
    int absentCount;
    int missingCount;
    bool hasScores;
    double average;
    double highest;
    double lowest;
    double passRate;
    double excellentRate; // 90-100 档 / 实考人数，由 distribution[4] 派生
    Distribution distribution;

    ClassCompareRow()
        : studentCount(0), participantCount(0), absentCount(0), missingCount(0),
          hasScores(false), average(0.0), highest(0.0), lowest(0.0),
          passRate(0.0), excellentRate(0.0) {}
};

class CompareService
{
public:
    CompareService(const Repository &repo, const StatisticsService &stats)
        : repo_(repo), stats_(stats) {}

    // 同一学期 + 同一科目才可比；student 角色不允许做班级对比。
    // classIds 为空时：管理员对比全部班级，教师对比自己任教班级。
    Result compareClasses(const SessionUser &user, const std::string &examId,
                          const std::string &subjectId,
                          const std::vector<std::string> &classIds,
                          std::vector<ClassCompareRow> &out) const;

private:
    bool canSeeClass(const SessionUser &user,
                     const std::string &classId) const;

    const Repository &repo_;
    const StatisticsService &stats_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_COMPARESERVICE_H
