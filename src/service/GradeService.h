// ============================================================
//  GradeService.h
//  说明：（一）3 学生查成绩 +（二）3 教师录入/修正成绩的业务层。
//        所有修改都经过同一个可校验入口，不再暴露可写成绩引用；
//        权限、班级归属、记录归属、0-100 区间和保存回滚都在这里完成。
// ============================================================

#ifndef GRADEHUB_SERVICE_GRADESERVICE_H
#define GRADEHUB_SERVICE_GRADESERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

struct SubjectScoreView
{
    std::string subjectId;
    std::string subjectName;
    int fullMark;
    int passMark;
    bool hasRecord;
    ScoreStatus status;
    int score;

    SubjectScoreView()
        : fullMark(100), passMark(60), hasRecord(false),
          status(ScoreStatus::Normal), score(0) {}
};

struct StudentExamReport
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    std::string examDate;
    std::vector<SubjectScoreView> subjects;
    int normalCount;
    int absentCount;
    int missingCount;
    int total;
    double average;
    bool complete;

    StudentExamReport()
        : normalCount(0), absentCount(0), missingCount(0), total(0),
          average(0.0), complete(false) {}
};

// 大学成绩系统按“课程优先”查看：一门课程下挂该课程的所有考核（期中/期末…）。
struct CourseExamScoreView
{
    std::string examId;
    std::string examName;
    std::string examDate;
    bool hasRecord;
    ScoreStatus status;
    int score;

    CourseExamScoreView()
        : hasRecord(false), status(ScoreStatus::Normal), score(0) {}
};

struct StudentCourseReport
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;
    std::string subjectId;
    std::string subjectName;
    int fullMark;
    int passMark;
    std::vector<CourseExamScoreView> exams; // 包含该课程的考核，按日期升序
    int normalCount;
    int absentCount;
    int missingCount;
    double average; // 正常成绩的平均分

    StudentCourseReport()
        : fullMark(100), passMark(60), normalCount(0), absentCount(0),
          missingCount(0), average(0.0) {}
};

class GradeService
{
public:
    explicit GradeService(Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    // 学生只能查本人；教师只能查所辖班级；管理员不限。
    Result queryForStudent(const SessionUser &user, const std::string &studentId,
                           const std::string &examId,
                           StudentExamReport &out) const;

    // 课程优先查询：返回该生这门课程在各次考核（期中/期末）中的成绩。
    // 权限口径与 queryForStudent 一致。
    Result queryCourseForStudent(const SessionUser &user,
                                 const std::string &studentId,
                                 const std::string &subjectId,
                                 StudentCourseReport &out) const;

    // 教师录入或修正成绩。失败时内存与磁盘都保留原记录。
    Result setScore(const SessionUser &user, const std::string &classId,
                    const std::string &examId, const std::string &studentId,
                    const std::string &subjectId, int score);

    // 标记缺考 / 取消缺考（取消后回到“未录入”）。
    Result setAbsent(const SessionUser &user, const std::string &classId,
                     const std::string &examId, const std::string &studentId,
                     const std::string &subjectId, bool absent);

private:
    Result checkClassAccess(const SessionUser &user,
                            const std::string &classId) const;
    Result checkStudentInClass(const std::string &classId,
                               const std::string &studentId,
                               const Student *&student) const;
    Result checkExamSubject(const std::string &examId,
                            const std::string &subjectId,
                            const Exam *&exam, const Subject *&subject) const;

    Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_GRADESERVICE_H
