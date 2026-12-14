// ============================================================
//  ExportService.cpp
//  说明：导出文件不依赖数据库或第三方库，第一行写明用途和生成时间，
//        数据区使用制表符分隔；导出目录不存在时自动创建。
// ============================================================

#include "ExportService.h"

#include "../core/FileIO.h"
#include "../core/TextUtil.h"

#include <ctime>
#include <sstream>
#include <vector>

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
        return Result::fail("越权：该导出仅限教师或管理员");

    const Teacher *teacher = repo.findTeacher(user.linkId);
    if (teacher == 0)
        return Result::fail("教师信息不存在: " + user.linkId);
    if (!teacher->teaches(classId))
        return Result::fail("越权：您不任教该班级");
    return Result::ok();
}

std::string nowStamp()
{
    std::time_t current = std::time(0);
    std::tm *local = std::localtime(&current);
    if (local == 0)
        return "unknown_time";

    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", local) == 0)
        return "unknown_time";
    return buffer;
}

std::string scoreText(const ScoreRecord *record)
{
    if (record == 0)
        return "未录入";
    if (!record->isNormal())
        return "缺考";
    std::ostringstream oss;
    oss << record->getScore();
    return oss.str();
}

std::string rankingMetricName(RankMetric metric)
{
    if (metric == RankMetric::Total)
        return "总分";
    if (metric == RankMetric::Average)
        return "平均分";
    return "单科";
}

} // namespace

ExportService::ExportService(const Repository &repo,
                             const RankingService &rankings,
                             const StatisticsService &stats,
                             const TrendService &trends,
                             const std::string &exportDir)
    : repo_(repo), rankings_(rankings), stats_(stats), trends_(trends),
      exportDir_(exportDir)
{
    if (exportDir_.empty())
        exportDir_ = "exports";
    while (exportDir_.size() > 1 &&
           (exportDir_[exportDir_.size() - 1] == '/' ||
            exportDir_[exportDir_.size() - 1] == '\\'))
        exportDir_.erase(exportDir_.size() - 1);
}

Result ExportService::writeText(const std::string &baseName,
                                const std::string &content,
                                std::string &outPath) const
{
    std::string error;
    if (!fileio::ensureDirectory(exportDir_, error))
        return Result::fail("无法创建导出目录: " + error);

    std::string base = exportDir_ + "/" + sanitizeFileName(baseName) + "_" +
                       nowStamp();
    std::string path = base + ".txt";
    int suffix = 2;
    while (fileio::pathExists(path))
    {
        std::ostringstream candidate;
        candidate << base << "_" << suffix++ << ".txt";
        path = candidate.str();
    }

    if (!fileio::writeFile(path, ensureUtf8Bom(content), error))
        return Result::fail("导出文件写入失败: " + error);
    outPath = path;
    return Result::ok("文件已导出: " + path);
}

Result ExportService::exportStudentReport(const SessionUser &user,
                                          const std::string &subjectId,
                                          std::string &outPath) const
{
    if (!user.isStudent())
        return Result::fail("越权：个人成绩报表仅供学生本人导出");
    const Student *student = repo_.findStudent(user.linkId);
    if (student == 0)
        return Result::fail("学生信息不存在: " + user.linkId);
    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
        return Result::fail("学生所在班级不存在");

    const Subject *filterSubject = 0;
    if (!subjectId.empty())
    {
        filterSubject = repo_.findSubject(subjectId);
        if (filterSubject == 0)
            return Result::fail("科目不存在: " + subjectId);
    }

    std::ostringstream out;
    out << "# GradeHub 个人成绩报表\n"
        << "# 学号\t" << student->getId() << "\n"
        << "# 姓名\t" << student->getName() << "\n"
        << "# 班级\t" << cls->getName() << "\n"
        << "# 范围\t"
        << (filterSubject == 0 ? "全部成绩" : filterSubject->getName()) << "\n"
        << "# 说明\t成绩状态区分正常/缺考/未录入；缺考和未录入不计入总分。\n"
        << "考试日期\t考试\t科目\t成绩\t状态\t及格线\n";

    std::vector<Exam> exams = trends_.sortedExams();
    for (size_t i = 0; i < exams.size(); ++i)
    {
        const std::vector<std::string> &subjectIds = exams[i].getSubjectIds();
        for (size_t k = 0; k < subjectIds.size(); ++k)
        {
            if (!subjectId.empty() && subjectIds[k] != subjectId)
                continue;
            const Subject *subject = repo_.findSubject(subjectIds[k]);
            if (subject == 0)
                continue;
            const ScoreRecord *record =
                repo_.findScore(student->getId(), exams[i].getId(),
                                subject->getId());
            out << exams[i].getDate() << '\t' << exams[i].getName() << '\t'
                << subject->getName() << '\t' << scoreText(record) << '\t'
                << (record == 0
                        ? "未录入"
                        : (record->isNormal() ? "正常" : "缺考"))
                << '\t' << subject->getPassMark() << '\n';
        }
    }

    std::string base = "个人成绩_" + student->getName();
    if (filterSubject != 0)
        base += "_" + filterSubject->getName();
    return writeText(base, out.str(), outPath);
}

Result ExportService::exportClassStudents(const SessionUser &user,
                                          const std::string &classId,
                                          std::string &outPath) const
{
    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    std::ostringstream out;
    out << "# GradeHub 班级学生信息\n"
        << "# 班级\t" << cls->getName() << "\n"
        << "学号\t姓名\t性别\t年级\t班级\t联系方式\n";
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        out << student->getId() << '\t' << student->getName() << '\t'
            << student->getGender() << '\t' << student->getGrade() << '\t'
            << cls->getName() << '\t' << student->getPhone() << '\n';
    }
    return writeText("学生信息_" + cls->getName(), out.str(), outPath);
}

Result ExportService::exportClassGrades(const SessionUser &user,
                                        const std::string &classId,
                                        const std::string &examId,
                                        std::string &outPath) const
{
    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    std::ostringstream out;
    out << "# GradeHub 班级全科成绩单\n"
        << "# 班级\t" << cls->getName() << "\n"
        << "# 考试\t" << exam->getName() << "\n"
        << "学号\t姓名";
    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(subjectIds[i]);
        out << '\t' << (subject != 0 ? subject->getName() : subjectIds[i]);
    }
    out << "\n";

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        out << students[i]->getId() << '\t' << students[i]->getName();
        for (size_t k = 0; k < subjectIds.size(); ++k)
            out << '\t'
                << scoreText(repo_.findScore(students[i]->getId(), examId,
                                             subjectIds[k]));
        out << "\n";
    }
    return writeText("全科成绩单_" + cls->getName() + "_" + exam->getName(),
                     out.str(), outPath);
}

Result ExportService::exportClassRankings(const SessionUser &user,
                                          const std::string &classId,
                                          const std::string &examId,
                                          std::string &outPath) const
{
    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    std::ostringstream out;
    out << "# GradeHub 班级排名表\n"
        << "# 班级\t" << cls->getName() << "\n"
        << "# 考试\t" << exam->getName() << "\n";

    std::vector<RankMetric> metrics;
    metrics.push_back(RankMetric::Total);
    metrics.push_back(RankMetric::Average);
    for (size_t i = 0; i < exam->getSubjectIds().size(); ++i)
        metrics.push_back(RankMetric::Subject);

    for (size_t i = 0; i < metrics.size(); ++i)
    {
        std::string subjectId;
        if (metrics[i] == RankMetric::Subject)
            subjectId = exam->getSubjectIds()[i - 2];

        RankingResult ranking;
        Result built = rankings_.build(user, classId, examId, metrics[i],
                                       subjectId, SortOrder::Descending,
                                       ranking);
        if (!built.success)
            return built;
        out << "\n# " << rankingMetricName(metrics[i]);
        if (metrics[i] == RankMetric::Subject)
            out << " " << ranking.subjectName;
        out << "\n名次\t学号\t姓名\t指标值\n";
        for (size_t k = 0; k < ranking.rows.size(); ++k)
        {
            const RankRow &row = ranking.rows[k];
            out << row.rank << '\t' << row.studentId << '\t'
                << row.studentName << '\t'
                << formatFixed(row.metric,
                               metrics[i] == RankMetric::Average ? 2 : 0)
                << '\n';
        }
        for (size_t k = 0; k < ranking.excluded.size(); ++k)
            out << "-\t-\t" << ranking.excluded[k] << "\t未参与\n";
    }
    return writeText("排名表_" + cls->getName() + "_" + exam->getName(),
                     out.str(), outPath);
}

Result ExportService::exportClassStatistics(const SessionUser &user,
                                            const std::string &classId,
                                            const std::string &examId,
                                            std::string &outPath) const
{
    Result access = checkTeacherScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    std::ostringstream out;
    out << "# GradeHub 班级统计报表\n"
        << "# 班级\t" << cls->getName() << "\n"
        << "# 考试\t" << exam->getName() << "\n"
        << "科目\t班级人数\t实考人数\t缺考\t未录入\t平均分\t最高分\t最低分"
           "\t及格人数\t不及格人数\t及格率\n";

    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        SubjectStatistics one;
        Result computed =
            stats_.compute(user, classId, examId, subjectIds[i], one);
        if (!computed.success)
            return computed;
        out << one.subjectName << '\t' << one.classStudentCount << '\t'
            << one.participantCount << '\t' << one.absentCount << '\t'
            << one.missingCount << '\t'
            << (one.hasScores ? formatFixed(one.average, 2) : "—") << '\t'
            << (one.hasScores ? formatFixed(one.highest, 0) : "—") << '\t'
            << (one.hasScores ? formatFixed(one.lowest, 0) : "—") << '\t'
            << one.passCount << '\t' << one.failCount << '\t'
            << (one.hasScores ? formatFixed(one.passRate, 1) + "%" : "—")
            << '\n';
    }
    return writeText("统计报表_" + cls->getName() + "_" + exam->getName(),
                     out.str(), outPath);
}

} // namespace gradehub
