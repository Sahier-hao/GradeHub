// ============================================================
//  ConsoleApp.h
//  说明：登录入口与角色分发。登录成功后用基类指针调用会话，
//        学生/教师菜单由虚函数决定，对应实验三的多态菜单。
// ============================================================

#ifndef GRADEHUB_VIEW_CONSOLEAPP_H
#define GRADEHUB_VIEW_CONSOLEAPP_H

#include "../core/Repository.h"
#include "../service/AccountService.h"
#include "../service/AuthService.h"
#include "../service/LogService.h"
#include "../service/AcademicService.h"
#include "../service/ExportService.h"
#include "../service/GradeService.h"
#include "../service/LoginHistoryService.h"
#include "../service/RankingService.h"
#include "../service/ReportService.h"
#include "../service/StatisticsService.h"
#include "../service/StudentService.h"
#include "../service/TrendService.h"

namespace gradehub
{

class ConsoleApp
{
public:
    ConsoleApp(Repository &repo, AuthService &auth, GradeService &grades,
               RankingService &rankings, StatisticsService &stats,
               TrendService &trends, ReportService &reports,
               StudentService &students, AcademicService &academics,
               ExportService &exports, LoginHistoryService &loginHistory,
                AccountService &accounts, LogService &logs)
        : repo_(repo), auth_(auth), grades_(grades), rankings_(rankings),
          stats_(stats), trends_(trends), reports_(reports),
          students_(students), academics_(academics), exports_(exports),
          loginHistory_(loginHistory), accounts_(accounts), logs_(logs) {}

    void run();

private:
    void loginAndRun();

    Repository &repo_;
    AuthService &auth_;
    GradeService &grades_;
    RankingService &rankings_;
    StatisticsService &stats_;
    TrendService &trends_;
    ReportService &reports_;
    StudentService &students_;
    AcademicService &academics_;
    ExportService &exports_;
    LoginHistoryService &loginHistory_;
    AccountService &accounts_;
    LogService &logs_;
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_CONSOLEAPP_H
