// ============================================================
//  ExportService.cpp
//  说明：导出文件不依赖数据库或第三方库，按业务类别分子目录存储；
//        第一行写明用途，数据区使用经 sanitizeTsvField 清洗的制表符分隔文本；
//        导出成功或失败均通过 ILogger 记录审计日志。
// ============================================================

#include "ExportService.h"

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
#include "AccessGuard.h"

#include <sstream>
#include <vector>

namespace gradehub
{

namespace
{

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

bool endsWithSegment(const std::string &dir, const std::string &segment)
{
    if (dir == segment)
        return true;
    if (dir.size() <= segment.size())
        return false;
    size_t pos = dir.size() - segment.size();
    char sep = dir[pos - 1];
    return (sep == '/' || sep == '\\') && dir.substr(pos) == segment;
}

} // namespace

ExportService::ExportService(const Repository &repo,
                             const RankingService &rankings,
                             const StatisticsService &stats,
                             const TrendService &trends,
                             const std::string &exportDir, ILogger *logger)
    : repo_(repo), rankings_(rankings), stats_(stats), trends_(trends),
      exportDir_(exportDir), logger_(logger)
{
    if (exportDir_.empty())
        exportDir_ = "exports";
    while (exportDir_.size() > 1 &&
           (exportDir_[exportDir_.size() - 1] == '/' ||
            exportDir_[exportDir_.size() - 1] == '\\'))
        exportDir_.erase(exportDir_.size() - 1);
}

void ExportService::logEvent(const SessionUser &user,
                             const std::string &target,
                             const std::string &result,
                             const std::string &detail) const
{
    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), "数据导出",
                        target, result, detail);
    }
}

std::string ExportService::resolveCategoryDir(const std::string &category) const
{
    if (category.empty() || endsWithSegment(exportDir_, category))
        return exportDir_;
    return exportDir_ + "/" + category;
}

Result ExportService::writeText(const SessionUser &user,
                                const std::string &category,
                                const std::string &baseName,
                                const std::string &content,
                                std::string &outPath) const
{
    const std::string targetDir = resolveCategoryDir(category);
    std::string error;
    if (!fileio::ensureDirectory(targetDir, error))
    {
        logEvent(user, baseName, "失败", error);
        return Result::fail("无法创建导出目录: " + error);
    }

    std::string base = targetDir + "/" + sanitizeFileName(baseName) + "_" +
                       formatNowStamp();
    std::string path = base + ".txt";
    int suffix = 2;
    while (fileio::pathExists(path))
    {
        std::ostringstream candidate;
        candidate << base << "_" << suffix++ << ".txt";
        path = candidate.str();
    }

    if (!fileio::writeFile(path, ensureUtf8Bom(content), error))
    {
        logEvent(user, baseName, "失败", error);
        return Result::fail("导出文件写入失败: " + error);
    }
    outPath = path;
    logEvent(user, baseName, "成功", path);
    return Result::ok("文件已导出: " + path);
}

Result ExportService::exportStudentReport(const SessionUser &user,
                                          const std::string &subjectId,
                                          std::string &outPath) const
{
    if (!user.isStudent())
    {
        logEvent(user, "个人成绩", "失败", "非学生角色导出个人成绩");
        return Result::fail("越权：个人成绩报表仅供学生本人导出");
    }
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
        << "# 学号\t" << sanitizeTsvField(student->getId()) << "\n"
        << "# 姓名\t" << sanitizeTsvField(student->getName()) << "\n"
        << "# 班级\t" << sanitizeTsvField(cls->getName()) << "\n"
        << "# 范围\t"
        << (filterSubject == 0 ? "全部成绩"
                               : sanitizeTsvField(filterSubject->getName()))
        << "\n"
        << "# 说明\t成绩状态区分正常/缺考/未录入；缺考和未录入不计入总分。\n"
        << "学期日期\t学期\t科目\t成绩\t状态\t及格线\n";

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
            out << sanitizeTsvField(exams[i].getDate()) << '\t'
                << sanitizeTsvField(exams[i].getName()) << '\t'
                << sanitizeTsvField(subject->getName()) << '\t'
                << scoreText(record) << '\t'
                << (record == 0
                        ? "未录入"
                        : (record->isNormal() ? "正常" : "缺考"))
                << '\t' << subject->getPassMark() << '\n';
        }
    }

    std::string base = "个人成绩_" + student->getName();
    if (filterSubject != 0)
        base += "_" + filterSubject->getName();
    return writeText(user, "个人成绩", base, out.str(), outPath);
}

Result ExportService::exportClassStudents(const SessionUser &user,
                                          const std::string &classId,
                                          std::string &outPath) const
{
    Result accessResult = access::requireTeacherOrAdminForClass(
        repo_, user, classId, "越权：该导出仅限教师或管理员");
    if (!accessResult.success)
    {
        logEvent(user, "学生信息:" + classId, "失败", accessResult.message);
        return accessResult;
    }

    const ClassGroup *cls = repo_.findClass(classId);
    std::ostringstream out;
    out << "# GradeHub 班级学生信息\n"
        << "# 班级\t" << sanitizeTsvField(cls->getName()) << "\n"
        << "学号\t姓名\t性别\t入学年份\t班级\t联系方式\n";
    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        out << sanitizeTsvField(student->getId()) << '\t'
            << sanitizeTsvField(student->getName()) << '\t'
            << sanitizeTsvField(student->getGender()) << '\t'
            << student->getGrade() << '\t' << sanitizeTsvField(cls->getName())
            << '\t' << sanitizeTsvField(student->getPhone()) << '\n';
    }
    return writeText(user, "学生信息", "学生信息_" + cls->getName(), out.str(),
                     outPath);
}

Result ExportService::exportClassGrades(const SessionUser &user,
                                        const std::string &classId,
                                        const std::string &examId,
                                        std::string &outPath) const
{
    Result accessResult = access::requireTeacherOrAdminForClass(
        repo_, user, classId, "越权：该导出仅限教师或管理员");
    if (!accessResult.success)
    {
        logEvent(user, "全科成绩单:" + classId, "失败", accessResult.message);
        return accessResult;
    }

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);

    std::ostringstream out;
    out << "# GradeHub 班级全科成绩单\n"
        << "# 班级\t" << sanitizeTsvField(cls->getName()) << "\n"
        << "# 学期\t" << sanitizeTsvField(exam->getName()) << "\n"
        << "学号\t姓名";
    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(subjectIds[i]);
        out << '\t'
            << sanitizeTsvField(subject != 0 ? subject->getName()
                                             : subjectIds[i]);
    }
    out << "\n";

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        out << sanitizeTsvField(students[i]->getId()) << '\t'
            << sanitizeTsvField(students[i]->getName());
        for (size_t k = 0; k < subjectIds.size(); ++k)
            out << '\t'
                << scoreText(repo_.findScore(students[i]->getId(), examId,
                                             subjectIds[k]));
        out << "\n";
    }
    return writeText(user, "全科成绩单",
                     "全科成绩单_" + cls->getName() + "_" + exam->getName(),
                     out.str(), outPath);
}

Result ExportService::exportClassRankings(const SessionUser &user,
                                          const std::string &classId,
                                          const std::string &examId,
                                          std::string &outPath) const
{
    Result accessResult = access::requireTeacherOrAdminForClass(
        repo_, user, classId, "越权：该导出仅限教师或管理员");
    if (!accessResult.success)
    {
        logEvent(user, "排名表:" + classId, "失败", accessResult.message);
        return accessResult;
    }

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);

    std::ostringstream out;
    out << "# GradeHub 班级排名表\n"
        << "# 班级\t" << sanitizeTsvField(cls->getName()) << "\n"
        << "# 学期\t" << sanitizeTsvField(exam->getName()) << "\n";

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
            out << " " << sanitizeTsvField(ranking.subjectName);
        out << "\n名次\t学号\t姓名\t指标值\n";
        for (size_t k = 0; k < ranking.rows.size(); ++k)
        {
            const RankRow &row = ranking.rows[k];
            out << row.rank << '\t' << sanitizeTsvField(row.studentId) << '\t'
                << sanitizeTsvField(row.studentName) << '\t'
                << formatFixed(row.metric,
                               metrics[i] == RankMetric::Average ? 2 : 0)
                << '\n';
        }
        for (size_t k = 0; k < ranking.excluded.size(); ++k)
            out << "-\t-\t" << sanitizeTsvField(ranking.excluded[k])
                << "\t未参与\n";
    }
    return writeText(user, "排名表",
                     "排名表_" + cls->getName() + "_" + exam->getName(),
                     out.str(), outPath);
}

Result ExportService::exportClassStatistics(const SessionUser &user,
                                            const std::string &classId,
                                            const std::string &examId,
                                            std::string &outPath) const
{
    Result accessResult = access::requireTeacherOrAdminForClass(
        repo_, user, classId, "越权：该导出仅限教师或管理员");
    if (!accessResult.success)
    {
        logEvent(user, "统计报表:" + classId, "失败", accessResult.message);
        return accessResult;
    }

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("学期不存在: " + examId);

    std::ostringstream out;
    out << "# GradeHub 班级统计报表\n"
        << "# 班级\t" << sanitizeTsvField(cls->getName()) << "\n"
        << "# 学期\t" << sanitizeTsvField(exam->getName()) << "\n"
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
        out << sanitizeTsvField(one.subjectName) << '\t'
            << one.classStudentCount << '\t' << one.participantCount << '\t'
            << one.absentCount << '\t' << one.missingCount << '\t'
            << (one.hasScores ? formatFixed(one.average, 2) : "—") << '\t'
            << (one.hasScores ? formatFixed(one.highest, 0) : "—") << '\t'
            << (one.hasScores ? formatFixed(one.lowest, 0) : "—") << '\t'
            << one.passCount << '\t' << one.failCount << '\t'
            << (one.hasScores ? formatFixed(one.passRate, 1) + "%" : "—")
            << '\n';
    }
    return writeText(user, "统计报表",
                     "统计报表_" + cls->getName() + "_" + exam->getName(),
                     out.str(), outPath);
}

} // namespace gradehub
