// ============================================================
//  ConsoleUtil.h
//  说明：控制台输入输出工具。菜单输入一律按“整行”读取，避免
//        cin >> int 失败后残留在缓冲区里导致后续菜单错位。
// ============================================================

#ifndef GRADEHUB_VIEW_CONSOLEUTIL_H
#define GRADEHUB_VIEW_CONSOLEUTIL_H

#include <string>
#include <vector>

#include "../service/AcademicService.h"
#include "../service/CompareService.h"
#include "../service/GradeService.h"
#include "../service/LoginHistoryService.h"
#include "../service/RankingService.h"
#include "../service/ScreenService.h"
#include "../service/StatisticsService.h"
#include "../service/TrendService.h"

namespace gradehub
{

void printRule(char ch = '=', int width = 68);
void printHeader(const std::string &title);

bool isInteractiveStdin();
void pauseIfInteractive(const std::string &prompt = "\n按回车键返回菜单...");

bool readLine(const std::string &prompt, std::string &out);
bool readPassword(const std::string &prompt, std::string &out);
bool readInt(const std::string &prompt, int &out);
bool readIntInRange(const std::string &prompt, int minValue, int maxValue,
                    int &out);
bool readChoiceOrDefault(const std::string &prompt, int minValue, int maxValue,
                         int defaultValue, int &out);

std::string scoreStatusText(bool hasRecord, ScoreStatus status);
std::string signedNumber(int value);
std::string metricText(RankMetric metric, double value);

void printDistribution(const Distribution &distribution);
void printStudentReport(const StudentExamReport &report);
void printRanking(const RankingResult &ranking);
void printStatistics(const SubjectStatistics &stats);
void printStudentTrend(const StudentTrend &trend);
void printClassTrend(const ClassTrend &trend);
void printProgressBoard(const ProgressBoard &board);
void printStudentProfile(const Student &student, const ClassGroup &cls);
void printStudentList(const std::vector<const Student *> &students,
                      const std::string &title);
void printAcademicOverview(const AcademicOverview &overview);
void printWarningBoard(const WarningBoard &board);
void printScholarshipBoard(const ScholarshipBoard &board);
void printScreenSummary(const ScreenSummary &summary);
void printClassCompare(const std::vector<ClassCompareRow> &rows,
                       const std::string &examName,
                       const std::string &subjectName);
void printLoginHistory(const std::vector<LoginHistoryEntry> &entries);

} // namespace gradehub

#endif // GRADEHUB_VIEW_CONSOLEUTIL_H
