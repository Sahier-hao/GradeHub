// ============================================================
//  main.cpp
//  课程：面向对象程序设计（C++）· 学生成绩管理系统
//  说明：程序入口。默认从 data/ 读取 UTF-8 文本数据；首次运行若数据为空，
//        自动播种演示数据。报表默认写入 reports/。
//  编译：g++ -std=c++11 -Wall -Wextra -O2 ^
//          -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
//          src\main.cpp src\model\Entities.cpp src\core\Repository.cpp ^
//          src\core\FileIO.cpp src\core\TextUtil.cpp ^
//          src\storage\TextDataStore.cpp src\data\DemoData.cpp ^
//          src\service\*.cpp src\view\*.cpp -o build\gradehub.exe
// ============================================================

#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

#include "core/Repository.h"
#include "data/DemoData.h"
#include "service/AccountService.h"
#include "service/BackupService.h"
#include "service/BatchExportService.h"
#include "service/CompareService.h"
#include "service/DataAdminService.h"
#include "service/ImportService.h"
#include "service/LogService.h"
#include "service/AcademicService.h"
#include "service/AuthService.h"
#include "service/ExportService.h"
#include "service/GradeService.h"
#include "service/LoginHistoryService.h"
#include "service/RankingService.h"
#include "service/ReportService.h"
#include "service/ScreenService.h"
#include "service/StatisticsService.h"
#include "service/StudentService.h"
#include "service/TrendService.h"
#include "storage/TextDataStore.h"
#include "view/ConsoleApp.h"

using namespace gradehub;

namespace
{

void enableUtf8Console()
{
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
}

void printUsage()
{
    std::cout << "用法: gradehub [选项]\n"
              << "  --data-dir <目录>    数据目录，默认 data\n"
              << "  --report-dir <目录>  报表目录，默认 reports\n"
              << "  --export-dir <目录>  导出目录，默认 exports\n"
              << "  --log-dir <目录>     操作日志与登录记录目录，默认 logs\n"
              << "  --backup-dir <目录>  数据备份目录，默认 backups\n"
              << "  --seed-only          仅在数据为空时生成演示数据后退出\n"
              << "  --help               显示帮助\n";
}

} // namespace

int main(int argc, char **argv)
{
    enableUtf8Console();

    std::string dataDir = "data";
    std::string reportDir = "reports";
    std::string exportDir = "exports";
    std::string logDir = "logs";
    std::string backupDir = "backups";
    bool seedOnly = false;

    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--data-dir" && i + 1 < argc)
        {
            dataDir = argv[++i];
        }
        else if (arg == "--report-dir" && i + 1 < argc)
        {
            reportDir = argv[++i];
        }
        else if (arg == "--export-dir" && i + 1 < argc)
        {
            exportDir = argv[++i];
        }
        else if (arg == "--log-dir" && i + 1 < argc)
        {
            logDir = argv[++i];
        }
        else if (arg == "--backup-dir" && i + 1 < argc)
        {
            backupDir = argv[++i];
        }
        else if (arg == "--seed-only")
        {
            seedOnly = true;
        }
        else if (arg == "--help")
        {
            printUsage();
            return 0;
        }
        else
        {
            std::cerr << "未知参数: " << arg << "\n";
            printUsage();
            return 2;
        }
    }

    TextDataStore store(dataDir);
    Repository repo(store);
    std::string error;
    if (!repo.load(error))
    {
        std::cerr << "数据加载失败：" << error << "\n";
        return 1;
    }

    const RepositoryData &data = repo.data();
    if (data.students.empty() && data.classes.empty() && data.teachers.empty() &&
        data.subjects.empty() && data.exams.empty() && data.scores.empty() &&
        data.accounts.empty())
    {
        demo::seed(repo.data());
        if (!repo.save(error))
        {
            std::cerr << "演示数据写入失败：" << error << "\n";
            return 1;
        }
        std::cout << "数据目录为空，已生成演示数据：" << dataDir << "\n";
        std::cout << "教师账号 t001 / 123456；学生账号 s20260013 / 123456；"
                     "管理员账号 admin / 123456\n";
    }

    if (seedOnly)
    {
        std::cout << "数据就绪：" << dataDir << "\n";
        return 0;
    }

    LogService logs(logDir, exportDir);
    AuthService auth(repo, &logs);
    GradeService grades(repo, &logs);
    RankingService rankings(repo);
    StatisticsService stats(repo);
    TrendService trends(repo);
    ReportService reports(repo, stats, trends, reportDir, &logs);
    AccountService accounts(repo, &logs);
    StudentService students(repo, &logs);
    AcademicService academics(repo, rankings);
    ExportService exports(repo, rankings, stats, trends, exportDir, &logs);
    LoginHistoryService loginHistory(logDir, &logs);
    DataAdminService dataAdmin(repo, &logs);
    CompareService compare(repo, stats);
    ImportService importer(repo, grades, &logs);
    BatchExportService batchExports(repo, rankings, stats, trends, logs,
                                    exportDir);
    ScreenService screen(repo, &logs);
    BackupService backups(repo, backupDir, &logs);

    std::cout << "数据目录：" << dataDir << "    报表目录：" << reportDir
              << "    导出目录：" << exportDir << "    日志目录：" << logDir
              << "    备份目录：" << backupDir << "\n";

    ServiceContext context(repo, auth, grades, rankings, stats, trends, reports,
                           students, academics, exports, loginHistory, accounts,
                           logs, dataAdmin, compare, importer, batchExports,
                           screen, backups);
    ConsoleApp app(context);
    app.run();

    if (!repo.save(error))
    {
        std::cerr << "退出前保存失败：" << error << "\n";
        return 1;
    }
    return 0;
}
