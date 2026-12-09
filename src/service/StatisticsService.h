// ============================================================
//  StatisticsService.h
//  说明：（二）5 班级统计。按班级、考试、科目聚合；一次遍历求
//        平均分、最高分、最低分、及格/不及格人数、及格率和五档分布。
//        及格线按“单科及格线”计算（默认 60），不是实验一的“三科总分 180”。
// ============================================================

#ifndef GRADEHUB_SERVICE_STATISTICSSERVICE_H
#define GRADEHUB_SERVICE_STATISTICSSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "SessionUser.h"

namespace gradehub
{

// 五档分布：0-59、60-69、70-79、80-89、90-100。
// 控制台直方图、饼图、柱状图共用这一份计数结果。
struct Distribution
{
    int buckets[5];

    Distribution();
    int total() const;
    int &operator[](int index);
    int operator[](int index) const;
};

Distribution makeDistribution(const std::vector<int> &scores);

struct SubjectStatistics
{
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    std::string subjectId;
    std::string subjectName;
    int fullMark;
    int passMark;

    int classStudentCount;
    int participantCount; // 有正常成绩的学生数，也是平均分/及格率的分母
    int absentCount;
    int missingCount;

    bool hasScores; // 是否有正常成绩；false 时最高/最低/平均显示为“—”
    double average;
    double highest;
    double lowest;
    int passCount;
    int failCount;
    double passRate;

    Distribution distribution;
    std::vector<std::string> absentStudents;
    std::vector<std::string> missingStudents;

    SubjectStatistics()
        : fullMark(100), passMark(60), classStudentCount(0),
          participantCount(0), absentCount(0), missingCount(0),
          hasScores(false), average(0.0), highest(0.0), lowest(0.0), passCount(0),
          failCount(0), passRate(0.0) {}
};

class StatisticsService
{
public:
    explicit StatisticsService(const Repository &repo) : repo_(repo) {}

    Result compute(const SessionUser &user, const std::string &classId,
                   const std::string &examId, const std::string &subjectId,
                   SubjectStatistics &out) const;

private:
    const Repository &repo_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_STATISTICSSERVICE_H
