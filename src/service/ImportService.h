// ============================================================
//  ImportService.h
//  说明：（四）1 批量导入。解析外部标准成绩文本文件，整批校验通过后再逐条
//        调用 GradeService::setScore / setAbsent 落盘；任何一行不合法都整批拒绝，
//        保证导入要么全部生效、要么原数据不动。
// ============================================================

#ifndef GRADEHUB_SERVICE_IMPORTSERVICE_H
#define GRADEHUB_SERVICE_IMPORTSERVICE_H

#include <string>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "GradeService.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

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
