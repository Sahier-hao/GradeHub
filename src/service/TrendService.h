// ============================================================
//  TrendService.h
//  说明：（五）1 趋势与进步榜。保留多次考试记录，生成个人趋势、
//        班级趋势和两次考试间的进步榜；所有口径都限定在同一科目、
//        同一班级、同一及格线，保证两次考试可比。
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
    bool hasRecord;
    ScoreStatus status;
    int score;
    bool hasClassAverage;
    double classAverage;
    int participantCount;

    TrendPoint()
        : hasRecord(false), status(ScoreStatus::Normal), score(0),
          hasClassAverage(false), classAverage(0.0), participantCount(0) {}
};

struct StudentTrend
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;
    std::string subjectId;
    std::string subjectName;
    std::vector<TrendPoint> points;
};

struct ClassTrend
{
    std::string classId;
    std::string className;
    std::string subjectId;
    std::string subjectName;
    std::vector<TrendPoint> points;
};

struct ProgressRow
{
    int rank;
    std::string studentId;
    std::string studentName;
    int previousScore;
    int currentScore;
    int delta;

    ProgressRow() : rank(0), previousScore(0), currentScore(0), delta(0) {}
};

struct ProgressBoard
{
    std::string classId;
    std::string className;
    std::string subjectId;
    std::string subjectName;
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
                        const std::string &subjectId, StudentTrend &out) const;

    Result classTrend(const SessionUser &user, const std::string &classId,
                      const std::string &subjectId, ClassTrend &out) const;

    Result progressBoard(const SessionUser &user, const std::string &classId,
                         const std::string &subjectId,
                         const std::string &previousExamId,
                         const std::string &currentExamId,
                         ProgressBoard &out) const;

    // 按日期升序、同日期按编号排序，供菜单和报表复用。
    std::vector<Exam> sortedExams() const;

private:
    double averageFor(const std::string &classId, const std::string &examId,
                      const std::string &subjectId, int &participants) const;

    const Repository &repo_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_TRENDSERVICE_H
