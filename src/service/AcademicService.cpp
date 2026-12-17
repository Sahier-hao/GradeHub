// ============================================================
//  AcademicService.cpp
//  说明：个人学业概览复用 RankingService 的 1、1、3 名次规则；
//        同一场考试科目集合固定，总分排名与平均分排名等价，单次构建即可；
//        学业评定由 AcademicPolicy 驱动，缺考或未录入学生单列不误判挂科。
// ============================================================

#include "AcademicService.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "../core/TextUtil.h"
#include "AccessGuard.h"

namespace gradehub
{

namespace
{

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

int topRankCutoff(int participantCount, double ratio)
{
    if (participantCount <= 0 || ratio <= 0.0)
        return 0;
    return static_cast<int>(
        std::ceil(static_cast<double>(participantCount) * ratio - 1e-9));
}

double computeGradePointWithPolicy(int score, int fullMark, int passMark,
                                   const AcademicPolicy &policy)
{
    if (fullMark <= 0 || score < passMark)
        return 0.0;
    int percent = static_cast<int>(
        static_cast<double>(score) * 100.0 / static_cast<double>(fullMark));
    if (percent >= policy.gpaBand4)
        return 4.0;
    if (percent >= policy.gpaBand3)
        return 3.0;
    if (percent >= policy.gpaBand2)
        return 2.0;
    if (percent >= policy.gpaBand1)
        return 1.0;
    return 0.0;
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

double AcademicService::gradePointOf(int score, int fullMark,
                                     int passMark) const
{
    return computeGradePointWithPolicy(score, fullMark, passMark, policy_);
}

double AcademicService::scoreToGradePoint(int score, int fullMark,
                                          int passMark)
{
    return computeGradePointWithPolicy(score, fullMark, passMark,
                                       AcademicPolicy());
}

bool AcademicService::isFinalExam(const Exam &exam)
{
    return exam.getName().find("期末") != std::string::npos ||
           toLowerAscii(exam.getId()).find("final") != std::string::npos;
}

WarningLevel AcademicService::evaluateWarning(double gpa, int failedCount,
                                              int rank,
                                              int participantCount) const
{
    bool inBottomBand =
        participantCount > 0 && policy_.yellowBottomRatio > 0.0 &&
        static_cast<double>(rank) >
            static_cast<double>(participantCount) *
                    (1.0 - policy_.yellowBottomRatio) +
                1e-9;

    if (failedCount >= policy_.redFailedCount || gpa < policy_.redGpaThreshold)
        return WarningLevel::Red;
    if (failedCount >= policy_.orangeFailedCount ||
        gpa < policy_.orangeGpaThreshold)
        return WarningLevel::Orange;
    if (failedCount >= policy_.yellowFailedCount ||
        gpa < policy_.yellowGpaThreshold || inBottomBand)
        return WarningLevel::Yellow;
    return WarningLevel::None;
}

ScholarshipLevel AcademicService::evaluateScholarship(
    double gpa, int failedCount, int rank, int participantCount) const
{
    if (failedCount != 0)
        return ScholarshipLevel::None;

    int firstCut =
        topRankCutoff(participantCount, policy_.firstScholarshipTopRatio);
    int secondCut =
        topRankCutoff(participantCount, policy_.secondScholarshipTopRatio);
    int thirdCut =
        topRankCutoff(participantCount, policy_.thirdScholarshipTopRatio);

    if (gpa >= policy_.firstScholarshipGpa && rank <= firstCut)
        return ScholarshipLevel::First;
    if (gpa >= policy_.secondScholarshipGpa && rank <= secondCut)
        return ScholarshipLevel::Second;
    if (gpa >= policy_.thirdScholarshipGpa && rank <= thirdCut)
        return ScholarshipLevel::Third;
    return ScholarshipLevel::None;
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
    if (!isFinalExam(*exam))
        return Result::fail(
            "绩点计算与学业预警/奖学金评定仅基于期末考试，期中考试不参与评定");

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
        pointSum += gradePointOf(record->getScore(), subject->getFullMark(),
                                 subject->getPassMark());
    }

    // 同一考试科目数恒定，总分与平均分名次严格一致，只需构建一次总分排名。
    RankingResult totalRanking;
    Result totalResult =
        rankings_.build(user, cls->getId(), examId, RankMetric::Total, "",
                        SortOrder::Descending, totalRanking);
    if (!totalResult.success)
        return totalResult;

    const RankRow *total = findRank(totalRanking, student->getId());
    if (total != 0)
    {
        out.totalRank = total->rank;
        out.averageRank = total->rank;
    }
    out.participantCount = static_cast<int>(totalRanking.rows.size());
    out.complete = complete && total != 0;
    out.gpa = subjectIds.empty()
                  ? 0.0
                  : pointSum / static_cast<double>(subjectIds.size());
    out.note = "仅基于期末考试计算；绩点为各科 4.0 制分段值的不加权平均；"
               "排名复用班级 1、1、3 规则；缺考或未录入不进入总分/平均分排名。";
    return Result::ok();
}

Result AcademicService::assessClass(const SessionUser &user,
                                    const std::string &classId,
                                    const std::string &examId,
                                    AssessmentBoard &out) const
{
    out = AssessmentBoard();
    Result accessResult =
        access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!accessResult.success)
        return accessResult;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);
    if (!isFinalExam(*exam))
        return Result::fail(
            "绩点计算与学业预警/奖学金评定仅基于期末考试，期中考试不参与评定");

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();

    RankingResult ranking;
    Result ranked =
        rankings_.build(user, classId, examId, RankMetric::Total, "",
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
                reason += subjectName + (record == 0 ? "未录入" : "缺考");
                continue;
            }

            pointSum += gradePointOf(record->getScore(), subject->getFullMark(),
                                     subject->getPassMark());
            if (record->getScore() < subject->getPassMark())
                ++failedCount;
        }

        const RankRow *rankRow = findRank(ranking, student->getId());
        if (!reason.empty() || rankRow == 0)
        {
            if (reason.empty())
                reason = "缺少可比较的综合排名";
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
        row.warning = evaluateWarning(row.gpa, failedCount, row.rank,
                                      out.participantCount);
        row.scholarship = evaluateScholarship(row.gpa, failedCount, row.rank,
                                              out.participantCount);
        out.rows.push_back(row);
    }

    std::stable_sort(out.rows.begin(), out.rows.end(), assessmentOrder);
    out.note = "仅基于期末考试评定，且仅纳入所有科目均有正常成绩的学生。红色预警："
               "挂科≥3 或绩点<1.0；橙色：挂科=2 或绩点<2.0；黄色：挂科=1、"
               "绩点<2.5 或排名处于后 20%。奖学金要求无挂科，按绩点与班级排名分档。";
    return Result::ok();
}

} // namespace gradehub
