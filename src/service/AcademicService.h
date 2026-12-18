// ============================================================
//  AcademicService.h
//  说明：（一）4 学生查看累计绩点与班级排名；
//        （五）2 学业预警与奖学金评定（分开评定）。
//        - 绩点是累计口径：全部学期的正常课程成绩按学分加权，
//          课程明细保留所属学期；
//        - 学业预警：按所选学期评定，输出该学期预警结果；
//        - 奖学金：按所选学期所在学年（该学年全部学期）累计评定。
//        两套评定阈值均抽象为可注入的 AcademicPolicy 策略对象。
// ============================================================

#ifndef GRADEHUB_SERVICE_ACADEMICSERVICE_H
#define GRADEHUB_SERVICE_ACADEMICSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "RankingService.h"
#include "SessionUser.h"

namespace gradehub
{

enum class WarningLevel
{
    None,
    Yellow,
    Orange,
    Red
};

enum class ScholarshipLevel
{
    None,
    Third,
    Second,
    First
};

// 学业评定策略配置：解耦硬编码阈值，默认参数与课程基准规则一致。
struct AcademicPolicy
{
    // 百分制折算 4.0 绩点分段下限
    int gpaBand4;
    int gpaBand3;
    int gpaBand2;
    int gpaBand1;

    // 预警阈值（按所选学期）
    int redFailedCount;
    double redGpaThreshold;
    int orangeFailedCount;
    double orangeGpaThreshold;
    int yellowFailedCount;
    double yellowGpaThreshold;
    double yellowBottomRatio;

    // 奖学金阈值（按学年累计，均要求学年无挂科）
    double firstScholarshipGpa;
    double firstScholarshipTopRatio;
    double secondScholarshipGpa;
    double secondScholarshipTopRatio;
    double thirdScholarshipGpa;
    double thirdScholarshipTopRatio;

    AcademicPolicy()
        : gpaBand4(90), gpaBand3(80), gpaBand2(70), gpaBand1(60),
          redFailedCount(3), redGpaThreshold(1.0),
          orangeFailedCount(2), orangeGpaThreshold(2.0),
          yellowFailedCount(1), yellowGpaThreshold(2.5),
          yellowBottomRatio(0.20),
          firstScholarshipGpa(3.5), firstScholarshipTopRatio(0.10),
          secondScholarshipGpa(3.0), secondScholarshipTopRatio(0.30),
          thirdScholarshipGpa(2.5), thirdScholarshipTopRatio(0.50) {}
};

std::string warningLevelText(WarningLevel level);
std::string scholarshipLevelText(ScholarshipLevel level);

// 学生绩点明细：一门课程一行，带所属学期。
struct CourseAcademicRow
{
    std::string examId;
    std::string examName;
    std::string examDate;
    std::string subjectId;
    std::string subjectName;
    int fullMark;
    int passMark;
    double credit;
    bool hasRecord;
    ScoreStatus status;
    int score;
    double gradePoint;
    bool passed;

    CourseAcademicRow()
        : fullMark(100), passMark(60), credit(0.0), hasRecord(false),
          status(ScoreStatus::Normal), score(0), gradePoint(0.0),
          passed(false) {}
};

struct AcademicOverview
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;

    bool complete;       // 全部学期课程是否都有正常成绩
    double gpa;          // 累计学分绩点
    double average;      // 累计平均分（正常成绩）
    double totalCredits; // 计入绩点的学分
    double earnedCredits;// 已及格课程学分
    int courseCount;     // 全部课程数
    int normalCount;     // 正常成绩课程数
    int failedCount;     // 不及格正常课程数

    int gpaRank;         // 累计绩点班级排名
    int averageRank;     // 累计平均分班级排名
    int participantCount;

    std::vector<CourseAcademicRow> courses; // 按学期顺序，显示所属学期
    std::string note;

    AcademicOverview()
        : complete(false), gpa(0.0), average(0.0), totalCredits(0.0),
          earnedCredits(0.0), courseCount(0), normalCount(0), failedCount(0),
          gpaRank(0), averageRank(0), participantCount(0) {}
};

// 学业预警：按所选学期评定。
struct WarningRow
{
    std::string studentId;
    std::string studentName;
    double semesterAverage;
    double semesterGpa;
    int failedCount;
    int semesterRank;
    WarningLevel warning;

    WarningRow()
        : semesterAverage(0.0), semesterGpa(0.0), failedCount(0),
          semesterRank(0), warning(WarningLevel::None) {}
};

struct WarningBoard
{
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    int participantCount;
    std::vector<WarningRow> rows;
    std::vector<std::string> excluded;
    std::string note;

    WarningBoard() : participantCount(0) {}
};

// 奖学金评定：按所选学期所在学年的全部学期累计评定。
struct ScholarshipRow
{
    std::string studentId;
    std::string studentName;
    double yearAverage;
    double yearGpa;
    int failedCount;
    int yearRank;
    ScholarshipLevel scholarship;

    ScholarshipRow()
        : yearAverage(0.0), yearGpa(0.0), failedCount(0), yearRank(0),
          scholarship(ScholarshipLevel::None) {}
};

struct ScholarshipBoard
{
    std::string classId;
    std::string className;
    std::string examId;      // 用于定位学年
    std::string examName;
    std::string academicYear;
    int participantCount;
    std::vector<ScholarshipRow> rows;
    std::vector<std::string> excluded;
    std::string note;

    ScholarshipBoard() : participantCount(0) {}
};

class AcademicService
{
public:
    AcademicService(const Repository &repo, const RankingService &rankings,
                    const AcademicPolicy &policy = AcademicPolicy())
        : repo_(repo), rankings_(rankings), policy_(policy) {}

    // 累计绩点与班级排名：不按学期筛选，明细中显示每门课程所属学期。
    Result assessStudent(const SessionUser &user, AcademicOverview &out) const;

    // 学业预警：按所选学期限定，要求该学期所有课程成绩齐全。
    Result assessWarning(const SessionUser &user, const std::string &classId,
                         const std::string &examId, WarningBoard &out) const;

    // 奖学金评定：按所选学期所在学年（全部学期）累计，要求学年成绩齐全。
    Result assessScholarship(const SessionUser &user,
                             const std::string &classId,
                             const std::string &examId,
                             ScholarshipBoard &out) const;

    const AcademicPolicy &policy() const { return policy_; }

    double gradePointOf(int score, int fullMark, int passMark) const;
    static double scoreToGradePoint(int score, int fullMark, int passMark);

private:
    WarningLevel evaluateWarning(double gpa, int failedCount, int rank,
                                 int participantCount) const;
    ScholarshipLevel evaluateScholarship(double gpa, int failedCount, int rank,
                                         int participantCount) const;

    const Repository &repo_;
    const RankingService &rankings_;
    AcademicPolicy policy_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_ACADEMICSERVICE_H
