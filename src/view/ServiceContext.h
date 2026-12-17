// ============================================================
//  ServiceContext.h
//  说明：应用层服务组装上下文。将各领域服务引用聚合为一个轻量结构体，
//        解决 ConsoleApp 与 UserSession 随模块扩展带来的构造函数参数爆炸。
// ============================================================

#ifndef GRADEHUB_VIEW_SERVICECONTEXT_H
#define GRADEHUB_VIEW_SERVICECONTEXT_H

#include "../core/Repository.h"
#include "../service/AcademicService.h"
#include "../service/AccountService.h"
#include "../service/AuthService.h"
#include "../service/BackupService.h"
#include "../service/BatchExportService.h"
#include "../service/CompareService.h"
#include "../service/DataAdminService.h"
#include "../service/ExportService.h"
#include "../service/GradeService.h"
#include "../service/ImportService.h"
#include "../service/LogService.h"
#include "../service/LoginHistoryService.h"
#include "../service/RankingService.h"
#include "../service/ReportService.h"
#include "../service/ScreenService.h"
#include "../service/StatisticsService.h"
#include "../service/StudentService.h"
#include "../service/TrendService.h"

namespace gradehub
{

struct ServiceContext
{
    Repository &repo;
    AuthService &auth;
    GradeService &grades;
    RankingService &rankings;
    StatisticsService &stats;
    TrendService &trends;
    ReportService &reports;
    StudentService &students;
    AcademicService &academics;
    ExportService &exports;
    LoginHistoryService &loginHistory;
    AccountService &accounts;
    LogService &logs;
    DataAdminService &dataAdmin;
    CompareService &compare;
    ImportService &importer;
    BatchExportService &batchExports;
    ScreenService &screen;
    BackupService &backups;

    ServiceContext(Repository &r, AuthService &au, GradeService &g,
                   RankingService &rk, StatisticsService &st, TrendService &tr,
                   ReportService &rp, StudentService &stu,
                   AcademicService &ac, ExportService &ex,
                   LoginHistoryService &lh, AccountService &acc,
                   LogService &lg, DataAdminService &da, CompareService &cmp,
                   ImportService &imp, BatchExportService &be,
                   ScreenService &scr, BackupService &bk)
        : repo(r), auth(au), grades(g), rankings(rk), stats(st), trends(tr),
          reports(rp), students(stu), academics(ac), exports(ex),
          loginHistory(lh), accounts(acc), logs(lg), dataAdmin(da),
          compare(cmp), importer(imp), batchExports(be), screen(scr),
          backups(bk) {}
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_SERVICECONTEXT_H
