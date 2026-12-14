// ============================================================
//  RankingService.h
//  说明：（一）4 学生查本班排名 +（二）4 教师刷新排名。
//        支持总分、平均分、单科三种口径，
//        升序/降序只改变展示顺序，名次始终按降序规则计算并固定：
//        同分同名次，形如 1、1、3。
// ============================================================

#ifndef GRADEHUB_SERVICE_RANKINGSERVICE_H
#define GRADEHUB_SERVICE_RANKINGSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "SessionUser.h"

namespace gradehub
{

enum class RankMetric
{
    Total,
    Average,
    Subject
};

enum class SortOrder
{
    Descending,
    Ascending
};

struct RankRow
{
    int rank;
    std::string studentId;
    std::string studentName;
    double metric;

    RankRow() : rank(0), metric(0.0) {}
};

struct RankingResult
{
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    RankMetric metric;
    std::string subjectId;
    std::string subjectName;
    SortOrder order;
    std::vector<RankRow> rows;
    std::vector<std::string> excluded;
    std::string note;

    RankingResult() : metric(RankMetric::Total), order(SortOrder::Descending) {}
};

class RankingService
{
public:
    explicit RankingService(const Repository &repo) : repo_(repo) {}

    Result build(const SessionUser &user, const std::string &classId,
                 const std::string &examId, RankMetric metric,
                 const std::string &subjectId, SortOrder order,
                 RankingResult &out) const;

private:
    const Repository &repo_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_RANKINGSERVICE_H
