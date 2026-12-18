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
    return "";
}

std::vector<const Exam *> collectYearExams(const Repository &repo,
                                           const Exam &selected)
{
    std::vector<const Exam *> exams;
    std::string year = academicYearOf(selected);
    if (year.empty())
    {
        exams.push_back(&selected);
        return exams;
    }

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
    double scoreSum;
    double creditSum;
    double pointSum;
    double earnedCredits;

    GradeSummary()
        : courseCount(0), normalCount(0), absentCount(0), missingCount(0),
          failedCount(0), scoreSum(0.0), creditSum(0.0), pointSum(0.0),
          earnedCredits(0.0) {}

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
                ++summary.failedCount;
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

void rankWarningsByAverage(const std::vector<WarningRow> &rows,
                           std::vector<int> &ranks)
{
    ranks.assign(rows.size(), 0);
    std::vector<size_t> order(rows.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&rows](size_t a, size_t b) {
        return rows[a].semesterAverage > rows[b].semesterAverage;
    });
    int rank = 0;
    double previous = 0.0;
    for (size_t i = 0; i < order.size(); ++i)
    {
        if (i == 0 || rows[order[i]].semesterAverage != previous)
        {
            rank = static_cast<int>(i) + 1;
            previous = rows[order[i]].semesterAverage;
        }
        ranks[order[i]] = rank;
    }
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

WarningLevel AcademicService::evaluateWarning(double gpa, int failedCount,
                                              int rank,
                                              int participantCount) const
{
    bool inBottomBand =
        participantCount > 0 && policy_.yellowBottomRatio > 0.0 &&
        rank > 0 &&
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
                                      const std::string &examId,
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
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();

    std::vector<const Exam *> selectedExam(1, exam);
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        GradeSummary semester = summarizeStudent(
            repo_, student->getId(), selectedExam, policy_);
        if (!semester.complete())
        {
            out.excluded.push_back(student->getName() + "（" +
                                   student->getId() +
                                   "）：学期成绩不齐（缺考/未录入）");
            continue;
        }

        WarningRow row;
        row.studentId = student->getId();
        row.studentName = student->getName();
        row.semesterAverage = semester.average();
        row.semesterGpa = semester.gpa();
        row.failedCount = semester.failedCount;
        out.rows.push_back(row);
    }

    out.participantCount = static_cast<int>(out.rows.size());
    std::vector<int> ranks;
    rankWarningsByAverage(out.rows, ranks);
    for (size_t i = 0; i < out.rows.size(); ++i)
    {
        WarningRow &row = out.rows[i];
        row.semesterRank = ranks[i];
        row.warning = evaluateWarning(row.semesterGpa, row.failedCount,
                                      row.semesterRank, out.participantCount);
    }

    std::stable_sort(out.rows.begin(), out.rows.end(),
                     [](const WarningRow &a, const WarningRow &b) {
                         if (a.semesterRank != b.semesterRank)
                             return a.semesterRank < b.semesterRank;
                         if (a.semesterGpa != b.semesterGpa)
                             return a.semesterGpa > b.semesterGpa;
                         return a.studentId < b.studentId;
                     });

    std::ostringstream note;
    note << "学业预警按所选学期评定；仅纳入该学期所有课程均有正常成绩的学生，"
         << "缺考/未录入单列。红色预警：学期挂科≥"
         << policy_.redFailedCount << " 或绩点<" << policy_.redGpaThreshold
         << "；橙色：挂科=" << policy_.orangeFailedCount << " 或绩点<"
         << policy_.orangeGpaThreshold << "；黄色：挂科="
         << policy_.yellowFailedCount << "、绩点<"
         << policy_.yellowGpaThreshold << " 或学期排名处于后 "
         << static_cast<int>(policy_.yellowBottomRatio * 100 + 0.5)
         << "%。";
    out.note = note.str();
    return Result::ok();
}

Result AcademicService::assessScholarship(const SessionUser &user,
                                          const std::string &classId,
                                          const std::string &examId,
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
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();
    out.academicYear = academicYearOf(*exam);
    if (out.academicYear.empty())
        out.academicYear = exam->getName();

    std::vector<const Exam *> yearExams = collectYearExams(repo_, *exam);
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
