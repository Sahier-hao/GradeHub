// ============================================================
//  StatisticsService.cpp
//  说明：统计口径固定如下，并在控制台和 HTML 中同步展示：
//        - 分母 = 有正常成绩的实考人数；
//        - 0 分是正常成绩，计入平均分、最高/最低、及格率；
//        - 缺考（Absent）与未录入（无记录）不计入分母，单独列出；
//        - 及格线取科目自身的 passMark（默认 60）。
// ============================================================

#include "StatisticsService.h"

#include <sstream>

#include "AcademicService.h"
#include "AccessGuard.h"

namespace gradehub
{

Distribution::Distribution()
{
    for (int i = 0; i < 5; ++i)
        buckets[i] = 0;
}

int Distribution::total() const
{
    int sum = 0;
    for (int i = 0; i < 5; ++i)
        sum += buckets[i];
    return sum;
}

int &Distribution::operator[](int index)
{
    return buckets[index];
}

int Distribution::operator[](int index) const
{
    return buckets[index];
}

Distribution makeDistribution(const std::vector<int> &scores)
{
    Distribution d;
    for (size_t i = 0; i < scores.size(); ++i)
    {
        int s = scores[i];
        if (s < 60)
            ++d[0];
        else if (s < 70)
            ++d[1];
        else if (s < 80)
            ++d[2];
        else if (s < 90)
            ++d[3];
        else
            ++d[4];
    }
    return d;
}

Result StatisticsService::compute(const SessionUser &user,
                                  const std::string &classId,
                                  const std::string &examId,
                                  const std::string &subjectId,
                                  SubjectStatistics &out) const
{
    out = SubjectStatistics();

    Result access = access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在: " + subjectId);
    if (!exam->includesSubject(subjectId))
        return Result::fail("该科目不属于所选学期");

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();
    out.subjectId = subject->getId();
    out.subjectName = subject->getName();
    out.fullMark = subject->getFullMark();
    out.passMark = subject->getPassMark();

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    out.classStudentCount = static_cast<int>(students.size());

    int sum = 0;
    bool hasScore = false;
    double pointSum = 0.0;
    double creditSum = 0.0;
    std::vector<int> normalScores;
    normalScores.reserve(students.size());

    // 一次遍历完成人数、最高/最低、及格、分布原料和缺考/未录入归类。
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        const ScoreRecord *record = repo_.findScore(student->getId(), examId,
                                                     subjectId);
        if (record == 0)
        {
            ++out.missingCount;
            out.missingStudents.push_back(student->getName() + "（" +
                                          student->getId() + "）");
            continue;
        }
        if (!record->isNormal())
        {
            ++out.absentCount;
            out.absentStudents.push_back(student->getName() + "（" +
                                         student->getId() + "）");
            continue;
        }

        int score = record->getScore();
        ++out.participantCount;
        sum += score;
        normalScores.push_back(score);
        pointSum += AcademicService::scoreToGradePoint(
                        score, subject->getFullMark(), subject->getPassMark()) *
                    subject->getCredit();
        creditSum += subject->getCredit();

        if (!hasScore)
        {
            out.highest = score;
            out.lowest = score;
            hasScore = true;
        }
        else
        {
            if (score > out.highest)
                out.highest = score;
            if (score < out.lowest)
                out.lowest = score;
        }

        if (score >= out.passMark)
            ++out.passCount;
        else
            ++out.failCount;
    }

    out.hasScores = hasScore;
    out.average = out.participantCount > 0
                      ? static_cast<double>(sum) / out.participantCount
                      : 0.0;
    out.passRate = out.participantCount > 0
                       ? 100.0 * out.passCount / out.participantCount
                       : 0.0;
    out.distribution = makeDistribution(normalScores);
    out.averageGpa = creditSum > 0.0 ? pointSum / creditSum : 0.0;

    return Result::ok();
}

Result StatisticsService::computeSemester(const SessionUser &user,
                                          const std::string &classId,
                                          const std::string &examId,
                                          SemesterStatistics &out) const
{
    out = SemesterStatistics();

    Result access = access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在: " + classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    out.classStudentCount = static_cast<int>(students.size());

    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    int scoreSum = 0;
    double pointSum = 0.0;
    double creditSum = 0.0;
    bool hasScore = false;
    std::vector<int> normalScores;

    for (size_t s = 0; s < students.size(); ++s)
    {
        const Student *student = students[s];
        bool hasNormal = false;
        for (size_t k = 0; k < subjectIds.size(); ++k)
        {
            const Subject *subject = repo_.findSubject(subjectIds[k]);
            if (subject == 0)
                continue;

            const ScoreRecord *record =
                repo_.findScore(student->getId(), examId, subjectIds[k]);
            if (record == 0)
            {
                ++out.missingCount;
                continue;
            }
            if (!record->isNormal())
            {
                ++out.absentCount;
                continue;
            }

            hasNormal = true;
            ++out.normalCount;
            int score = record->getScore();
            scoreSum += score;
            normalScores.push_back(score);
            if (score >= subject->getPassMark())
                ++out.passCount;
            else
                ++out.failCount;
            pointSum += AcademicService::scoreToGradePoint(
                            score, subject->getFullMark(),
                            subject->getPassMark()) *
                        subject->getCredit();
            creditSum += subject->getCredit();

            if (!hasScore)
            {
                out.highest = score;
                out.lowest = score;
                hasScore = true;
            }
            else
            {
                if (score > out.highest)
                    out.highest = score;
                if (score < out.lowest)
                    out.lowest = score;
            }
        }
        if (hasNormal)
            ++out.participantCount;
    }

    out.hasScores = hasScore;
    out.average = out.normalCount > 0
                      ? static_cast<double>(scoreSum) / out.normalCount
                      : 0.0;
    out.passRate = out.normalCount > 0
                       ? 100.0 * out.passCount / out.normalCount
                       : 0.0;
    out.averageGpa = creditSum > 0.0 ? pointSum / creditSum : 0.0;
    out.distribution = makeDistribution(normalScores);

    return Result::ok();
}

} // namespace gradehub
