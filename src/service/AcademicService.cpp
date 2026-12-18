// ============================================================
//  AcademicService.cpp
//  说明：绩点按全部学期的正常课程成绩累计计算；课程明细带所属学期。
//        学业预警按所选学期，奖学金按所选学期所在学年（全部学期）。
// ============================================================

#include "AcademicService.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "AccessGuard.h"

namespace gradehub
{

namespace
{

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

int topRankCutoff(int participantCount, double ratio)
{
    if (participantCount <= 0 || ratio <= 0.0)
        return 0;
    return static_cast<int>(
        std::ceil(static_cast<double>(participantCount) * ratio - 1e-9));
}

bool examDateLess(const Exam &a, const Exam &b)
{
    if (a.getDate() != b.getDate())
        return a.getDate() < b.getDate();
    return a.getId() < b.getId();
}

std::string academicYearOf(const Exam &exam)
{
    const std::string &name = exam.getName();
    const std::string marker = "学年";
    size_t pos = name.find(marker);
    if (pos != std::string::npos)
        return name.substr(0, pos + marker.size());
    // 旧数据若没有“学年”字段，则每个学期各自作为一个学年评定单元。
    return name;
}

std::vector<const Exam *> collectYearExams(const Repository &repo,
                                           const std::string &year)
{
    std::vector<const Exam *> exams;
    for (size_t i = 0; i < repo.data().exams.size(); ++i)
    {
        const Exam &exam = repo.data().exams[i];
        if (academicYearOf(exam) == year)
            exams.push_back(&exam);
    }
    std::sort(exams.begin(), exams.end(),
              [](const Exam *left, const Exam *right) {
                  if (left->getDate() != right->getDate())
                      return left->getDate() < right->getDate();
                  return left->getId() < right->getId();
              });
    return exams;
}

struct GradeSummary
{
    int courseCount;
    int normalCount;
    int absentCount;
    int missingCount;
    int failedCount;
    double failedCredits;
    double scoreSum;
    double creditSum;
    double pointSum;
    double earnedCredits;

    GradeSummary()
        : courseCount(0), normalCount(0), absentCount(0), missingCount(0),
          failedCount(0), failedCredits(0.0), scoreSum(0.0), creditSum(0.0),
          pointSum(0.0), earnedCredits(0.0) {}

    bool complete() const
    {
        return courseCount > 0 && missingCount == 0 && absentCount == 0;
    }
    double average() const
    {
        return normalCount > 0 ? scoreSum / static_cast<double>(normalCount)
                               : 0.0;
    }
    double gpa() const
    {
        return creditSum > 0.0 ? pointSum / creditSum : 0.0;
    }
};

GradeSummary summarizeStudent(const Repository &repo,
                              const std::string &studentId,
                              const std::vector<const Exam *> &exams,
                              const AcademicPolicy &policy)
{
    GradeSummary summary;
    for (size_t i = 0; i < exams.size(); ++i)
    {
        const Exam &exam = *exams[i];
        const std::vector<std::string> &subjectIds = exam.getSubjectIds();
        for (size_t k = 0; k < subjectIds.size(); ++k)
        {
            const Subject *subject = repo.findSubject(subjectIds[k]);
            if (subject == 0)
                continue;
            ++summary.courseCount;

            const ScoreRecord *record =
                repo.findScore(studentId, exam.getId(), subjectIds[k]);
            if (record == 0)
            {
                ++summary.missingCount;
                continue;
            }
            if (!record->isNormal())
            {
                ++summary.absentCount;
                // 缺考按不及格计入累计挂科学分。
                summary.failedCredits += subject->getCredit();
                continue;
            }

            ++summary.normalCount;
            summary.scoreSum += record->getScore();
            double point = computeGradePointWithPolicy(
                record->getScore(), subject->getFullMark(),
                subject->getPassMark(), policy);
            summary.pointSum += point * subject->getCredit();
            summary.creditSum += subject->getCredit();
            if (record->getScore() < subject->getPassMark())
            {
                ++summary.failedCount;
                summary.failedCredits += subject->getCredit();
            }
            else
                summary.earnedCredits += subject->getCredit();
        }
    }
    return summary;
}

std::vector<const Exam *> collectAllExams(const Repository &repo)
{
    std::vector<const Exam *> exams;
    for (size_t i = 0; i < repo.data().exams.size(); ++i)
        exams.push_back(&repo.data().exams[i]);
    std::sort(exams.begin(), exams.end(),
              [](const Exam *left, const Exam *right) {
                  if (left->getDate() != right->getDate())
                      return left->getDate() < right->getDate();
                  return left->getId() < right->getId();
              });
    return exams;
}

void rankScholarshipsByYearGpa(const std::vector<ScholarshipRow> &rows,
                               std::vector<int> &ranks)
{
    ranks.assign(rows.size(), 0);
    std::vector<size_t> order(rows.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&rows](size_t a, size_t b) {
        return rows[a].yearGpa > rows[b].yearGpa;
    });
    int rank = 0;
    double previous = 0.0;
    for (size_t i = 0; i < order.size(); ++i)
    {
        if (i == 0 || rows[order[i]].yearGpa != previous)
        {
            rank = static_cast<int>(i) + 1;
            previous = rows[order[i]].yearGpa;
        }
        ranks[order[i]] = rank;
    }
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

WarningLevel AcademicService::evaluateWarning(double failedCredits) const
{
    if (failedCredits >= policy_.redFailedCredits)
        return WarningLevel::Red;
    if (failedCredits >= policy_.orangeFailedCredits)
        return WarningLevel::Orange;
    if (failedCredits >= policy_.yellowFailedCredits)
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
                                      AcademicOverview &out) const
{
    out = AcademicOverview();
    if (!user.isStudent())
        return Result::fail("越权：该功能仅供学生查看本人学业数据");

    const Student *student = repo_.findStudent(user.linkId);
    if (student == 0)
        return Result::fail("学生信息不存在: " + user.linkId);
    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
        return Result::fail("学生所在班级不存在");

    out.studentId = student->getId();
    out.studentName = student->getName();
    out.classId = cls->getId();
    out.className = cls->getName();

    std::vector<const Exam *> exams = collectAllExams(repo_);
    GradeSummary summary = summarizeStudent(repo_, student->getId(), exams,
                                             policy_);

    // 课程明细：全部学期，按学期顺序，每行保留所属学期。
    for (size_t i = 0; i < exams.size(); ++i)
    {
        const Exam &exam = *exams[i];
        const std::vector<std::string> &subjectIds = exam.getSubjectIds();
        for (size_t k = 0; k < subjectIds.size(); ++k)
        {
            const Subject *subject = repo_.findSubject(subjectIds[k]);
            if (subject == 0)
                continue;

            CourseAcademicRow row;
            row.examId = exam.getId();
            row.examName = exam.getName();
            row.examDate = exam.getDate();
            row.subjectId = subject->getId();
            row.subjectName = subject->getName();
            row.fullMark = subject->getFullMark();
            row.passMark = subject->getPassMark();
            row.credit = subject->getCredit();

            const ScoreRecord *record =
                repo_.findScore(student->getId(), exam.getId(),
                                subjectIds[k]);
            row.hasRecord = record != 0;
            if (record == 0)
            {
                row.status = ScoreStatus::Normal;
                row.score = 0;
            }
            else if (!record->isNormal())
            {
                row.status = ScoreStatus::Absent;
                row.score = -1;
            }
            else
            {
                row.status = ScoreStatus::Normal;
                row.score = record->getScore();
                row.gradePoint = gradePointOf(record->getScore(),
                                              subject->getFullMark(),
                                              subject->getPassMark());
                row.passed = record->getScore() >= subject->getPassMark();
            }
            out.courses.push_back(row);
        }
    }

    out.complete = summary.complete();
    out.gpa = summary.gpa();
    out.average = summary.average();
    out.totalCredits = summary.creditSum;
    out.earnedCredits = summary.earnedCredits;
    out.courseCount = summary.courseCount;
    out.normalCount = summary.normalCount;
    out.failedCount = summary.failedCount;

    // 累计班级排名：只纳入全部学期课程均有正常成绩的同班学生。
    std::vector<const Student *> students = repo_.studentsOfClass(cls->getId());
    std::vector<std::pair<double, std::string> > gpaItems;
    std::vector<std::pair<double, std::string> > averageItems;
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *other = students[i];
        GradeSummary otherSummary = summarizeStudent(
            repo_, other->getId(), exams, policy_);
        if (!otherSummary.complete())
            continue;
        gpaItems.push_back(
            std::make_pair(otherSummary.gpa(), other->getId()));
        averageItems.push_back(
            std::make_pair(otherSummary.average(), other->getId()));
    }
    out.participantCount = static_cast<int>(gpaItems.size());

    std::stable_sort(gpaItems.begin(), gpaItems.end(),
                     [](const std::pair<double, std::string> &a,
                        const std::pair<double, std::string> &b) {
                         return a.first > b.first;
                     });
    std::stable_sort(averageItems.begin(), averageItems.end(),
                     [](const std::pair<double, std::string> &a,
                        const std::pair<double, std::string> &b) {
                         return a.first > b.first;
                     });

    int rank = 0;
    double previous = 0.0;
    for (size_t i = 0; i < gpaItems.size(); ++i)
    {
        if (i == 0 || gpaItems[i].first != previous)
        {
            rank = static_cast<int>(i) + 1;
            previous = gpaItems[i].first;
        }
        if (gpaItems[i].second == student->getId())
            out.gpaRank = rank;
    }
    rank = 0;
    previous = 0.0;
    for (size_t i = 0; i < averageItems.size(); ++i)
    {
        if (i == 0 || averageItems[i].first != previous)
        {
            rank = static_cast<int>(i) + 1;
            previous = averageItems[i].first;
        }
        if (averageItems[i].second == student->getId())
            out.averageRank = rank;
    }

    out.note = "绩点为全部学期正常课程成绩按学分加权累计计算"
               "（Σ学分×绩点 / Σ学分）；课程明细按学期列出；"
               "累计排名只纳入全部学期课程均有正常成绩的同班学生；"
               "缺考/未录入不计入绩点。";
    return Result::ok();
}

Result AcademicService::assessWarning(const SessionUser &user,
                                      const std::string &classId,
                                      WarningBoard &out) const
{
    out = WarningBoard();
    Result accessResult =
        access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!accessResult.success)
        return accessResult;

    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在: " + classId);

    out.classId = cls->getId();
    out.className = cls->getName();

    std::vector<const Exam *> exams = collectAllExams(repo_);
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        GradeSummary summary =
            summarizeStudent(repo_, student->getId(), exams, policy_);
        if (summary.normalCount == 0 && summary.absentCount == 0)
        {
            out.excluded.push_back(student->getName() + "（" +
                                   student->getId() +
                                   "）：暂无成绩记录");
            continue;
        }

        WarningRow row;
        row.studentId = student->getId();
        row.studentName = student->getName();
        row.cumulativeAverage = summary.average();
        row.cumulativeGpa = summary.gpa();
        row.failedCredits = summary.failedCredits;
        row.failedCount = summary.failedCount;
        row.missingCount = summary.missingCount;
        row.warning = evaluateWarning(row.failedCredits);
        out.rows.push_back(row);
    }

    out.participantCount = static_cast<int>(out.rows.size());
    std::stable_sort(out.rows.begin(), out.rows.end(),
                     [](const WarningRow &a, const WarningRow &b) {
                         if (a.failedCredits != b.failedCredits)
                             return a.failedCredits > b.failedCredits;
                         if (a.cumulativeGpa != b.cumulativeGpa)
                             return a.cumulativeGpa < b.cumulativeGpa;
                         return a.studentId < b.studentId;
                     });

    std::ostringstream note;
    note << "学业预警按学生入学以来累计挂科学分评定；挂科学分包含正常成绩低于"
         << "及格线的课程学分和缺考课程学分，未录入课程暂不计入并在行内标注。"
         << "红色预警：累计挂科学分≥" << policy_.redFailedCredits
         << "；橙色：≥" << policy_.orangeFailedCredits
         << "；黄色：≥" << policy_.yellowFailedCredits << "。";
    out.note = note.str();
    return Result::ok();
}

std::vector<std::string> AcademicService::academicYears() const
{
    std::vector<std::string> years;
    std::vector<const Exam *> exams = collectAllExams(repo_);
    for (size_t i = 0; i < exams.size(); ++i)
    {
        std::string year = academicYearOf(*exams[i]);
        if (std::find(years.begin(), years.end(), year) == years.end())
            years.push_back(year);
    }
    return years;
}

Result AcademicService::assessScholarship(const SessionUser &user,
                                          const std::string &classId,
                                          const std::string &academicYear,
                                          ScholarshipBoard &out) const
{
    out = ScholarshipBoard();
    Result accessResult =
        access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!accessResult.success)
        return accessResult;

    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在: " + classId);
    if (academicYear.empty())
        return Result::fail("学年不能为空");

    std::vector<const Exam *> yearExams = collectYearExams(repo_, academicYear);
    if (yearExams.empty())
        return Result::fail("学年不存在: " + academicYear);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.academicYear = academicYear;

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        GradeSummary year = summarizeStudent(repo_, student->getId(),
                                             yearExams, policy_);
        if (!year.complete())
        {
            out.excluded.push_back(student->getName() + "（" +
                                   student->getId() +
                                   "）：学年成绩不齐（缺考/未录入）");
            continue;
        }

        ScholarshipRow row;
        row.studentId = student->getId();
        row.studentName = student->getName();
        row.yearAverage = year.average();
        row.yearGpa = year.gpa();
        row.failedCount = year.failedCount;
        out.rows.push_back(row);
    }

    out.participantCount = static_cast<int>(out.rows.size());
    std::vector<int> ranks;
    rankScholarshipsByYearGpa(out.rows, ranks);
    for (size_t i = 0; i < out.rows.size(); ++i)
    {
        ScholarshipRow &row = out.rows[i];
        row.yearRank = ranks[i];
        row.scholarship = evaluateScholarship(
            row.yearGpa, row.failedCount, row.yearRank, out.participantCount);
    }

    std::stable_sort(out.rows.begin(), out.rows.end(),
                     [](const ScholarshipRow &a, const ScholarshipRow &b) {
                         if (a.yearRank != b.yearRank)
                             return a.yearRank < b.yearRank;
                         if (a.yearGpa != b.yearGpa)
                             return a.yearGpa > b.yearGpa;
                         return a.studentId < b.studentId;
                     });

    std::ostringstream note;
    note << "奖学金按 " << out.academicYear
         << " 全部学期累计评定；仅纳入学年所有课程均有正常成绩的学生，"
         << "缺考/未录入单列。要求学年无挂科，按学年绩点与学年排名分档："
         << "一等奖学金绩点≥" << policy_.firstScholarshipGpa
         << " 且排名前 "
         << static_cast<int>(policy_.firstScholarshipTopRatio * 100 + 0.5)
         << "%，二等奖学金绩点≥" << policy_.secondScholarshipGpa
         << " 且排名前 "
         << static_cast<int>(policy_.secondScholarshipTopRatio * 100 + 0.5)
         << "%，三等奖学金绩点≥" << policy_.thirdScholarshipGpa
         << " 且排名前 "
         << static_cast<int>(policy_.thirdScholarshipTopRatio * 100 + 0.5)
         << "%。";
    out.note = note.str();
    return Result::ok();
}

} // namespace gradehub
