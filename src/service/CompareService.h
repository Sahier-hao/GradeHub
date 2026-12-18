// ============================================================
//  CompareService.h
//  说明：（五）3 多班级横向对比。
//        - subjectId 为空：按学期整体对比全部课程（平均分、平均绩点、
//          及格率、优秀率、最高/最低）；
//        - subjectId 非空：对比同一学期同一门课程。
//        逐班调用 StatisticsService，避免复制统计公式。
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
    std::string examId;
    std::string examName;
    std::string subjectId;
    std::string subjectName;
    int studentCount;
    int participantCount; // 有正常成绩的学生数
    int normalCount;      // 正常成绩记录数（成绩人次）
    int courseCount;      // 参与统计的课程数
    int absentCount;
    int missingCount;
    bool hasScores;
    double average;
    double averageGpa;
    double highest;
    double lowest;
    double passRate;
    double excellentRate; // 90-100 档 / 正常成绩记录数
    Distribution distribution;

    ClassCompareRow()
        : studentCount(0), participantCount(0), normalCount(0), courseCount(0),
          absentCount(0), missingCount(0), hasScores(false), average(0.0),
          averageGpa(0.0), highest(0.0), lowest(0.0), passRate(0.0),
          excellentRate(0.0) {}
};

class CompareService
{
public:
    CompareService(const Repository &repo, const StatisticsService &stats)
        : repo_(repo), stats_(stats) {}

    // 同一学期才可比；subjectId 为空表示该学期全部课程。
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
