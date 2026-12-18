// ============================================================
//  ImportService.h
//  说明：（四）1 批量导入。解析外部标准成绩文本文件，整批校验通过后再逐条
//        调用 GradeService::setScore / setAbsent 落盘；任何一行不合法都整批拒绝，
//        保证导入要么全部生效、要么原数据不动。
// ============================================================

#ifndef GRADEHUB_SERVICE_IMPORTSERVICE_H
#define GRADEHUB_SERVICE_IMPORTSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "GradeService.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

// 按课程导入时的一行预览：显示当前成绩与将写入的成绩/状态。
struct CourseImportRow
{
    int line;
    std::string studentId;
    std::string studentName;
    int score;
    bool absent;
    bool hasCurrent;
    bool currentNormal;
    int currentScore;

    CourseImportRow()
        : line(0), score(0), absent(false), hasCurrent(false),
          currentNormal(false), currentScore(0) {}
};

class ImportService
{
public:
    ImportService(Repository &repo, GradeService &grades, ILogger *logger = 0)
        : repo_(repo), grades_(grades), logger_(logger) {}

    // 文件格式：UTF-8 文本，制表符或逗号分隔，可有表头与 # 注释行。
    //   4 列：学号  学期编号  科目编号  分数
    //   5 列：学号  学期编号  科目编号  分数  状态（normal/absent，或 正常/缺考）
    //   3 列：学号  科目编号  分数        （学期取 defaultExamId）
    // 分数列写“缺考”/“absent”等价于标记缺考。
    // 导入成功时 importedCount 为本批行数；失败时 report 含出错行号与原因。
    Result importScores(const SessionUser &actor, const std::string &path,
                        const std::string &defaultExamId, int &importedCount,
                        std::string &report);

    // 按课程批量导入：界面已选定班级和课程，文件只需学号与分数。
    //   2 列：学号  分数
    //   3 列：学号  分数  状态（normal/absent，或 正常/缺考）
    //   4 列：学号  姓名  分数  状态
    //   5 列：学号  姓名  分数  状态  当前成绩（模板末尾参考列，可忽略）
    // 所有学生必须属于所选班级，课程学期自动确定；整批校验，失败回滚。
    Result importCourseScores(const SessionUser &actor,
                              const std::string &classId,
                              const std::string &subjectId,
                              const std::string &path, int &importedCount,
                              std::string &report);

    // 只预览不落盘：解析并校验文件，返回每行的当前成绩与待写入成绩。
    Result previewCourseScores(const SessionUser &actor,
                               const std::string &classId,
                               const std::string &subjectId,
                               const std::string &path,
                               std::vector<CourseImportRow> &out) const;

    // 生成按课程导入模板（带学号、姓名、当前成绩参考列）。
    Result writeCourseImportTemplate(const SessionUser &actor,
                                     const std::string &classId,
                                     const std::string &subjectId,
                                     const std::string &path) const;

private:
    void logEvent(const SessionUser &actor, const std::string &action,
                  const std::string &target, const std::string &result,
                  const std::string &detail) const;

    Repository &repo_;
    GradeService &grades_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_IMPORTSERVICE_H
