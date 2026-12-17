// ============================================================
//  AcademicService.h
//  说明：（一）4 学生查看个人绩点与班级排名；
//        （五）2 按绩点、挂科数和班级排名评定学业预警与奖学金建议。
//        评定阈值抽象为可注入的 AcademicPolicy 策略对象，默认采用课程
//        4.0 制分段与三色预警/三档奖学金规则，支持按需定制不同教务规则。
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

    // 预警阈值
    int redFailedCount;
    double redGpaThreshold;
    int orangeFailedCount;
    double orangeGpaThreshold;
    int yellowFailedCount;
    double yellowGpaThreshold;
    double yellowBottomRatio;

    // 奖学金阈值（均要求 0 挂科）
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

struct SubjectAcademicRow
{
    std::string subjectId;
    std::string subjectName;
    int score;
    int passMark;
    int rank;

    SubjectAcademicRow() : score(0), passMark(60), rank(0) {}
};

struct AcademicOverview
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    bool complete;
    double gpa;
    int totalRank;
    int averageRank;
    int participantCount;
    std::vector<SubjectAcademicRow> subjects;
    std::string note;

    AcademicOverview()
        : complete(false), gpa(0.0), totalRank(0), averageRank(0),
          participantCount(0) {}
};

struct AssessmentRow
{
    std::string studentId;
    std::string studentName;
    double gpa;
    int failedCount;
    int rank;
    WarningLevel warning;
    ScholarshipLevel scholarship;

    AssessmentRow()
        : gpa(0.0), failedCount(0), rank(0), warning(WarningLevel::None),
          scholarship(ScholarshipLevel::None) {}
};

struct AssessmentBoard
{
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    int participantCount;
    std::vector<AssessmentRow> rows;
    std::vector<std::string> excluded;
    std::string note;

    AssessmentBoard() : participantCount(0) {}
};

class AcademicService
{
public:
    AcademicService(const Repository &repo, const RankingService &rankings,
                    const AcademicPolicy &policy = AcademicPolicy())
        : repo_(repo), rankings_(rankings), policy_(policy) {}

    Result assessStudent(const SessionUser &user, const std::string &examId,
                         AcademicOverview &out) const;

    Result assessClass(const SessionUser &user, const std::string &classId,
                       const std::string &examId, AssessmentBoard &out) const;

    const AcademicPolicy &policy() const { return policy_; }

    double gradePointOf(int score, int fullMark, int passMark) const;
    static double scoreToGradePoint(int score, int fullMark, int passMark);
    static bool isFinalExam(const Exam &exam);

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
