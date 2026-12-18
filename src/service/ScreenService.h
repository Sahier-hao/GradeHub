// ============================================================
//  ScreenService.h
//  说明：（五）4 多条件组合筛选。按班级、学期、科目、分数段、关键字、状态
//        组合过滤成绩记录，并支持多列稳定排序（只排结果下标，不改原数据）。
// ============================================================

#ifndef GRADEHUB_SERVICE_SCREENSERVICE_H
#define GRADEHUB_SERVICE_SCREENSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"
#include "StatisticsService.h"

namespace gradehub
{

struct ScreenFilter
{
    std::vector<std::string> classIds;    // 空 = 全部可见班级
    std::string examId;                   // 空 = 全部学期
    std::vector<std::string> subjectIds;  // 空 = 学期内全部科目
    std::string keyword;                  // 学号/姓名模糊匹配（不区分大小写）
    // "" 全部 / normal 正常 / absent 缺考 / missing 未录入
    // failed 不及格 / passed 及格（均要求有正常成绩）
    std::string status;
    int minScore;                         // 分数段，含端点
    int maxScore;

    ScreenFilter() : minScore(0), maxScore(100) {}
};

struct ScreenRow
{
    std::string studentId;
    std::string studentName;
    std::string classId;
    std::string className;
    std::string examId;
    std::string examName;
    std::string subjectId;
    std::string subjectName;
    bool hasRecord;
    ScoreStatus scoreStatus;
    int score; // 正常成绩为 0-100；缺考/未录入为 -1
    int passMark; // 所属课程及格线

    ScreenRow()
        : hasRecord(false), scoreStatus(ScoreStatus::Normal), score(-1),
          passMark(60) {}
};

// 多条件筛选结果汇总：把筛选后的成绩记录当作一个整体分析。
struct ScreenSummary
{
    int totalCount;
    int normalCount;
    int absentCount;
    int missingCount;
    int passedCount;
    int failedCount;
    bool hasScores;
    double average;
    double passRate;
    double excellentRate;
    Distribution distribution;

    ScreenSummary()
        : totalCount(0), normalCount(0), absentCount(0), missingCount(0),
          passedCount(0), failedCount(0), hasScores(false), average(0.0),
          passRate(0.0), excellentRate(0.0) {}
};

// 排序字段：1 学号、2 姓名、3 班级、4 科目、5 分数、6 学期。
struct ScreenSortKey
{
    int field;
    bool ascending;
    ScreenSortKey(int f, bool asc) : field(f), ascending(asc) {}
};

class ScreenService
{
public:
    explicit ScreenService(const Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    Result screen(const SessionUser &user, const ScreenFilter &filter,
                  const std::vector<ScreenSortKey> &sortKeys,
                  std::vector<ScreenRow> &out) const;

    // 把筛选结果写成 UTF-8 BOM 的制表符 TXT（复用“分类导出”的格式约定）。
    Result exportRows(const SessionUser &user,
                      const std::vector<ScreenRow> &rows,
                      const std::string &path) const;

    static std::string fieldName(int field);
    static std::string statusText(const ScreenRow &row);
    static ScreenSummary summarize(const std::vector<ScreenRow> &rows);

private:
    bool classVisible(const SessionUser &user,
                      const std::string &classId) const;
    void logEvent(const SessionUser &user, const std::string &action,
                  const std::string &target, const std::string &result,
                  const std::string &detail) const;

    const Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_SCREENSERVICE_H
