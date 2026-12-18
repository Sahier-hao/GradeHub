// ============================================================
//  TrendService.h
//  说明：（五）1 趋势与进步榜。大学里一门课程通常只在某一学期开设，
//        因此趋势不再按“单门课程跨学期”比较，而按“学期整体”比较：
//        - 个人趋势：每学期该生所有课程的平均分与学分绩点；
//        - 班级趋势：每学期全班所有课程成绩的平均分、绩点与及格率；
//        - 进步榜：比较同一学生在两个学期的学期平均分变化。
//        缺考/未录入不计入平均分与绩点，学生未修齐课程时在进步榜单列。
// ============================================================

#ifndef GRADEHUB_SERVICE_TRENDSERVICE_H
#define GRADEHUB_SERVICE_TRENDSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "SessionUser.h"

namespace gradehub
{

struct TrendPoint
{
    std::string examId;
    std::string examName;
    std::string examDate;

    int courseCount; // 该学期开设课程数
    int normalCount; // 正常成绩记录数（学生=课程数；班级=成绩人次）
    int absentCount;
    int missingCount;

    bool hasAverage;
    double average; // 个人/班级学期平均分
    double gpa;     // 个人/班级学期学分绩点（按学分加权）

    bool hasClassAverage;
    double classAverage; // 个人趋势里用于对比的班级学期平均分
    double classGpa;     // 个人趋势里用于对比的班级学期平均绩点
    double passRate;     // 班级学期及格率（百分数）
    int participantCount; // 班级中有正常成绩的学生数

    TrendPoint()
        : courseCount(0), normalCount(0), absentCount(0), missingCount(0),
          hasAverage(false), average(0.0), gpa(0.0), hasClassAverage(false),
          classAverage(0.0), classGpa(0.0), passRate(0.0), participantCount(0) {}
};

struct StudentTrend
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;
    std::vector<TrendPoint> points;
};

struct ClassTrend
{
    std::string classId;
    std::string className;
    std::vector<TrendPoint> points;
};

struct ProgressRow
{
    int rank;
    std::string studentId;
    std::string studentName;
    double previousAverage;
    double currentAverage;
    double delta;
    double previousGpa;
    double currentGpa;
    double gpaDelta;

    ProgressRow()
        : rank(0), previousAverage(0.0), currentAverage(0.0), delta(0.0),
          previousGpa(0.0), currentGpa(0.0), gpaDelta(0.0) {}
};

struct ProgressBoard
{
    std::string classId;
    std::string className;
    std::string previousExamId;
    std::string previousExamName;
    std::string currentExamId;
    std::string currentExamName;
    std::vector<ProgressRow> rows;
    std::vector<std::string> excluded;
    std::string note;
};

class TrendService
{
public:
    explicit TrendService(const Repository &repo) : repo_(repo) {}

    Result studentTrend(const SessionUser &user, const std::string &studentId,
                        StudentTrend &out) const;

    Result classTrend(const SessionUser &user, const std::string &classId,
                      ClassTrend &out) const;

    Result progressBoard(const SessionUser &user, const std::string &classId,
                         const std::string &previousExamId,
                         const std::string &currentExamId,
                         ProgressBoard &out) const;

    // 按日期升序、同日期按编号排序，供菜单和报表复用。
    std::vector<Exam> sortedExams() const;

private:
    struct SemesterSummary
    {
        int courseCount;
        int normalCount;
        int absentCount;
        int missingCount;
        bool hasAverage;
        double average;
        double gpa;
        int participantCount;
        double passRate;

        SemesterSummary()
            : courseCount(0), normalCount(0), absentCount(0), missingCount(0),
              hasAverage(false), average(0.0), gpa(0.0), participantCount(0),
              passRate(0.0) {}
    };

    SemesterSummary summarizeStudent(const std::string &studentId,
                                     const Exam &exam) const;
    SemesterSummary summarizeClass(const std::string &classId,
                                   const Exam &exam) const;

    const Repository &repo_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_TRENDSERVICE_H
