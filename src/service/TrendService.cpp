// ============================================================
//  TrendService.cpp
// ============================================================

#include "TrendService.h"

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

bool examDateLess(const Exam &a, const Exam &b)
{
    if (a.getDate() != b.getDate())
        return a.getDate() < b.getDate();
    return a.getId() < b.getId();
}

} // namespace

std::vector<Exam> TrendService::sortedExams() const
{
    std::vector<Exam> exams = repo_.data().exams;
    std::stable_sort(exams.begin(), exams.end(), examDateLess);
    return exams;
}

double TrendService::averageFor(const std::string &classId,
                                const std::string &examId,
                                const std::string &subjectId,
                                int &participants) const
{
    participants = 0;
    int sum = 0;
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const ScoreRecord *record = repo_.findScore(students[i]->getId(), examId,
                                                    subjectId);
        if (record != 0 && record->isNormal())
        {
            ++participants;
            sum += record->getScore();
        }
    }
    return participants > 0 ? static_cast<double>(sum) / participants : 0.0;
}

Result TrendService::studentTrend(const SessionUser &user,
                                  const std::string &studentId,
                                  const std::string &subjectId,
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
        Result access = checkTeacherScope(repo_, user, student->getClassId());
        if (!access.success)
            return access;
    }

    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在: " + subjectId);
    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
        return Result::fail("学生所在班级不存在");

    out.studentId = student->getId();
    out.studentName = student->getName();
    out.classId = cls->getId();
    out.className = cls->getName();
    out.subjectId = subject->getId();
    out.subjectName = subject->getName();

    std::vector<Exam> exams = sortedExams();
    for (size_t i = 0; i < exams.size(); ++i)
    {
        if (!exams[i].includesSubject(subjectId))
            continue;

        TrendPoint point;
        point.examId = exams[i].getId();
        point.examName = exams[i].getName();
        point.examDate = exams[i].getDate();

        const ScoreRecord *record = repo_.findScore(studentId, exams[i].getId(),
                                                    subjectId);
        if (record == 0)
        {
            point.hasRecord = false;
        }
        else if (record->isNormal())
        {
            point.hasRecord = true;
            point.status = ScoreStatus::Normal;
            point.score = record->getScore();
        }
        else
        {
            point.hasRecord = true;
            point.status = ScoreStatus::Absent;
            point.score = -1;
        }

        point.classAverage = averageFor(cls->getId(), exams[i].getId(),
                                        subjectId, point.participantCount);
        point.hasClassAverage = point.participantCount > 0;
        out.points.push_back(point);
    }

    if (out.points.empty())
        return Result::fail("该科目没有可用的考试记录");

    return Result::ok();
}

Result TrendService::classTrend(const SessionUser &user,
                                const std::string &classId,
                                const std::string &subjectId,
                                ClassTrend &out) const
{
    out = ClassTrend();

    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在: " + subjectId);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.subjectId = subject->getId();
    out.subjectName = subject->getName();

    std::vector<Exam> exams = sortedExams();
    for (size_t i = 0; i < exams.size(); ++i)
    {
        if (!exams[i].includesSubject(subjectId))
            continue;

        TrendPoint point;
        point.examId = exams[i].getId();
        point.examName = exams[i].getName();
        point.examDate = exams[i].getDate();
        point.classAverage = averageFor(classId, exams[i].getId(), subjectId,
                                        point.participantCount);
        point.hasClassAverage = point.participantCount > 0;
        point.hasRecord = point.hasClassAverage;
        out.points.push_back(point);
    }

    if (out.points.empty())
        return Result::fail("该科目没有可用的考试记录");

    return Result::ok();
}

Result TrendService::progressBoard(const SessionUser &user,
                                   const std::string &classId,
                                   const std::string &subjectId,
                                   const std::string &previousExamId,
                                   const std::string &currentExamId,
                                   ProgressBoard &out) const
{
    out = ProgressBoard();

    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在: " + subjectId);

    const Exam *previous = repo_.findExam(previousExamId);
    const Exam *current = repo_.findExam(currentExamId);
    if (previous == 0 || current == 0)
        return Result::fail("对比考试不存在");
    if (previousExamId == currentExamId)
        return Result::fail("请选择两次不同的考试进行对比");
    if (!previous->includesSubject(subjectId) ||
        !current->includesSubject(subjectId))
        return Result::fail("所选考试不包含该科目，无法比较");
    if (previous->getDate() > current->getDate())
        return Result::fail("请选择较早的考试作为对比起点");

    out.classId = cls->getId();
    out.className = cls->getName();
    out.subjectId = subject->getId();
    out.subjectName = subject->getName();
    out.previousExamId = previous->getId();
    out.previousExamName = previous->getName();
    out.currentExamId = current->getId();
    out.currentExamName = current->getName();

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        const ScoreRecord *prevRecord = repo_.findScore(student->getId(),
                                                        previousExamId, subjectId);
        const ScoreRecord *currRecord = repo_.findScore(student->getId(),
                                                        currentExamId, subjectId);

        std::string reason;
        if (prevRecord == 0)
            reason += "前一次未录入";
        else if (!prevRecord->isNormal())
            reason += "前一次缺考";
        if (currRecord == 0)
        {
            if (!reason.empty())
                reason += "、";
            reason += "后一次未录入";
        }
        else if (!currRecord->isNormal())
        {
            if (!reason.empty())
                reason += "、";
            reason += "后一次缺考";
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
        row.previousScore = prevRecord->getScore();
        row.currentScore = currRecord->getScore();
        row.delta = row.currentScore - row.previousScore;
        out.rows.push_back(row);
    }

    std::stable_sort(out.rows.begin(), out.rows.end(),
                     [](const ProgressRow &a, const ProgressRow &b) {
                         return a.delta > b.delta;
                     });

    int currentRank = 0;
    int previousDelta = 0;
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

    out.note = "进步榜只比较两次考试中该科均有正常成绩的学生；"
               "差值 = 后一次 - 前一次，按差值降序，同分同名次。";
    return Result::ok();
}

} // namespace gradehub
