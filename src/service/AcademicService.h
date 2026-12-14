// ============================================================
//  AcademicService.h
//  说明：（一）4 学生查看个人绩点与班级排名；
//        （五）2 按绩点、挂科数和班级排名评定学业预警与奖学金建议。
//        绩点采用 4.0 制分段：90-100=4.0、80-89=3.0、
//        70-79=2.0、60-69=1.0、低于及格线=0.0。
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
    AcademicService(const Repository &repo, const RankingService &rankings)
        : repo_(repo), rankings_(rankings) {}

    Result assessStudent(const SessionUser &user, const std::string &examId,
                         AcademicOverview &out) const;

    Result assessClass(const SessionUser &user, const std::string &classId,
                       const std::string &examId, AssessmentBoard &out) const;

    static double scoreToGradePoint(int score, int fullMark, int passMark);

private:
    const Repository &repo_;
    const RankingService &rankings_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_ACADEMICSERVICE_H
