// ============================================================
//  CompareService.cpp
// ============================================================

#include "CompareService.h"

#include <algorithm>

namespace gradehub
{

namespace
{

bool byAverageDesc(const ClassCompareRow &left, const ClassCompareRow &right)
{
    if (left.hasScores != right.hasScores)
        return left.hasScores;
    if (left.average != right.average)
        return left.average > right.average;
    return left.classId < right.classId;
}

} // namespace

bool CompareService::canSeeClass(const SessionUser &user,
                                 const std::string &classId) const
{
    if (user.isAdmin())
        return true;
    if (!user.isTeacher())
        return false;
    const Teacher *teacher = repo_.findTeacher(user.linkId);
    return teacher != 0 && teacher->teaches(classId);
}

Result CompareService::compareClasses(const SessionUser &user,
                                      const std::string &examId,
                                      const std::string &subjectId,
                                      const std::vector<std::string> &classIds,
                                      std::vector<ClassCompareRow> &out) const
{
    out.clear();
    if (!user.isAdmin() && !user.isTeacher())
        return Result::fail("越权：学生不能做班级横向对比");

    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在：" + examId);
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在：" + subjectId);
    if (!exam->includesSubject(subjectId))
        return Result::fail("该科目不属于所选学期，无法对比");

    std::vector<std::string> targets = classIds;
    if (targets.empty())
    {
        for (size_t i = 0; i < repo_.data().classes.size(); ++i)
            targets.push_back(repo_.data().classes[i].getId());
    }

    for (size_t i = 0; i < targets.size(); ++i)
    {
        if (repo_.findClass(targets[i]) == 0)
            return Result::fail("班级不存在：" + targets[i]);
        if (!canSeeClass(user, targets[i]))
            return Result::fail("越权：不能对比未任教的班级 " + targets[i]);

        SubjectStatistics stats;
        Result result = stats_.compute(user, targets[i], examId, subjectId, stats);
        if (!result.success)
            return result;

        ClassCompareRow row;
        row.classId = stats.classId;
        row.className = stats.className;
        row.studentCount = stats.classStudentCount;
        row.participantCount = stats.participantCount;
        row.absentCount = stats.absentCount;
        row.missingCount = stats.missingCount;
        row.hasScores = stats.hasScores;
        row.average = stats.average;
        row.highest = stats.highest;
        row.lowest = stats.lowest;
        row.passRate = stats.passRate;
        row.distribution = stats.distribution;
        // 优秀率不新增计数：直接取五档分布里的 90-100 档除以实考人数。
        row.excellentRate =
            stats.participantCount > 0
                ? static_cast<double>(stats.distribution[4]) /
                      stats.participantCount
                : 0.0;
        out.push_back(row);
    }

    std::stable_sort(out.begin(), out.end(), byAverageDesc);
    return Result::ok();
}

} // namespace gradehub
