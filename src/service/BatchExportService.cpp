// ============================================================
//  BatchExportService.cpp
// ============================================================

#include "BatchExportService.h"

#include <ctime>
#include <sstream>

#include "../core/FileIO.h"
#include "ExportService.h"

namespace gradehub
{

namespace
{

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

} // namespace

BatchExportService::BatchExportService(const Repository &repo,
                                       const RankingService &rankings,
                                       const StatisticsService &stats,
                                       const TrendService &trends,
                                       LogService &logs,
                                       const std::string &exportDir)
    : repo_(repo), rankings_(rankings), stats_(stats), trends_(trends),
      logs_(logs), exportDir_(exportDir)
{
    if (exportDir_.empty())
        exportDir_ = "exports";
    while (exportDir_.size() > 1 &&
           (exportDir_[exportDir_.size() - 1] == '/' ||
            exportDir_[exportDir_.size() - 1] == '\\'))
        exportDir_.erase(exportDir_.size() - 1);
}

Result BatchExportService::requireTeacherOrAdmin(const SessionUser &actor) const
{
    if (actor.isAdmin() || actor.isTeacher())
        return Result::ok();
    return Result::fail("越权：批量导出仅限教师或管理员");
}

std::vector<std::string> BatchExportService::targetClassIds(
    const SessionUser &actor) const
{
    std::vector<std::string> ids;
    if (actor.isAdmin())
    {
        for (size_t i = 0; i < repo_.data().classes.size(); ++i)
            ids.push_back(repo_.data().classes[i].getId());
        return ids;
    }
    if (actor.isTeacher())
    {
        const Teacher *teacher = repo_.findTeacher(actor.linkId);
        if (teacher == 0)
            return ids;
        const std::vector<std::string> &taught = teacher->getClassIds();
        for (size_t i = 0; i < taught.size(); ++i)
        {
            if (repo_.findClass(taught[i]) != 0)
                ids.push_back(taught[i]);
        }
    }
    return ids;
}

Result BatchExportService::exportStudentInfo(
    const SessionUser &actor, std::vector<std::string> &outPaths) const
{
    outPaths.clear();
    Result guard = requireTeacherOrAdmin(actor);
    if (!guard.success)
        return guard;

    ExportService writer(repo_, rankings_, stats_, trends_,
                         exportDir_ + "/学生信息");
    std::vector<std::string> classes = targetClassIds(actor);
    for (size_t i = 0; i < classes.size(); ++i)
    {
        std::string path;
        Result result = writer.exportClassStudents(actor, classes[i], path);
        if (!result.success)
            return result;
        outPaths.push_back(path);
    }
    std::ostringstream oss;
    oss << "已导出 " << outPaths.size() << " 个班级的学生信息";
    return Result::ok(oss.str());
}

Result BatchExportService::exportGrades(const SessionUser &actor,
                                        const std::string &examId,
                                        std::vector<std::string> &outPaths) const
{
    outPaths.clear();
    Result guard = requireTeacherOrAdmin(actor);
    if (!guard.success)
        return guard;

    ExportService writer(repo_, rankings_, stats_, trends_,
                         exportDir_ + "/全科成绩单");
    std::vector<std::string> classes = targetClassIds(actor);
    for (size_t i = 0; i < classes.size(); ++i)
    {
        std::string path;
        Result result = writer.exportClassGrades(actor, classes[i], examId, path);
        if (!result.success)
            return result;
        outPaths.push_back(path);
    }
    std::ostringstream oss;
    oss << "已导出 " << outPaths.size() << " 个班级的全科成绩单";
    return Result::ok(oss.str());
}

Result BatchExportService::exportRankings(const SessionUser &actor,
                                          const std::string &examId,
                                          std::vector<std::string> &outPaths) const
{
    outPaths.clear();
    Result guard = requireTeacherOrAdmin(actor);
    if (!guard.success)
        return guard;

    ExportService writer(repo_, rankings_, stats_, trends_,
                         exportDir_ + "/排名表");
    std::vector<std::string> classes = targetClassIds(actor);
    for (size_t i = 0; i < classes.size(); ++i)
    {
        std::string path;
        Result result = writer.exportClassRankings(actor, classes[i], examId, path);
        if (!result.success)
            return result;
        outPaths.push_back(path);
    }
    std::ostringstream oss;
    oss << "已导出 " << outPaths.size() << " 个班级的排名表";
    return Result::ok(oss.str());
}

Result BatchExportService::exportStatistics(
    const SessionUser &actor, const std::string &examId,
    std::vector<std::string> &outPaths) const
{
    outPaths.clear();
    Result guard = requireTeacherOrAdmin(actor);
    if (!guard.success)
        return guard;

    ExportService writer(repo_, rankings_, stats_, trends_,
                         exportDir_ + "/统计报表");
    std::vector<std::string> classes = targetClassIds(actor);
    for (size_t i = 0; i < classes.size(); ++i)
    {
        std::string path;
        Result result =
            writer.exportClassStatistics(actor, classes[i], examId, path);
        if (!result.success)
            return result;
        outPaths.push_back(path);
    }
    std::ostringstream oss;
    oss << "已导出 " << outPaths.size() << " 个班级的统计报表";
    return Result::ok(oss.str());
}

Result BatchExportService::exportOperationLogs(
    const SessionUser &actor, std::vector<std::string> &outPaths) const
{
    outPaths.clear();
    Result guard = requireTeacherOrAdmin(actor);
    if (!guard.success)
        return guard;

    std::vector<LogEntry> rows;
    Result queried = logs_.query(actor, LogFilter(), rows);
    if (!queried.success)
        return queried;

    std::string error;
    std::string dir = exportDir_ + "/操作日志";
    if (!fileio::ensureDirectory(dir, error))
        return Result::fail("无法创建导出目录：" + error);
    std::string path = dir + "/操作日志_" + nowStamp() + ".txt";
    int suffix = 2;
    while (fileio::pathExists(path))
    {
        std::ostringstream candidate;
        candidate << dir << "/操作日志_" << nowStamp() << "_" << suffix++ << ".txt";
        path = candidate.str();
    }

    Result exported = logs_.exportRows(actor, rows, path);
    if (!exported.success)
        return exported;
    outPaths.push_back(path);
    std::ostringstream oss;
    oss << "已导出操作日志 " << rows.size() << " 条";
    return Result::ok(oss.str());
}

Result BatchExportService::exportAll(const SessionUser &actor,
                                     const std::string &examId,
                                     std::vector<std::string> &outPaths) const
{
    outPaths.clear();
    Result guard = requireTeacherOrAdmin(actor);
    if (!guard.success)
        return guard;

    std::vector<std::string> steps;
    std::vector<std::string> part;

    Result result = exportStudentInfo(actor, part);
    if (!result.success)
        return result;
    steps.push_back(result.message);
    outPaths.insert(outPaths.end(), part.begin(), part.end());

    result = exportGrades(actor, examId, part);
    if (!result.success)
        return result;
    steps.push_back(result.message);
    outPaths.insert(outPaths.end(), part.begin(), part.end());

    result = exportRankings(actor, examId, part);
    if (!result.success)
        return result;
    steps.push_back(result.message);
    outPaths.insert(outPaths.end(), part.begin(), part.end());

    result = exportStatistics(actor, examId, part);
    if (!result.success)
        return result;
    steps.push_back(result.message);
    outPaths.insert(outPaths.end(), part.begin(), part.end());

    result = exportOperationLogs(actor, part);
    if (!result.success)
        return result;
    steps.push_back(result.message);
    outPaths.insert(outPaths.end(), part.begin(), part.end());

    std::ostringstream oss;
    for (size_t i = 0; i < steps.size(); ++i)
    {
        if (i > 0)
            oss << "；";
        oss << steps[i];
    }
    return Result::ok(oss.str());
}

} // namespace gradehub
