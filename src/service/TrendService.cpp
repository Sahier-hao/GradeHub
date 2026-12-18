// ============================================================
//  TrendService.cpp
//  说明：趋势按学期整体聚合，不按单门课程跨学期比较。
// ============================================================

#include "TrendService.h"

#include <algorithm>

#include "AcademicService.h"
#include "AccessGuard.h"

namespace gradehub
{

namespace
{

bool examDateLess(const Exam &a, const Exam &b)
{
    if (a.getDate() != b.getDate())
        return a.getDate() < b.getDate();
    return a.getId() < b.getId();
}

bool progressDeltaGreater(const ProgressRow &a, const ProgressRow &b)
{
    return a.delta > b.delta;
}

} // namespace

std::vector<Exam> TrendService::sortedExams() const
{
    std::vector<Exam> exams = repo_.data().exams;
    std::stable_sort(exams.begin(), exams.end(), examDateLess);
    return exams;
}

TrendService::SemesterSummary TrendService::summarizeStudent(
    const std::string &studentId, const Exam &exam) const
{
    SemesterSummary summary;
    const std::vector<std::string> &subjectIds = exam.getSubjectIds();

    double scoreSum = 0.0;
    double pointSum = 0.0;
    double creditSum = 0.0;
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(subjectIds[i]);
        if (subject == 0)
            continue;
        ++summary.courseCount;

        const ScoreRecord *record =
            repo_.findScore(studentId, exam.getId(), subjectIds[i]);
        if (record == 0)
        {
            ++summary.missingCount;
            continue;
        }
        if (!record->isNormal())
        {
            ++summary.absentCount;
            continue;
        }

        ++summary.normalCount;
        scoreSum += record->getScore();
        pointSum += AcademicService::scoreToGradePoint(
                        record->getScore(), subject->getFullMark(),
                        subject->getPassMark()) *
                    subject->getCredit();
        creditSum += subject->getCredit();
    }

    summary.hasAverage = summary.normalCount > 0;
    summary.average = summary.hasAverage
                          ? scoreSum / static_cast<double>(summary.normalCount)
                          : 0.0;
    summary.gpa = creditSum > 0.0 ? pointSum / creditSum : 0.0;
    summary.participantCount = summary.hasAverage ? 1 : 0;
    return summary;
}

TrendService::SemesterSummary TrendService::summarizeClass(
    const std::string &classId, const Exam &exam) const
{
    SemesterSummary summary;
    const std::vector<std::string> &subjectIds = exam.getSubjectIds();
    std::vector<const Student *> students = repo_.studentsOfClass(classId);

    double scoreSum = 0.0;
    double pointSum = 0.0;
    double creditSum = 0.0;
    int passCount = 0;

    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        if (repo_.findSubject(subjectIds[i]) != 0)
            ++summary.courseCount;
    }

    for (size_t s = 0; s < students.size(); ++s)
    {
        const Student *student = students[s];
        bool hasNormal = false;
        for (size_t i = 0; i < subjectIds.size(); ++i)
        {
            const Subject *subject = repo_.findSubject(subjectIds[i]);
            if (subject == 0)
                continue;

            const ScoreRecord *record =
                repo_.findScore(student->getId(), exam.getId(), subjectIds[i]);
            if (record == 0)
            {
                ++summary.missingCount;
                continue;
            }
            if (!record->isNormal())
            {
                ++summary.absentCount;
                continue;
            }

            hasNormal = true;
            ++summary.normalCount;
            scoreSum += record->getScore();
            if (record->getScore() >= subject->getPassMark())
                ++passCount;
            pointSum += AcademicService::scoreToGradePoint(
                            record->getScore(), subject->getFullMark(),
                            subject->getPassMark()) *
                        subject->getCredit();
            creditSum += subject->getCredit();
        }
        if (hasNormal)
            ++summary.participantCount;
    }

    summary.hasAverage = summary.normalCount > 0;
    summary.average = summary.hasAverage
                          ? scoreSum / static_cast<double>(summary.normalCount)
                          : 0.0;
    summary.gpa = creditSum > 0.0 ? pointSum / creditSum : 0.0;
    summary.passRate =
        summary.normalCount > 0
            ? 100.0 * static_cast<double>(passCount) /
                  static_cast<double>(summary.normalCount)
            : 0.0;
    return summary;
}

Result TrendService::studentTrend(const SessionUser &user,
                                  const std::string &studentId,
                                  StudentTrend &out) const
{
    out = StudentTrend();

    if (user.isStudent() && user.linkId != studentId)
        return Result::fail("越权：学生只能查看本人趋势");

    const Student *student = repo_.findStudent(studentId);
    if (student == 0)
        return Result::fail("学生不存在: " + studentId);

    if (!user.isStudent())
    {
        Result access =
            access::requireTeacherOrAdminForClass(repo_, user,
                                                  student->getClassId());
        if (!access.success)
            return access;
    }

    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
        return Result::fail("学生所在班级不存在");

    out.studentId = student->getId();
    out.studentName = student->getName();
    out.classId = cls->getId();
    out.className = cls->getName();

    std::vector<Exam> exams = sortedExams();
    for (size_t i = 0; i < exams.size(); ++i)
    {
        SemesterSummary own = summarizeStudent(studentId, exams[i]);
        SemesterSummary whole = summarizeClass(cls->getId(), exams[i]);

        TrendPoint point;
        point.examId = exams[i].getId();
        point.examName = exams[i].getName();
        point.examDate = exams[i].getDate();
        point.courseCount = own.courseCount;
        point.normalCount = own.normalCount;
        point.absentCount = own.absentCount;
        point.missingCount = own.missingCount;
        point.hasAverage = own.hasAverage;
        point.average = own.average;
        point.gpa = own.gpa;
        point.hasClassAverage = whole.hasAverage;
        point.classAverage = whole.average;
        point.classGpa = whole.gpa;
        point.passRate = whole.passRate;
        point.participantCount = whole.participantCount;
        out.points.push_back(point);
    }

    if (out.points.empty())
        return Result::fail("暂无学期记录");

    return Result::ok();
}

Result TrendService::classTrend(const SessionUser &user,
                                const std::string &classId,
                                ClassTrend &out) const
{
    out = ClassTrend();

    Result access = access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在: " + classId);

    out.classId = cls->getId();
    out.className = cls->getName();

    std::vector<Exam> exams = sortedExams();
    for (size_t i = 0; i < exams.size(); ++i)
    {
        SemesterSummary whole = summarizeClass(classId, exams[i]);

        TrendPoint point;
        point.examId = exams[i].getId();
        point.examName = exams[i].getName();
        point.examDate = exams[i].getDate();
        point.courseCount = whole.courseCount;
        point.normalCount = whole.normalCount;
        point.absentCount = whole.absentCount;
        point.missingCount = whole.missingCount;
        point.hasAverage = whole.hasAverage;
        point.average = whole.average;
        point.gpa = whole.gpa;
        point.hasClassAverage = whole.hasAverage;
        point.classAverage = whole.average;
        point.classGpa = whole.gpa;
        point.passRate = whole.passRate;
        point.participantCount = whole.participantCount;
        out.points.push_back(point);
    }

    if (out.points.empty())
        return Result::fail("暂无学期记录");

    return Result::ok();
}

Result TrendService::progressBoard(const SessionUser &user,
                                   const std::string &classId,
                                   const std::string &previousExamId,
                                   const std::string &currentExamId,
                                   ProgressBoard &out) const
{
    out = ProgressBoard();

    Result access = access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在: " + classId);

    const Exam *previous = repo_.findExam(previousExamId);
    const Exam *current = repo_.findExam(currentExamId);
    if (previous == 0 || current == 0)
        return Result::fail("对比学期不存在");
    if (previousExamId == currentExamId)
        return Result::fail("请选择两个不同的学期进行对比");
    if (previous->getDate() > current->getDate())
        return Result::fail("请选择较早的学期作为对比起点");

    out.classId = cls->getId();
    out.className = cls->getName();
    out.previousExamId = previous->getId();
    out.previousExamName = previous->getName();
    out.currentExamId = current->getId();
    out.currentExamName = current->getName();

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        SemesterSummary prev = summarizeStudent(student->getId(), *previous);
        SemesterSummary curr = summarizeStudent(student->getId(), *current);

        std::string reason;
        if (prev.courseCount == 0 || prev.normalCount != prev.courseCount)
            reason += "前一次学期成绩不齐（缺考/未录入）";
        if (curr.courseCount == 0 || curr.normalCount != curr.courseCount)
        {
            if (!reason.empty())
                reason += "、";
            reason += "后一次学期成绩不齐（缺考/未录入）";
        }

        if (!reason.empty())
        {
            out.excluded.push_back(student->getName() + "（" +
                                   student->getId() + "）：" + reason);
            continue;
        }

        ProgressRow row;
        row.studentId = student->getId();
        row.studentName = student->getName();
        row.previousAverage = prev.average;
        row.currentAverage = curr.average;
        row.delta = curr.average - prev.average;
        row.previousGpa = prev.gpa;
        row.currentGpa = curr.gpa;
        row.gpaDelta = curr.gpa - prev.gpa;
        out.rows.push_back(row);
    }

    std::stable_sort(out.rows.begin(), out.rows.end(), progressDeltaGreater);

    int currentRank = 0;
    double previousDelta = 0.0;
    bool first = true;
    for (size_t i = 0; i < out.rows.size(); ++i)
    {
        if (first || out.rows[i].delta != previousDelta)
        {
            currentRank = static_cast<int>(i) + 1;
            previousDelta = out.rows[i].delta;
            first = false;
        }
        out.rows[i].rank = currentRank;
    }

    out.note = "进步榜按学期整体比较：只比较两个学期所有课程均有正常成绩的学生；"
               "差值 = 后一次学期平均分 - 前一次学期平均分，按差值降序，同分同名次。"
               "缺考、未录入导致学期成绩不齐的学生单列。";
    return Result::ok();
}

} // namespace gradehub
