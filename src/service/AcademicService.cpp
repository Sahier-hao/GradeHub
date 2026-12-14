// ============================================================
//  AcademicService.cpp
//  说明：个人学业概览复用 RankingService 的 1、1、3 名次规则；
//        学业评定只纳入该考试所有科目均有正常成绩的学生。缺考或
//        未录入学生单列，不把缺失数据误判为 0 分或挂科。
// ============================================================

#include "AcademicService.h"

#include <algorithm>
#include <sstream>

namespace gradehub
{

namespace
{

Result checkTeacherScope(const Repository &repo, const SessionUser &user,
                         const std::string &classId)
{
    if (repo.findClass(classId) == 0)
        return Result::fail("班级不存在: " + classId);
    if (user.isAdmin())
        return Result::ok();
    if (!user.isTeacher())
        return Result::fail("越权：该操作仅限教师或管理员");

    const Teacher *teacher = repo.findTeacher(user.linkId);
    if (teacher == 0)
        return Result::fail("教师信息不存在: " + user.linkId);
    if (!teacher->teaches(classId))
        return Result::fail("越权：您不任教该班级");
    return Result::ok();
}

const RankRow *findRank(const RankingResult &ranking,
                        const std::string &studentId)
{
    for (size_t i = 0; i < ranking.rows.size(); ++i)
        if (ranking.rows[i].studentId == studentId)
            return &ranking.rows[i];
    return 0;
}

bool assessmentOrder(const AssessmentRow &a, const AssessmentRow &b)
{
    if (a.gpa != b.gpa)
        return a.gpa > b.gpa;
    if (a.rank != b.rank)
        return a.rank < b.rank;
    return a.studentId < b.studentId;
}

WarningLevel warningFor(double gpa, int failedCount, int rank,
                        int participantCount)
{
    bool bottomTwenty = participantCount > 0 &&
                        rank * 5 > participantCount * 4;
    if (failedCount >= 3 || gpa < 1.0)
        return WarningLevel::Red;
    if (failedCount == 2 || gpa < 2.0)
        return WarningLevel::Orange;
    if (failedCount == 1 || gpa < 2.5 || bottomTwenty)
        return WarningLevel::Yellow;
    return WarningLevel::None;
}

ScholarshipLevel scholarshipFor(double gpa, int failedCount, int rank,
                                int participantCount)
{
    if (failedCount != 0)
        return ScholarshipLevel::None;

    int firstCut = (participantCount + 9) / 10;
    int secondCut = (participantCount * 3 + 9) / 10;
    int thirdCut = (participantCount + 1) / 2;
    if (gpa >= 3.5 && rank <= firstCut)
        return ScholarshipLevel::First;
    if (gpa >= 3.0 && rank <= secondCut)
        return ScholarshipLevel::Second;
    if (gpa >= 2.5 && rank <= thirdCut)
        return ScholarshipLevel::Third;
    return ScholarshipLevel::None;
}

} // namespace

std::string warningLevelText(WarningLevel level)
{
    switch (level)
    {
    case WarningLevel::Yellow:
        return "黄色预警";
    case WarningLevel::Orange:
        return "橙色预警";
    case WarningLevel::Red:
        return "红色预警";
    case WarningLevel::None:
        return "无预警";
    }
    return "无预警";
}

std::string scholarshipLevelText(ScholarshipLevel level)
{
    switch (level)
    {
    case ScholarshipLevel::First:
        return "一等奖学金建议";
    case ScholarshipLevel::Second:
        return "二等奖学金建议";
    case ScholarshipLevel::Third:
        return "三等奖学金建议";
    case ScholarshipLevel::None:
        return "不进入建议名单";
    }
    return "不进入建议名单";
}

double AcademicService::scoreToGradePoint(int score, int fullMark,
                                          int passMark)
{
    if (fullMark <= 0)
        return 0.0;
    if (score < passMark)
        return 0.0;
    int percent = static_cast<int>(
        static_cast<double>(score) * 100.0 / static_cast<double>(fullMark));
    if (percent >= 90)
        return 4.0;
    if (percent >= 80)
        return 3.0;
    if (percent >= 70)
        return 2.0;
    if (percent >= 60)
        return 1.0;
    return 0.0;
}

Result AcademicService::assessStudent(const SessionUser &user,
                                      const std::string &examId,
                                      AcademicOverview &out) const
{
    out = AcademicOverview();
    if (!user.isStudent())
        return Result::fail("越权：该功能仅供学生查看本人学业数据");

    const Student *student = repo_.findStudent(user.linkId);
    if (student == 0)
        return Result::fail("学生信息不存在: " + user.linkId);
    const ClassGroup *cls = repo_.findClass(student->getClassId());
    const Exam *exam = repo_.findExam(examId);
    if (cls == 0)
        return Result::fail("学生所在班级不存在");
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    out.studentId = student->getId();
    out.studentName = student->getName();
    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();

    double pointSum = 0.0;
    bool complete = true;
    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(subjectIds[i]);
        const ScoreRecord *record =
            repo_.findScore(student->getId(), examId, subjectIds[i]);
        if (subject == 0 || record == 0 || !record->isNormal())
        {
            complete = false;
            continue;
        }

        SubjectAcademicRow row;
        row.subjectId = subject->getId();
        row.subjectName = subject->getName();
        row.score = record->getScore();
        row.passMark = subject->getPassMark();

        RankingResult ranking;
        Result ranked =
            rankings_.build(user, cls->getId(), examId, RankMetric::Subject,
                            subject->getId(), SortOrder::Descending, ranking);
        if (!ranked.success)
            return ranked;
        const RankRow *rankRow = findRank(ranking, student->getId());
        if (rankRow != 0)
            row.rank = rankRow->rank;
        out.subjects.push_back(row);
        pointSum += scoreToGradePoint(record->getScore(),
                                      subject->getFullMark(),
                                      subject->getPassMark());
    }

    RankingResult totalRanking;
    Result totalResult =
        rankings_.build(user, cls->getId(), examId, RankMetric::Total, "",
                        SortOrder::Descending, totalRanking);
    if (!totalResult.success)
        return totalResult;
    RankingResult averageRanking;
    Result averageResult =
        rankings_.build(user, cls->getId(), examId, RankMetric::Average, "",
                        SortOrder::Descending, averageRanking);
    if (!averageResult.success)
        return averageResult;

    const RankRow *total = findRank(totalRanking, student->getId());
    const RankRow *average = findRank(averageRanking, student->getId());
    if (total != 0)
        out.totalRank = total->rank;
    if (average != 0)
        out.averageRank = average->rank;
    out.participantCount = static_cast<int>(averageRanking.rows.size());
    out.complete = complete && total != 0 && average != 0;
    out.gpa = subjectIds.empty()
                  ? 0.0
                  : pointSum / static_cast<double>(subjectIds.size());
    out.note = "绩点为各科 4.0 制分段值的不加权平均；排名复用班级 1、1、3 规则；"
               "缺考或未录入不进入总分/平均分排名。";
    return Result::ok();
}

Result AcademicService::assessClass(const SessionUser &user,
                                    const std::string &classId,
                                    const std::string &examId,
                                    AssessmentBoard &out) const
{
    out = AssessmentBoard();
    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();

    RankingResult ranking;
    Result ranked =
        rankings_.build(user, classId, examId, RankMetric::Average, "",
                        SortOrder::Descending, ranking);
    if (!ranked.success)
        return ranked;
    out.participantCount = static_cast<int>(ranking.rows.size());

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        double pointSum = 0.0;
        int failedCount = 0;
        std::string reason;
        const std::vector<std::string> &subjectIds = exam->getSubjectIds();

        for (size_t k = 0; k < subjectIds.size(); ++k)
        {
            const Subject *subject = repo_.findSubject(subjectIds[k]);
            const ScoreRecord *record =
                repo_.findScore(student->getId(), examId, subjectIds[k]);
            std::string subjectName =
                subject != 0 ? subject->getName() : subjectIds[k];
            if (subject == 0 || record == 0 || !record->isNormal())
            {
                if (!reason.empty())
                    reason += "、";
                reason += subjectName +
                          (record == 0 ? "未录入" : "缺考");
                continue;
            }

            pointSum += scoreToGradePoint(record->getScore(),
                                          subject->getFullMark(),
                                          subject->getPassMark());
            if (record->getScore() < subject->getPassMark())
                ++failedCount;
        }

        const RankRow *rankRow = findRank(ranking, student->getId());
        if (!reason.empty() || rankRow == 0)
        {
            if (reason.empty())
                reason = "缺少可比较的平均分排名";
            out.excluded.push_back(student->getName() + "（" +
                                   student->getId() + "）：" + reason);
            continue;
        }

        AssessmentRow row;
        row.studentId = student->getId();
        row.studentName = student->getName();
        row.gpa = subjectIds.empty()
                      ? 0.0
                      : pointSum / static_cast<double>(subjectIds.size());
        row.failedCount = failedCount;
        row.rank = rankRow->rank;
        row.warning =
            warningFor(row.gpa, failedCount, row.rank, out.participantCount);
        row.scholarship = scholarshipFor(row.gpa, failedCount, row.rank,
                                         out.participantCount);
        out.rows.push_back(row);
    }

    std::stable_sort(out.rows.begin(), out.rows.end(), assessmentOrder);
    out.note = "仅评定该考试所有科目均有正常成绩的学生。红色预警：挂科≥3 或 "
               "绩点<1.0；橙色：挂科=2 或绩点<2.0；黄色：挂科=1、绩点<2.5 "
               "或排名处于后 20%。奖学金要求无挂科，按绩点与班级排名分档。";
    return Result::ok();
}

} // namespace gradehub
