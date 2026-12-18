// ============================================================
//  acceptance.cpp
//  说明：不依赖人工点击的验收测试，覆盖六项分工的硬指标：
//        1,1,3 名次 / 平均分 73 / 及格率 66.7% / 59→60 后变化 /
//        0 与 100 / 非法输入 / 越权 / 升降序 / 保存失败回滚 /
//        缺考与未录入 / 跨考试趋势 / 旧格式兼容 / 重启持久化 / 中文往返。
//  编译与运行：scripts/test.ps1
// ============================================================

#include "../src/core/FileIO.h"
#include "../src/core/Repository.h"
#include "../src/core/Result.h"
#include "../src/core/TextUtil.h"
#include "../src/data/DemoData.h"
#include "../src/service/AccountService.h"
#include "../src/service/AcademicService.h"
#include "../src/service/AuthService.h"
#include "../src/service/BackupService.h"
#include "../src/service/BatchExportService.h"
#include "../src/service/CompareService.h"
#include "../src/service/DataAdminService.h"
#include "../src/service/ExportService.h"
#include "../src/service/GradeService.h"
#include "../src/service/ImportService.h"
#include "../src/service/LogService.h"
#include "../src/service/LoginHistoryService.h"
#include "../src/service/RankingService.h"
#include "../src/service/ReportService.h"
#include "../src/service/ScreenService.h"
#include "../src/service/StatisticsService.h"
#include "../src/service/StudentService.h"
#include "../src/service/TrendService.h"
#include "../src/storage/TextDataStore.h"

#include <cmath>
#include <iostream>
#include <string>

using namespace gradehub;

namespace
{

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const std::string &name)
{
    ++gChecks;
    if (condition)
    {
        std::cout << "[PASS] " << name << "\n";
    }
    else
    {
        ++gFailures;
        std::cout << "[FAIL] " << name << "\n";
    }
}

void checkNear(double actual, double expected, double epsilon,
               const std::string &name)
{
    ++gChecks;
    if (std::fabs(actual - expected) <= epsilon)
    {
        std::cout << "[PASS] " << name << "\n";
    }
    else
    {
        ++gFailures;
        std::cout << "[FAIL] " << name << "（实际 " << actual << "，期望 "
                  << expected << "）\n";
    }
}

bool contains(const std::string &text, const std::string &needle)
{
    return text.find(needle) != std::string::npos;
}

std::string readText(const std::string &path)
{
    std::string content;
    std::string error;
    fileio::readFile(path, content, error);
    return content;
}

class FlakyStore : public IDataStore
{
public:
    explicit FlakyStore(const std::string &dir) : inner_(dir), failNext_(false) {}

    void failNextSave() { failNext_ = true; }

    virtual bool load(RepositoryData &data, std::string &error)
    {
        return inner_.load(data, error);
    }

    virtual bool save(const RepositoryData &data, std::string &error)
    {
        if (failNext_)
        {
            failNext_ = false;
            error = "模拟磁盘写入失败";
            return false;
        }
        return inner_.save(data, error);
    }

private:
    TextDataStore inner_;
    bool failNext_;
};

void writeLegacyFiles(const std::string &dir)
{
    std::string error;
    fileio::ensureDirectory(dir, error);
    fileio::writeFile(dir + "/classes.txt", "C1\t测试班\t2026\tt1\n", error);
    fileio::writeFile(dir + "/students.txt",
                      "S1\t学生A\t男\t2026\tC1\t13800000001\n"
                      "S2\t学生B\t女\t2026\tC1\t13800000002\n"
                      "S3\t学生C\t男\t2026\tC1\t13800000003\n",
                      error);
    fileio::writeFile(dir + "/teachers.txt", "t1\t测试老师\tC1\n", error);
    fileio::writeFile(dir + "/subjects.txt", "M\t数学\t100\t60\n", error);
    fileio::writeFile(dir + "/exams.txt", "E1\t旧考试\t2026-01-01\tM\n", error);
    fileio::writeFile(dir + "/accounts.txt",
                      "tea\t123456\tteacher\tt1\t测试老师\n", error);
    // 同时覆盖：UTF-8 BOM、旧版 4 列正常成绩、旧版 4 列 -1 缺考、
    // 5 列空分数 + absent。
    fileio::writeFile(dir + "/scores.txt",
                      "\xEF\xBB\xBF"
                      "S1\tE1\tM\t88\n"
                      "S2\tE1\tM\t-1\n"
                      "S3\tE1\tM\t\tabsent\n",
                      error);
}

void writeMinimalFiles(const std::string &dir, const std::string &examDate)
{
    std::string error;
    fileio::ensureDirectory(dir, error);
    fileio::writeFile(dir + "/classes.txt", "C1\t测试班\t2026\tt1\n", error);
    fileio::writeFile(dir + "/students.txt",
                      "S1\t学生A\t男\t2026\tC1\t13800000001\n", error);
    fileio::writeFile(dir + "/teachers.txt", "t1\t测试老师\tC1\n", error);
    fileio::writeFile(dir + "/subjects.txt", "M\t数学\t100\t60\n", error);
    fileio::writeFile(dir + "/exams.txt",
                      "E1\t测试考试\t" + examDate + "\tM\n", error);
    fileio::writeFile(dir + "/accounts.txt",
                      "tea\t123456\tteacher\tt1\t测试老师\n", error);
    fileio::writeFile(dir + "/scores.txt", "# GradeHub scores v1\n", error);
}

} // namespace

int main()
{
    std::string error;
    const std::string root = "build/acceptance-work";
    const std::string dataDir = root + "/data";
    const std::string reportDir = root + "/reports";
    const std::string exportDir = root + "/exports";
    const std::string logDir = root + "/logs";
    const std::string legacyDir = root + "/legacy";

    if (!fileio::ensureDirectory(dataDir, error) ||
        !fileio::ensureDirectory(reportDir, error))
    {
        std::cerr << "无法创建测试目录：" << error << "\n";
        return 1;
    }

    // ---------- 1. 播种与持久化 ----------
    TextDataStore store(dataDir);
    Repository repo(store);
    demo::seed(repo.data());
    check(repo.save(error), "演示数据保存成功");
    check(hasUtf8Bom(readText(dataDir + "/students.txt")) &&
              hasUtf8Bom(readText(dataDir + "/scores.txt")),
          "数据 TXT 统一写入 UTF-8 BOM");

    TextDataStore reloadStore(dataDir);
    Repository reloaded(reloadStore);
    check(reloaded.load(error), "演示数据重新加载成功");
    check(reloaded.data().students.size() == 9, "演示数据包含 9 名学生");
    check(reloaded.findStudent("20260001") != 0 &&
              reloaded.findStudent("20260001")->getName() == "学生甲",
          "中文姓名保存/读取一致");
    check(reloaded.findClass("C2602") != 0 &&
              reloaded.findClass("C2602")->getName() == "软件2602",
          "中文班级保存/读取一致");
    check(reloaded.findSubject("S_MATH") != 0 &&
              reloaded.findSubject("S_MATH")->getCredit() == 5.0 &&
              reloaded.findSubject("S_ENG") != 0 &&
              reloaded.findSubject("S_ENG")->getCredit() == 3.0 &&
              reloaded.findSubject("S_CS") != 0 &&
              reloaded.findSubject("S_CS")->getCredit() == 4.0 &&
              reloaded.findSubject("S_LA") != 0 &&
              reloaded.findSubject("S_LA")->getCredit() == 5.0 &&
              reloaded.findSubject("S_DM") != 0 &&
              reloaded.findSubject("S_DM")->getCredit() == 3.0 &&
              reloaded.findSubject("S_DS") != 0 &&
              reloaded.findSubject("S_DS")->getCredit() == 4.0,
          "课程学分保存/读取一致：高等数学 5、大学英语 3、C++ 4、线性代数 5、离散数学 3、数据结构 4");
    check(reloaded.findExamForSubject("S_MATH") != 0 &&
              reloaded.findExamForSubject("S_MATH")->getId() == "E_T1" &&
              reloaded.findExamForSubject("S_LA") != 0 &&
              reloaded.findExamForSubject("S_LA")->getId() == "E_T2" &&
              reloaded.findExamForSubject("S_DS") != 0 &&
              reloaded.findExamForSubject("S_DS")->getId() == "E_T2",
          "课程只属于一个学期：第一学期与第二学期课程互不重复");
    check(reloaded.findScore("20260013", "E_T1", "S_MATH") != 0 &&
              reloaded.findScore("20260013", "E_T1", "S_MATH")->getScore() == 59,
          "学生辛第一学期数学初始为 59");

    // ---------- 2. 业务服务 ----------
    GradeService grades(repo);
    RankingService rankings(repo);
    StatisticsService statistics(repo);
    TrendService trends(repo);
    ReportService reports(repo, statistics, trends, reportDir);
    AuthService accountAuth(repo);
    StudentService studentAdmin(repo);
    AcademicService academics(repo, rankings);
    ExportService exports(repo, rankings, statistics, trends, exportDir);
    LoginHistoryService loginHistory(logDir);

    SessionUser teacher("t001", Role::Teacher, "t001", "王老师");
    SessionUser teacher2("t002", Role::Teacher, "t002", "李老师");
    SessionUser student("s20260013", Role::Student, "20260013", "学生辛");
    SessionUser otherStudent("s20260011", Role::Student, "20260011", "学生己");
    SessionUser missingStudent("s20260014", Role::Student, "20260014", "学生壬");

    // ---------- 徐卓航分工：账号、个人信息、学业统计与导出 ----------
    Result passwordResult =
        accountAuth.changePassword(teacher, "wrong", "654321");
    check(!passwordResult.success && contains(passwordResult.message, "原密码"),
          "错误原密码不能修改密码");
    passwordResult = accountAuth.changePassword(teacher, "123456", "654321");
    check(passwordResult.success &&
              repo.findAccount("t001")->getPassword() == "654321",
          "教师可修改本人密码");
    const Account *changedAccount = 0;
    check(accountAuth.login("t001", "654321", changedAccount).success,
          "新密码可立即登录");
    check(accountAuth.changePassword(teacher, "654321", "123456").success,
          "密码恢复为演示值");
    check(accountAuth.changePassword(student, "123456", "12345").message.find(
              "6-20") != std::string::npos,
          "过短的新密码被拒绝");

    check(loginHistory.recordLogin(student).success,
          "学生登录记录写入成功");
    check(hasUtf8Bom(readText(logDir + "/login-history.txt")),
          "登录记录 TXT 使用 UTF-8 BOM");
    std::vector<LoginHistoryEntry> historyEntries;
    Result historyResult = loginHistory.recent(student, 10, historyEntries);
    check(historyResult.success && !historyEntries.empty() &&
              historyEntries.back().displayName == "学生辛",
          "学生可读取本人最近登录记录");

    const Student *currentStudent = repo.findStudent("20260001");
    check(currentStudent != 0, "学生信息编辑样例存在");
    Student originalStudent = *currentStudent;
    Student edited("20260001", "学生甲改", "女", 2026, "C2601",
                   "13900000001");
    Result editedResult = studentAdmin.updateStudent(teacher, edited);
    check(editedResult.success &&
              repo.findStudent("20260001")->getName() == "学生甲改",
          "教师可编辑所辖班级学生信息");
    check(repo.findAccount("s20260001")->getDisplayName() == "学生甲改",
          "学生信息编辑同步账号显示名");
    std::vector<const Student *> hits;
    check(studentAdmin.searchStudents(teacher, "C2601", "139000", hits).success &&
              hits.size() == 1 && hits[0]->getId() == "20260001",
          "学生信息支持模糊检索");
    check(!studentAdmin.searchStudents(teacher2, "C2602", "学生", hits).success,
          "非任教班级学生信息不可检索");
    Result restoreStudent = studentAdmin.updateStudent(teacher, originalStudent);
    check(restoreStudent.success, "学生信息编辑结果可恢复");

    AcademicOverview academic;
    Result academicResult = academics.assessStudent(student, academic);
    check(academicResult.success && academic.complete,
          "学生可查看累计绩点与班级排名");
    checkNear(academic.gpa, 18.0 / 24.0, 1e-9,
              "学生辛累计绩点 = 全部学期正常课程按学分加权 18/24");
    check(academic.gpaRank == 3 && academic.averageRank == 3 &&
              academic.participantCount == 3,
          "学生辛累计绩点/平均分排名为 3 / 3 人（软件2602）");
    check(academic.courses.size() == 6 &&
              academic.courses[0].examName == "2026-2027学年第一学期" &&
              academic.courses[3].examName == "2026-2027学年第二学期" &&
              academic.courses[3].subjectName == "线性代数" &&
              academic.courses[5].subjectName == "数据结构",
          "累计绩点明细按学期列出 6 门课程（第二学期线性代数、离散数学、数据结构）");
    check(academic.failedCount == 2,
          "学生辛累计不及格课程 2 门（第一学期高等数学、C++程序设计）");

    AcademicOverview missingOverview;
    Result missingAcademic = academics.assessStudent(missingStudent,
                                                      missingOverview);
    check(missingAcademic.success && !missingOverview.complete &&
              missingOverview.courses.size() == 6 &&
              !missingOverview.courses[0].hasRecord &&
              missingOverview.gpaRank == 0,
          "学生壬累计绩点明细标出未录入课程，且不参与累计排名");

    RankingResult studentRanking;
    check(rankings.build(student, "C2602", "E_T1", RankMetric::Subject,
                         "S_MATH", SortOrder::Descending, studentRanking)
              .success,
          "学生可查看本班单科排名");
    SessionUser firstClassStudent("s20260001", Role::Student, "20260001",
                                  "学生甲");
    check(!rankings.build(firstClassStudent, "C2602", "E_T1",
                          RankMetric::Subject, "S_MATH",
                          SortOrder::Descending, studentRanking)
               .success,
          "学生不能查看其他班排名");

    // 学业预警按入学以来累计挂科学分评定，奖学金按学年评定。
    WarningBoard warningBoard;
    Result warned = academics.assessWarning(teacher, "C2601", warningBoard);
    check(warned.success && warningBoard.rows.size() == 5 &&
              warningBoard.excluded.empty(),
          "学业预警按入学以来累计挂科学分评定（软件2601 全部 5 人）");
    const WarningRow *dingRow = 0;
    for (size_t i = 0; i < warningBoard.rows.size(); ++i)
    {
        if (warningBoard.rows[i].studentId == "20260004")
            dingRow = &warningBoard.rows[i];
    }
    check(dingRow != 0 && dingRow->failedCredits == 11.0 &&
              dingRow->failedCount == 2 && dingRow->missingCount == 0 &&
              dingRow->warning == WarningLevel::Orange,
          "学生丁累计挂科学分 11（高等数学 5 + 大学英语 3 + 离散数学缺考 3），橙色预警");

    warned = academics.assessWarning(teacher, "C2602", warningBoard);
    const WarningRow *xinRow = 0;
    const WarningRow *renRow = 0;
    for (size_t i = 0; i < warningBoard.rows.size(); ++i)
    {
        if (warningBoard.rows[i].studentId == "20260013")
            xinRow = &warningBoard.rows[i];
        if (warningBoard.rows[i].studentId == "20260014")
            renRow = &warningBoard.rows[i];
    }
    check(warned.success && warningBoard.rows.size() == 4 &&
              xinRow != 0 && xinRow->failedCredits == 9.0 &&
              xinRow->warning == WarningLevel::Orange,
          "学生辛累计挂科学分 9（高等数学 5 + C++ 4），橙色预警");
    check(renRow != 0 && renRow->failedCredits == 0.0 &&
              renRow->missingCount == 1 &&
              renRow->warning == WarningLevel::None,
          "学生壬未录入课程不计入挂科学分，并在行内标注");
    check(!academics.assessWarning(student, "C2602", warningBoard).success,
          "学生不能生成班级学业预警");

    std::vector<std::string> years = academics.academicYears();
    check(years.size() == 1 && years[0] == "2026-2027学年",
          "奖学金直接按学年选择（演示数据 2026-2027学年）");
    ScholarshipBoard badScholarship;
    check(!academics.assessScholarship(teacher, "C2601", "2025-2026学年",
                                       badScholarship).success,
          "不存在的学年被拒绝");

    ScholarshipBoard scholarshipBoard;
    Result awarded =
        academics.assessScholarship(teacher, "C2601", "2026-2027学年",
                                    scholarshipBoard);
    check(awarded.success && scholarshipBoard.rows.size() == 4 &&
              scholarshipBoard.excluded.size() == 1 &&
              contains(scholarshipBoard.excluded[0], "学生丁"),
          "奖学金按学年评定：学生丁学年成绩不齐单列");
    const ScholarshipRow *firstScholar = 0;
    const ScholarshipRow *secondScholar = 0;
    for (size_t i = 0; i < scholarshipBoard.rows.size(); ++i)
    {
        if (scholarshipBoard.rows[i].studentId == "20260003")
            firstScholar = &scholarshipBoard.rows[i];
        if (scholarshipBoard.rows[i].studentId == "20260001")
            secondScholar = &scholarshipBoard.rows[i];
    }
    check(firstScholar != 0 && firstScholar->yearRank == 1 &&
              firstScholar->scholarship == ScholarshipLevel::First,
          "学生丙学年绩点、学年排名第一进入一等奖学金建议");
    check(secondScholar != 0 &&
              secondScholar->scholarship == ScholarshipLevel::Second,
          "学生甲按学年绩点和排名进入二等奖学金建议");

    awarded =
        academics.assessScholarship(teacher, "C2602", "2026-2027学年",
                                    scholarshipBoard);
    const ScholarshipRow *secondGrad = 0;
    const ScholarshipRow *thirdGrad = 0;
    for (size_t i = 0; i < scholarshipBoard.rows.size(); ++i)
    {
        if (scholarshipBoard.rows[i].studentId == "20260011")
            secondGrad = &scholarshipBoard.rows[i];
        if (scholarshipBoard.rows[i].studentId == "20260012")
            thirdGrad = &scholarshipBoard.rows[i];
    }
    check(awarded.success && scholarshipBoard.rows.size() == 3 &&
              scholarshipBoard.excluded.size() == 1 &&
              contains(scholarshipBoard.excluded[0], "学生壬"),
          "软件2602 学年成绩不齐学生单列，其余 3 人可评奖学金");
    check(secondGrad != 0 &&
              secondGrad->scholarship == ScholarshipLevel::Second &&
              thirdGrad != 0 &&
              thirdGrad->scholarship == ScholarshipLevel::Third,
          "软件2602 学年奖学金建议：学生己二等、学生庚三等");
    check(!academics.assessScholarship(student, "C2602", "2026-2027学年",
                                       scholarshipBoard)
               .success,
          "学生不能生成班级奖学金评定");

    std::string personalExport;
    Result exported = exports.exportStudentReport(student, "S_MATH",
                                                 personalExport);
    check(exported.success && !personalExport.empty(),
          "学生个人单科成绩报表导出成功");
    std::string personalText = readText(personalExport);
    check(hasUtf8Bom(personalText) && contains(personalText, "高等数学") &&
              contains(personalText, "59") &&
              contains(personalText, "第一学期"),
          "个人成绩导出使用 UTF-8 BOM 且包含筛选课程与所属学期");
    std::string allPersonalExport;
    check(exports.exportStudentReport(student, "", allPersonalExport).success &&
              contains(readText(allPersonalExport), "全部成绩") &&
              contains(readText(allPersonalExport), "C++程序设计"),
          "学生可导出全部成绩报表");

    std::string rosterExport;
    check(exports.exportClassStudents(teacher, "C2601", rosterExport).success &&
              contains(readText(rosterExport), "学生甲"),
          "教师可批量导出班级学生信息");
    std::string gradeExport;
    check(exports.exportClassGrades(teacher, "C2602", "E_T1", gradeExport)
              .success &&
              contains(readText(gradeExport), "数学"),
          "教师可导出班级全科成绩单");
    std::string rankingExport;
    check(exports.exportClassRankings(teacher, "C2602", "E_T1", rankingExport)
              .success &&
              contains(readText(rankingExport), "排名"),
          "教师可导出班级排名表");
    std::string statisticsExport;
    check(exports.exportClassStatistics(teacher, "C2602", "E_T1",
                                        statisticsExport)
              .success &&
              contains(readText(statisticsExport), "及格率"),
          "教师可导出班级统计报表");
    check(!exports.exportClassStudents(teacher2, "C2602", rosterExport).success,
          "非任教班级教师不能导出班级数据");

    // ---------- 徐卓航模块结构优化专项验证 ----------
    check(contains(personalExport, "/个人成绩/") &&
              contains(gradeExport, "/全科成绩单/") &&
              contains(rankingExport, "/排名表/") &&
              contains(statisticsExport, "/统计报表/"),
          "个人与班级单次导出均按业务类别分目录归档");

    {
        // 1. 学生档案服务层读取与越权保护
        StudentProfile ownProfile;
        check(studentAdmin.getStudentProfile(student, "20260013", ownProfile)
                      .success &&
                  ownProfile.student.getName() == "学生辛" &&
                  ownProfile.classGroup.getName() == "软件2602",
              "StudentService 提供带班级信息的只读个人档案");
        check(!studentAdmin.getStudentProfile(student, "20260001", ownProfile)
                   .success,
              "学生不能通过 StudentService 读取他人档案");
        check(!studentAdmin.getStudentProfile(teacher2, "20260013", ownProfile)
                   .success,
              "教师不能通过 StudentService 读取非任教班学生档案");

        // 2. 联系方式格式校验与无变更短路（不重写磁盘）
        Student badPhone("20260001", "学生甲", "男", 2026, "C2601", "138abcd0001");
        check(!studentAdmin.updateStudent(teacher, badPhone).success,
              "非法联系方式字符被 StudentService 拦截");

        FlakyStore noopFlaky(dataDir);
        Repository noopRepo(noopFlaky);
        check(noopRepo.load(error), "无变更短路测试仓库加载成功");
        StudentService noopStudents(noopRepo);
        const Student *unchanged = noopRepo.findStudent("20260001");
        noopFlaky.failNextSave();
        check(unchanged != 0 &&
                  noopStudents.updateStudent(teacher, *unchanged).success,
              "学生信息无实质变更时直接短路，不触发全量重写磁盘");

        // 3. 登录记录追加写与统一 LogService 投影联动（消除双写）
        check(loginHistory.recordLogin(student).success,
              "登录记录支持追加写入第二条");
        std::vector<LoginHistoryEntry> appendedEntries;
        check(loginHistory.recent(student, 10, appendedEntries).success &&
                  appendedEntries.size() == 2,
              "追加写保留历史登录记录且条数正确");

        const std::string optLogDir = root + "/opt-logs";
        const std::string optExportDir = root + "/opt-exports";
        LogService optLogs(optLogDir, optExportDir);
        AuthService optAuth(repo, &optLogs);
        const Account *optAcc = 0;
        check(optAuth.login("s20260013", "123456", optAcc).success,
              "统一日志模式学生登录成功");
        LoginHistoryService projectedHistory(optLogDir, &optLogs);
        std::vector<LoginHistoryEntry> projectedEntries;
        check(projectedHistory.recent(student, 10, projectedEntries).success &&
                  projectedEntries.size() == 1 &&
                  projectedEntries[0].role == "学生" &&
                  projectedEntries[0].displayName == "学生辛",
              "LoginHistoryService 可直接从 LogService 投影本人登录记录");

        // 4. StudentService 与 ExportService 操作日志审计闭环
        StudentService auditedStudents(repo, &optLogs);
        ExportService auditedExports(repo, rankings, statistics, trends,
                                     optExportDir, &optLogs);
        Student tempEdit("20260001", "学生甲审计", "男", 2026, "C2601",
                         "138-0000-0001");
        check(auditedStudents.updateStudent(teacher, tempEdit).success,
              "带审计的学生信息修改成功（含连字符电话）");
        check(auditedStudents
                  .updateStudent(teacher, Student("20260001", "学生甲", "男",
                                                  2026, "C2601", "00000000000"))
                  .success,
              "带审计的学生信息恢复成功");
        std::string auditedPath;
        check(auditedExports.exportStudentReport(student, "S_MATH", auditedPath)
                  .success,
              "带审计的个人成绩导出成功");

        SessionUser optAdmin("admin", Role::Admin, "", "系统管理员");
        std::vector<LogEntry> auditRows;
        LogFilter editFilter;
        editFilter.action = "编辑学生信息";
        check(optLogs.query(optAdmin, editFilter, auditRows).success &&
                  auditRows.size() == 2,
              "操作日志完整记录 StudentService 编辑行为");
        LogFilter exportFilter;
        exportFilter.action = "数据导出";
        check(optLogs.query(optAdmin, exportFilter, auditRows).success &&
                  auditRows.size() == 1,
              "操作日志完整记录 ExportService 导出行为");

        // 5. AcademicPolicy 策略可配置化验证（预警按累计挂科学分、奖学金按学年）
        AcademicPolicy strictPolicy;
        strictPolicy.firstScholarshipGpa = 4.1;
        strictPolicy.redFailedCredits = 5.0;
        AcademicService strictAcademics(repo, rankings, strictPolicy);
        WarningBoard strictWarning;
        ScholarshipBoard strictScholarship;
        check(strictAcademics
                  .assessWarning(teacher, "C2601", strictWarning)
                  .success &&
                  strictAcademics
                      .assessScholarship(teacher, "C2601", "2026-2027学年",
                                         strictScholarship)
                      .success,
              "自定义 AcademicPolicy 预警与奖学金评定分别执行成功");
        const WarningRow *strictWarned = 0;
        const ScholarshipRow *strictTop = 0;
        for (size_t i = 0; i < strictWarning.rows.size(); ++i)
        {
            if (strictWarning.rows[i].studentId == "20260004")
                strictWarned = &strictWarning.rows[i];
        }
        for (size_t i = 0; i < strictScholarship.rows.size(); ++i)
        {
            if (strictScholarship.rows[i].studentId == "20260003")
                strictTop = &strictScholarship.rows[i];
        }
        check(strictWarned != 0 &&
                  strictWarned->warning == WarningLevel::Red &&
                  strictTop != 0 &&
                  strictTop->scholarship == ScholarshipLevel::Second,
              "调整策略阈值后预警与奖学金档位按新策略动态调整");
    }

    SubjectStatistics stats;
    Result result = statistics.compute(teacher, "C2602", "E_T1", "S_MATH",
                                       stats);
    check(result.success, "软件2602 第一学期数学统计成功");
    check(stats.classStudentCount == 4, "统计：班级人数 4");
    check(stats.participantCount == 3, "统计：实考人数 3（未录入不计入分母）");
    checkNear(stats.average, 73.0, 1e-9, "统计：平均分 73");
    check(stats.highest == 80 && stats.lowest == 59, "统计：最高 80、最低 59");
    check(stats.passCount == 2 && stats.failCount == 1,
          "统计：及格 2 人、不及格 1 人");
    checkNear(stats.passRate, 200.0 / 3.0, 1e-9,
              "统计：及格率 66.7%（2/3）");
    check(stats.absentCount == 0 && stats.missingCount == 1,
          "统计：缺考 0、未录入 1");
    check(stats.distribution[0] == 1 && stats.distribution[1] == 0 &&
              stats.distribution[2] == 0 && stats.distribution[3] == 2 &&
              stats.distribution[4] == 0,
          "统计：五档分布 0-59=1、80-89=2");

    RankingResult ranking;
    result = rankings.build(teacher, "C2602", "E_T1", RankMetric::Subject,
                            "S_MATH", SortOrder::Descending, ranking);
    check(result.success, "单科排名生成成功");
    check(ranking.rows.size() == 3, "单科排名 3 人");
    check(ranking.rows[0].rank == 1 && ranking.rows[1].rank == 1 &&
              ranking.rows[2].rank == 3,
          "单科排名同分规则 1、1、3");
    check(ranking.excluded.size() == 1 &&
              contains(ranking.excluded[0], "学生壬"),
          "单科排名排除未录入学生学生壬");

    result = rankings.build(teacher, "C2602", "E_T1", RankMetric::Subject,
                            "S_MATH", SortOrder::Ascending, ranking);
    check(result.success && ranking.rows.size() == 3,
          "升序排名生成成功");
    check(ranking.rows[0].studentId == "20260013" && ranking.rows[0].rank == 3,
          "升序：59 分排在前面但名次仍为 3");
    check(ranking.rows[2].rank == 1, "升序：80 分排在后面但名次仍为 1");

    result = rankings.build(teacher, "C2601", "E_T2", RankMetric::Total, "",
                            SortOrder::Descending, ranking);
    check(result.success, "总分排名生成成功");
    check(ranking.rows.size() == 4, "总分排名排除缺考学生（4 人）");
    check(ranking.excluded.size() == 1 &&
              contains(ranking.excluded[0], "学生丁"),
          "总分排名将缺考学生单列");

    // 软件2601 的名单顺序与成绩顺序不同，用来检查展示顺序和名次是否一致。
    for (RankMetric metric : {RankMetric::Total, RankMetric::Average, RankMetric::Subject})
    {
        for (SortOrder order : {SortOrder::Descending, SortOrder::Ascending})
        {
            result = rankings.build(teacher, "C2601", "E_T1", metric,
                                    "S_MATH", order, ranking);
            bool ordered = result.success && ranking.rows.size() == 5;
            for (size_t i = 1; i < ranking.rows.size(); ++i)
            {
                const RankRow &a = ranking.rows[i - 1], &b = ranking.rows[i];
                ordered = ordered && (order == SortOrder::Descending
                    ? a.metric >= b.metric && a.rank <= b.rank
                    : a.metric <= b.metric && a.rank >= b.rank);
            }
            check(ordered, "乱序名单按指定成绩指标和方向展示，名次与分数对应");
        }
    }

    StudentExamReport report;
    result = grades.queryForStudent(student, "20260013", "E_T1", report);
    check(result.success, "学生查询本人成绩成功");
    check(report.normalCount == 3 && report.absentCount == 0 &&
              report.missingCount == 0,
          "学生查询：三科均正常");
    check(report.total == 178, "学生查询：总分 178");
    checkNear(report.average, 178.0 / 3.0, 1e-9,
              "学生查询：平均分 59.33");
    check(report.complete, "学生查询：记录完整");

    result = grades.queryForStudent(student, "20260011", "E_T1", report);
    check(!result.success && contains(result.message, "越权"),
          "学生查询他人成绩被拦截");

    result = grades.queryForStudent(missingStudent, "20260014", "E_T1", report);
    check(result.success && report.missingCount == 1,
          "学生壬查询：数学未录入被标记");
    check(report.subjects.size() == 3 && !report.subjects[0].hasRecord,
          "学生壬查询：数学显示未录入");
    check(report.total == 180 && report.normalCount == 2,
          "学生壬查询：总分只统计已录入的 180");

    result = grades.setScore(teacher2, "C2602", "E_T1", "20260013", "S_MATH",
                             60);
    check(!result.success && contains(result.message, "越权"),
          "非任教班级教师改分被拦截");
    check(repo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 59,
          "越权失败后原成绩仍为 59");

    result = grades.setScore(teacher, "C2602", "E_T1", "20260001", "S_MATH",
                             60);
    check(!result.success && contains(result.message, "归属"),
          "跨班学生记录归属校验生效");

    result = grades.setScore(teacher, "C2602", "E_T1", "20260013", "S_MATH",
                             101);
    check(!result.success, "成绩 101 被拒绝");
    result = grades.setScore(teacher, "C2602", "E_T1", "20260013", "S_MATH",
                             -1);
    check(!result.success, "成绩 -1 被拒绝");
    check(repo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 59,
          "非法输入后原成绩仍为 59");

    // ---------- 3. 缺考标记与取消 ----------
    result = grades.setAbsent(teacher, "C2602", "E_T1", "20260014", "S_MATH",
                              true);
    check(result.success, "未录入记录可标记缺考");
    result = statistics.compute(teacher, "C2602", "E_T1", "S_MATH", stats);
    check(result.success && stats.absentCount == 1 && stats.missingCount == 0,
          "标记缺考后：缺考 1、未录入 0");
    check(stats.participantCount == 3 && stats.classStudentCount == 4,
          "缺考仍不计入统计分母");

    result = grades.setAbsent(teacher, "C2602", "E_T1", "20260014", "S_MATH",
                              false);
    check(result.success, "取消缺考成功");
    result = statistics.compute(teacher, "C2602", "E_T1", "S_MATH", stats);
    check(result.success && stats.absentCount == 0 && stats.missingCount == 1,
          "取消缺考后回到未录入");

    // ---------- 4. 初始 HTML 报表 ----------
    std::string reportPath;
    result = reports.generateDistribution(teacher, "C2602", "E_T1", "S_MATH",
                                          reportPath);
    check(result.success, "初始分布报表生成成功");
    std::string html = readText(reportPath);
    check(contains(html, "<svg") && contains(html, "成绩分布饼图") &&
              contains(html, "分数段柱状图"),
          "报表包含内嵌 SVG 饼图与柱状图");
    check(contains(html, "软件2602") && contains(html, "数学") &&
              contains(html, "第一学期"),
          "报表标明班级、课程、学期");
    check(contains(html, "73.00") && contains(html, "66.7%"),
          "初始报表数字与统计一致（73.00 / 66.7%）");
    check(contains(html, "0-59") && contains(html, "80-89"),
          "报表包含五档分数段标签");

    // ---------- 5. 保存失败回滚 ----------
    FlakyStore flakyStore(dataDir);
    Repository flakyRepo(flakyStore);
    check(flakyRepo.load(error), "回滚测试仓库加载成功");
    GradeService flakyGrades(flakyRepo);
    AuthService flakyAuth(flakyRepo);

    flakyStore.failNextSave();
    result = flakyAuth.changePassword(teacher, "123456", "abcdef");
    check(!result.success && contains(result.message, "保存失败") &&
              flakyRepo.findAccount("t001")->getPassword() == "123456",
          "密码保存失败后恢复原密码");

    flakyStore.failNextSave();
    result = flakyGrades.setScore(teacher, "C2602", "E_T1", "20260013",
                                  "S_MATH", 61);
    check(!result.success && contains(result.message, "保存失败"),
          "模拟保存失败被识别");
    check(flakyRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 59,
          "保存失败后内存保留原成绩 59");

    TextDataStore diskStore(dataDir);
    Repository diskRepo(diskStore);
    check(diskRepo.load(error), "回滚后磁盘数据可加载");
    check(diskRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 59,
          "保存失败后磁盘保留原成绩 59");

    flakyStore.failNextSave();
    result = flakyGrades.setScore(teacher, "C2602", "E_T1", "20260014",
                                  "S_MATH", 70);
    check(!result.success, "新增记录保存失败被识别");
    check(flakyRepo.findScore("20260014", "E_T1", "S_MATH") == 0,
          "新增记录保存失败后不残留");

    // ---------- 6. 正式修正 59 → 60 ----------
    result = grades.setScore(teacher, "C2602", "E_T1", "20260013", "S_MATH",
                             60);
    check(result.success, "教师将学生辛数学修正为 60");
    check(repo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 60,
          "内存记录已更新为 60");

    result = grades.queryForStudent(student, "20260013", "E_T1", report);
    check(result.success && report.total == 179,
          "学生再次查询看到新总分 179");
    checkNear(report.average, 179.0 / 3.0, 1e-9,
              "学生再次查询看到新平均分 59.67");
    check(report.subjects[0].score == 60, "学生查询数学显示 60");

    result = statistics.compute(teacher, "C2602", "E_T1", "S_MATH", stats);
    check(result.success, "修正后重新统计成功");
    checkNear(stats.average, 220.0 / 3.0, 1e-9,
              "修正后平均分 73.33");
    check(stats.passCount == 3 && stats.failCount == 0,
          "修正后及格 3 人、不及格 0 人");
    checkNear(stats.passRate, 100.0, 1e-9, "修正后及格率 100%");
    check(stats.distribution[0] == 0 && stats.distribution[1] == 1 &&
              stats.distribution[3] == 2,
          "修正后分布：0-59=0、60-69=1、80-89=2");

    result = rankings.build(teacher, "C2602", "E_T1", RankMetric::Subject,
                            "S_MATH", SortOrder::Descending, ranking);
    check(result.success && ranking.rows.size() == 3 &&
              ranking.rows[2].rank == 3,
          "修正后排名仍为 1、1、3");

    std::string reportPath2;
    result = reports.generateDistribution(teacher, "C2602", "E_T1", "S_MATH",
                                          reportPath2);
    check(result.success, "修正后新报表生成成功");
    check(reportPath2 != reportPath, "修正后报表使用新的文件名");
    std::string html2 = readText(reportPath2);
    check(contains(html2, "73.33") && contains(html2, "100.0%"),
          "新报表数字随修正更新（73.33 / 100.0%）");
    check(contains(html2, "60-69") && contains(html2, "80-89"),
          "新报表格子包含 60-69 与 80-89");

    // ---------- 7. 0 分与 100 分边界 ----------
    result = grades.setScore(teacher, "C2602", "E_T1", "20260013", "S_MATH",
                             0);
    check(result.success, "0 分可正常录入");
    result = statistics.compute(teacher, "C2602", "E_T1", "S_MATH", stats);
    check(stats.participantCount == 3, "0 分计入实考人数");
    checkNear(stats.average, 160.0 / 3.0, 1e-9,
              "0 分计入平均分（53.33）");
    check(stats.failCount == 1, "0 分计入不及格人数");
    check(stats.distribution[0] == 1, "0 分落在 0-59 档");

    result = grades.setScore(teacher, "C2602", "E_T1", "20260013", "S_MATH",
                             100);
    check(result.success, "100 分可正常录入");
    result = statistics.compute(teacher, "C2602", "E_T1", "S_MATH", stats);
    check(stats.highest == 100, "100 分成为最高分");
    checkNear(stats.average, 260.0 / 3.0, 1e-9,
              "100 分计入平均分（86.67）");
    check(stats.distribution[4] == 1, "100 分落在 90-100 档");

    result = grades.setScore(teacher, "C2602", "E_T1", "20260013", "S_MATH",
                             60);
    check(result.success, "恢复为 60 分");

    // ---------- 8. 学期整体趋势、进步榜与趋势报表 ----------
    StudentTrend studentTrend;
    result = trends.studentTrend(student, "20260013", studentTrend);
    check(result.success, "个人趋势生成成功（按学期整体）");
    check(studentTrend.points.size() == 2, "个人趋势包含两个学期");
    checkNear(studentTrend.points[0].average, 179.0 / 3.0, 1e-9,
              "个人趋势：第一学期平均分 59.67");
    checkNear(studentTrend.points[1].average, 196.0 / 3.0, 1e-9,
              "个人趋势：第二学期平均分 65.33");
    checkNear(studentTrend.points[0].gpa, 8.0 / 12.0, 1e-9,
              "个人趋势：第一学期绩点 0.67");
    checkNear(studentTrend.points[1].gpa, 15.0 / 12.0, 1e-9,
              "个人趋势：第二学期绩点 1.25");
    checkNear(studentTrend.points[0].classAverage, 844.0 / 11.0, 1e-9,
              "个人趋势：第一学期班级平均 76.73");
    checkNear(studentTrend.points[1].classAverage, 81.75, 1e-9,
              "个人趋势：第二学期班级平均 81.75");

    result = trends.studentTrend(otherStudent, "20260013", studentTrend);
    check(!result.success && contains(result.message, "越权"),
          "学生查看他人趋势被拦截");

    ClassTrend classTrend;
    result = trends.classTrend(teacher, "C2602", classTrend);
    check(result.success && classTrend.points.size() == 2,
          "班级趋势包含两个学期（全部课程）");
    checkNear(classTrend.points[0].average, 844.0 / 11.0, 1e-9,
              "班级趋势：第一学期平均 76.73");
    checkNear(classTrend.points[1].average, 81.75, 1e-9,
              "班级趋势：第二学期平均 81.75");
    checkNear(classTrend.points[1].gpa, 139.0 / 48.0, 1e-9,
              "班级趋势：第二学期平均绩点按学分加权");

    ProgressBoard progress;
    result = trends.progressBoard(teacher, "C2602", "E_T1", "E_T2", progress);
    check(result.success, "进步榜生成成功（按学期整体平均分）");
    check(progress.rows.size() == 3, "进步榜 3 人（学生壬第一学期成绩不齐）");
    check(progress.rows[0].studentId == "20260013" &&
              progress.rows[0].rank == 1,
          "进步榜第一：学生辛");
    checkNear(progress.rows[0].delta, 17.0 / 3.0, 1e-9, "学生辛平均分 +5.67");
    check(progress.rows[1].studentId == "20260011" &&
              progress.rows[2].studentId == "20260012",
          "进步榜随后为学生己、学生庚");
    checkNear(progress.rows[1].delta, 13.0 / 3.0, 1e-9, "学生己平均分 +4.33");
    checkNear(progress.rows[2].delta, 11.0 / 3.0, 1e-9, "学生庚平均分 +3.67");
    check(progress.excluded.size() == 1 &&
              contains(progress.excluded[0], "学生壬"),
          "进步榜排除第一学期成绩不齐的学生壬");

    result = trends.progressBoard(teacher, "C2602", "E_T2", "E_T1", progress);
    check(!result.success && contains(result.message, "较早"),
          "进步榜拒绝倒置的学期顺序");

    std::string trendPath;
    result = reports.generateTrend(teacher, "C2602", "20260013", trendPath);
    check(result.success, "趋势报表生成成功");
    std::string trendHtml = readText(trendPath);
    check(contains(trendHtml, "<polyline") && contains(trendHtml, "进步榜"),
          "趋势报表包含折线与进步榜");
    check(contains(trendHtml, "学生辛") && contains(trendHtml, "5.67"),
          "趋势报表包含学生辛与平均分变化");
    check(contains(trendHtml, "第一学期") && contains(trendHtml, "第二学期"),
          "趋势报表标明两个学期");

    // ---------- 9. 空数据、跨班报表、缺失文件与日期校验 ----------
    const std::string emptyDir = root + "/empty";
    writeMinimalFiles(emptyDir, "2026-01-01");
    TextDataStore emptyStore(emptyDir);
    Repository emptyRepo(emptyStore);
    check(emptyRepo.load(error), "无成绩数据加载成功");
    SessionUser emptyTeacher("tea", Role::Teacher, "t1", "测试老师");
    StatisticsService emptyStatistics(emptyRepo);
    SubjectStatistics emptyStats;
    result = emptyStatistics.compute(emptyTeacher, "C1", "E1", "M", emptyStats);
    check(result.success && emptyStats.participantCount == 0,
          "无实考学生时实考人数为 0");
    check(!emptyStats.hasScores, "无实考学生时 hasScores 为 false");
    check(emptyStats.average == 0.0 && emptyStats.distribution.total() == 0,
          "无实考学生时平均分和分布为空");

    std::string crossPath;
    result = reports.generateTrend(teacher, "C2601", "20260013", crossPath);
    check(!result.success && contains(result.message, "不属于"),
          "跨班趋势报表被拒绝");

    const std::string partialDir = root + "/partial";
    fileio::ensureDirectory(partialDir, error);
    fileio::writeFile(partialDir + "/students.txt",
                      "S1\t学生A\t男\t2026\tC1\t13800000001\n", error);
    TextDataStore partialStore(partialDir);
    Repository partialRepo(partialStore);
    check(!partialRepo.load(error) && contains(error, "不完整"),
          "数据目录缺文件时拒绝加载，避免写回空文件");

    const std::string badDateDir = root + "/baddate";
    writeMinimalFiles(badDateDir, "2026-9-1");
    TextDataStore badDateStore(badDateDir);
    Repository badDateRepo(badDateStore);
    check(!badDateRepo.load(error) && contains(error, "YYYY-MM-DD"),
          "非 ISO 考试日期被拒绝");

    // ---------- 10. 旧格式兼容 ----------
    writeLegacyFiles(legacyDir);
    TextDataStore legacyStore(legacyDir);
    Repository legacyRepo(legacyStore);
    check(legacyRepo.load(error), "旧格式数据加载成功（含 BOM）");
    check(legacyRepo.findSubject("M") != 0 &&
              legacyRepo.findSubject("M")->getCredit() == 1.0,
          "旧格式 4 列课程按默认学分 1.0 读取");
    const ScoreRecord *legacyScore = legacyRepo.findScore("S1", "E1", "M");
    check(legacyScore != 0 && legacyScore->isNormal() &&
              legacyScore->getScore() == 88,
          "旧版 4 列成绩按正常成绩读取");
    const ScoreRecord *legacyAbsent = legacyRepo.findScore("S2", "E1", "M");
    check(legacyAbsent != 0 && !legacyAbsent->isNormal(),
          "旧版 4 列 -1 按缺考读取");
    const ScoreRecord *legacyEmptyAbsent = legacyRepo.findScore("S3", "E1", "M");
    check(legacyEmptyAbsent != 0 && !legacyEmptyAbsent->isNormal(),
          "旧版 5 列空分数 + absent 按缺考读取");
    check(legacyRepo.save(error), "旧格式数据可另存为新格式");
    TextDataStore legacyReloadStore(legacyDir);
    Repository legacyReloaded(legacyReloadStore);
    check(legacyReloaded.load(error), "新旧格式往返加载成功");
    check(legacyReloaded.findScore("S1", "E1", "M")->isNormal(),
          "往返后 4 列记录仍为正常成绩");

    // ---------- 11. 重启后历史与登录 ----------
    TextDataStore restartStore(dataDir);
    Repository restartRepo(restartStore);
    check(restartRepo.load(error), "重启场景加载成功");
    check(restartRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() ==
              60,
          "重启后仍读到修正后的 60 分");
    {
        AuthService auth(restartRepo);
        const Account *account = 0;
        Result loginResult = auth.login("t001", "123456", account);
        check(loginResult.success && account != 0 &&
                  account->getRole() == Role::Teacher,
              "重启后教师账号可登录");
        loginResult = auth.login("t001", "wrong", account);
        check(!loginResult.success, "错误密码被拒绝");
    }
    {
        TrendService restartTrends(restartRepo);
        SessionUser restartTeacher("t001", Role::Teacher, "t001", "王老师");
        StudentTrend restartStudentTrend;
        Result restartResult = restartTrends.studentTrend(
            restartTeacher, "20260013", restartStudentTrend);
        check(restartResult.success && restartStudentTrend.points.size() == 2,
              "重启后仍能读取两个学期的整体趋势");
    }

    // ---------- 12. （三）1 全局账号管理与（三）2 权限管控 ----------
    const std::string adminDir = root + "/admin";
    TextDataStore adminStore(adminDir);
    Repository adminRepo(adminStore);
    demo::seed(adminRepo.data());
    check(adminRepo.save(error), "账号管理测试数据保存成功");

    TextDataStore adminReloadStore(adminDir);
    Repository adminReloaded(adminReloadStore);
    check(adminReloaded.load(error), "带启用位的账号文件可重新加载");
    const Account *seededAdmin = adminReloaded.findAccount("admin");
    check(seededAdmin != 0 && seededAdmin->getRole() == Role::Admin &&
              seededAdmin->getEnabled(),
          "演示管理员账号默认启用");
    check(contains(readText(adminDir + "/accounts.txt"),
                   "admin\t123456\tadmin\t\t系统管理员\t1"),
          "accounts.txt 写出 6 列并带启用位");

    AccountService accounts(adminRepo);
    SessionUser adminUser("admin", Role::Admin, "", "系统管理员");
    std::vector<const Account *> reportAccounts;

    check(!accounts.createAccount(student,
                                  Account("s20260001x", "123456",
                                          Role::Student, "20260001", "学生甲"))
               .success,
          "学生不能新建账号（服务层越权拦截）");
    check(!accounts.resetPassword(teacher, "admin", "hack").success,
          "教师不能重置账号密码");
    check(!accounts.listAccounts(student, false, Role::Student, reportAccounts)
               .success,
          "学生不能查看账号列表");

    Result adminResult = accounts.createAccount(
        adminUser, Account("s20260009", "123456", Role::Student, "20260009",
                           "学生测试"));
    check(!adminResult.success && contains(adminResult.message, "学号"),
          "新建学生账号必须绑定已存在的学号");

    adminResult = accounts.createAccount(
        adminUser, Account("stu_test", "123456", Role::Student, "20260013",
                           "学生辛测试号"));
    check(adminResult.success, "管理员可以新建学生账号");
    check(!accounts.createAccount(adminUser,
                                  Account("stu_test", "123456", Role::Student,
                                          "20260013", "学生辛测试号"))
               .success,
          "重复账号被拒绝");

    {
        AuthService adminAuth(adminRepo);
        const Account *account = 0;
        check(adminAuth.login("stu_test", "123456", account).success &&
                  account != 0 && account->getRole() == Role::Student,
              "新建账号可以登录");
    }

    check(accounts.setAccountEnabled(adminUser, "stu_test", false).success,
          "管理员可以禁用账号");
    {
        AuthService adminAuth(adminRepo);
        const Account *account = 0;
        Result disabled = adminAuth.login("stu_test", "123456", account);
        Result wrongPassword = adminAuth.login("stu_test", "bad", account);
        check(!disabled.success &&
                  disabled.message == wrongPassword.message,
              "禁用账号登录失败且不泄露账号状态");
    }
    check(accounts.setAccountEnabled(adminUser, "stu_test", true).success,
          "管理员可以重新启用账号");

    check(accounts.resetPassword(adminUser, "stu_test", "abc123").success,
          "管理员可以重置账号密码");
    {
        AuthService adminAuth(adminRepo);
        const Account *account = 0;
        Result oldPassword = adminAuth.login("stu_test", "123456", account);
        Result newPassword = adminAuth.login("stu_test", "abc123", account);
        check(!oldPassword.success && newPassword.success,
              "重置后旧密码失效、新密码生效");
    }

    SessionUser selfStudent("stu_test", Role::Student, "20260013", "学生辛");
    check(!accounts.changeOwnPassword(selfStudent, "wrong", "n1").success,
          "自助改密校验原密码");
    check(accounts.changeOwnPassword(selfStudent, "abc123", "def456").success,
          "自助改密成功");
    check(!accounts.setAccountEnabled(adminUser, "admin", false).success,
          "不能禁用当前登录的账号");
    check(!accounts.deleteAccount(adminUser, "stu_test").success,
          "删除绑定学生的账号被拒绝");

    adminResult = accounts.createAccount(
        adminUser, Account("tmpadmin", "123456", Role::Admin, "", "临时管理员"));
    check(adminResult.success, "管理员可以新建管理员账号");
    check(accounts.deleteAccount(adminUser, "tmpadmin").success,
          "删除未绑定学生的账号成功");

    TextDataStore adminFinalStore(adminDir);
    Repository adminFinalRepo(adminFinalStore);
    check(adminFinalRepo.load(error) && adminFinalRepo.findAccount("tmpadmin") == 0,
          "账号删除已持久化到文件");

    check(legacyRepo.findAccount("tea") != 0 &&
              legacyRepo.findAccount("tea")->getEnabled(),
          "旧版 5 列账号按启用读取");
    check(contains(readText(legacyDir + "/accounts.txt"),
                   "tea\t123456\tteacher\tt1\t测试老师\t1"),
          "旧账号另存后补上启用位");

    // ---------- 13. （四）3 操作日志 ----------
    const std::string logDataDir = root + "/logdata";
    TextDataStore logStore(logDataDir);
    Repository logRepo(logStore);
    demo::seed(logRepo.data());
    check(logRepo.save(error), "日志测试数据保存成功");

    LogService logs(logDir);
    AuthService logAuth(logRepo, &logs);
    SessionUser logTeacher("t001", Role::Teacher, "t001", "王老师");
    SessionUser logStudent("s20260013", Role::Student, "20260013", "学生辛");
    SessionUser logAdmin("admin", Role::Admin, "", "系统管理员");

    {
        const Account *account = 0;
        check(!logAuth.login("t001", "bad", account).success,
              "错误密码登录失败");
        check(logAuth.login("t001", "123456", account).success,
              "教师登录成功");
        check(logAuth.login("s20260013", "123456", account).success,
              "学生登录成功");
    }

    std::vector<std::string> logFiles;
    check(fileio::listFiles(logDir, ".log", logFiles, error) && logFiles.size() == 1,
          "按日期生成单个日志文件");
    std::string logText = logFiles.empty() ? std::string() : readText(logFiles[0]);
    check(contains(logText, "t001") && contains(logText, "登录"),
          "日志记录账号与动作");
    check(!contains(logText, "123456"), "日志不记录明文密码");

    GradeService logGrades(logRepo, &logs);
    check(logGrades.setScore(logTeacher, "C2602", "E_T1", "20260013", "S_MATH",
                             61)
              .success,
          "带日志的教师改分成功");
    logText = readText(logFiles[0]);
    check(contains(logText, "成绩修改"), "日志记录成绩修改");

    std::vector<LogEntry> logRows;
    Result logResult = logs.query(logStudent, LogFilter(), logRows);
    bool onlyOwnLogin = logResult.success && !logRows.empty();
    for (size_t i = 0; i < logRows.size(); ++i)
    {
        if (logRows[i].username != "s20260013" || logRows[i].action != "登录")
            onlyOwnLogin = false;
    }
    check(onlyOwnLogin, "学生只能看到自己的登录记录");

    logResult = logs.query(logTeacher, LogFilter(), logRows);
    bool onlyOwn = logResult.success && !logRows.empty();
    for (size_t i = 0; i < logRows.size(); ++i)
    {
        if (logRows[i].username != "t001")
            onlyOwn = false;
    }
    check(onlyOwn, "教师只能看到自己的操作记录");

    LogFilter scoreFilter;
    scoreFilter.action = "成绩修改";
    logResult = logs.query(logAdmin, scoreFilter, logRows);
    check(logResult.success && logRows.size() == 1,
          "管理员可按动作检索日志");

    logResult = logs.query(logAdmin, LogFilter(), logRows);
    check(logResult.success && logRows.size() >= 4, "管理员可检索全部日志");

    const std::string logExportPath = root + "/logs-export.txt";
    check(logs.exportRows(logAdmin, logRows, logExportPath).success &&
              contains(readText(logExportPath), "成绩修改"),
          "管理员可导出操作日志");
    check(!logs.exportRows(logStudent, logRows, root + "/logs-export2.txt")
               .success,
          "学生不能导出操作日志");

    check(!logs.clear(logTeacher).success, "教师不能清空操作日志");
    check(logs.clear(logAdmin).success, "管理员可以清空操作日志");
    logFiles.clear();
    check(fileio::listFiles(logDir, ".log", logFiles, error) &&
              logFiles.size() == 1 &&
              contains(readText(logFiles[0]), "清空日志"),
          "清空后只保留一条清空记录");

    // ---------- 14. （三）3 全量数据管理与（五）3 多班级横向对比 ----------
    const std::string dataAdminDir = root + "/dataadmin";
    TextDataStore dataAdminStore(dataAdminDir);
    Repository dataAdminRepo(dataAdminStore);
    demo::seed(dataAdminRepo.data());
    check(dataAdminRepo.save(error), "数据管理测试数据保存成功");

    SessionUser dataAdminUser("admin", Role::Admin, "", "系统管理员");
    DataAdminService dataAdmin(dataAdminRepo);

    check(!dataAdmin.addClass(teacher, ClassGroup("C2603", "软件2603", 2026, ""))
               .success,
          "教师不能新增班级（服务层越权拦截）");
    check(!dataAdmin.removeClass(student, "C2601").success, "学生不能删除班级");

    check(dataAdmin.addClass(dataAdminUser,
                             ClassGroup("C2603", "软件2603", 2026, ""))
              .success,
          "管理员可以新增班级");
    const Teacher *originalT2 = dataAdminRepo.findTeacher("t002");
    std::vector<std::string> t2Classes = originalT2->getClassIds();
    check(dataAdmin.updateClass(dataAdminUser,
                                ClassGroup("C2603", "软件2603", 2026, "t002"))
              .success,
          "管理员可以修改班级");
    check(dataAdminRepo.findTeacher("t002")->teaches("C2603"),
          "设置班主任时自动加入该教师的任教班级");
    bool c3HasT2 = false;
    std::vector<const Teacher *> c3Teachers =
        dataAdminRepo.teachersOfClass("C2603");
    for (size_t i = 0; i < c3Teachers.size(); ++i)
        if (c3Teachers[i]->getId() == "t002")
            c3HasT2 = true;
    check(c3HasT2, "设置班主任后班级任课教师列表立即包含该教师");
    check(!dataAdmin
               .updateTeacher(dataAdminUser,
                              Teacher("t002", originalT2->getName(), t2Classes))
               .success,
          "教师仍是班主任时不能从任教班级中移除该班");
    check(dataAdmin.updateClass(dataAdminUser,
                                ClassGroup("C2603", "软件2603", 2026, ""))
              .success,
          "可以清空班级班主任");
    check(dataAdmin
              .updateTeacher(dataAdminUser,
                             Teacher("t002", originalT2->getName(), t2Classes))
              .success,
          "不再担任班主任后可以调整任教班级");
    check(!dataAdmin.removeClass(dataAdminUser, "C2601").success,
          "仍有学生的班级不能删除");
    check(dataAdmin.removeClass(dataAdminUser, "C2603").success,
          "空班级可以删除");

    check(dataAdmin.addStudent(dataAdminUser,
                               Student("20260099", "学生测试", "男", 2026, "C2601",
                                       "13800000099"))
              .success,
          "管理员可以新增学生");
    check(!dataAdmin.addStudent(dataAdminUser,
                                Student("20260099", "学生测试", "男", 2026, "C2601",
                                        "13800000099"))
               .success,
          "重复学号被拒绝");
    check(!dataAdmin.addStudent(dataAdminUser,
                                Student("20260098", "班级不存在", "男", 2026, "C9999",
                                        "13800000098"))
               .success,
          "班级不存在时新增学生被拒绝");
    check(dataAdmin.updateStudent(dataAdminUser,
                                  Student("20260099", "学生改名", "女", 2026,
                                          "C2601", "13800000099"))
              .success,
          "管理员可以修改学生信息");
    check(!dataAdmin.removeStudent(dataAdminUser, "20260001").success,
          "仍有成绩的学生不能删除");
    check(!dataAdmin.removeStudent(dataAdminUser, "20260097").success,
          "学生不存在时删除被拒绝");
    check(dataAdmin.removeStudent(dataAdminUser, "20260099").success,
          "无成绩无账号的学生可以删除");

    check(dataAdmin.addSubject(dataAdminUser, Subject("S_PHY", "物理", 100, 60))
              .success,
          "管理员可以新增科目");
    check(!dataAdmin.addSubject(dataAdminUser, Subject("S_PHY", "物理", 100, 60))
               .success,
          "重复科目编号被拒绝");
    check(!dataAdmin.removeSubject(dataAdminUser, "S_MATH").success,
          "被考试引用的科目不能删除");
    check(!dataAdmin.updateSubject(dataAdminUser, Subject("S_MATH", "数学", 80, 60))
               .success,
          "新满分低于已有成绩时拒绝修改科目");
    check(dataAdmin.updateSubject(dataAdminUser, Subject("S_PHY", "物理", 50, 30))
              .success,
          "管理员可以修改科目");
    check(dataAdmin.removeSubject(dataAdminUser, "S_PHY").success,
          "未被引用的科目可以删除");

    check(dataAdmin.addSubject(dataAdminUser,
                               Subject("S_TMP", "临时课程", 100, 60))
              .success,
          "为学期课程约束测试新增课程");
    check(dataAdmin.addExam(dataAdminUser,
                            Exam("E_QUIZ", "小测", "2026-12-01",
                                 std::vector<std::string>(1, "S_TMP")))
              .success,
          "管理员可以新增学期");
    check(!dataAdmin.addExam(dataAdminUser,
                             Exam("E_DUP", "重复课程", "2026-12-02",
                                  std::vector<std::string>(1, "S_MATH")))
               .success,
          "课程已属于其他学期时拒绝新增学期");
    check(!dataAdmin.addExam(dataAdminUser,
                             Exam("E_BAD", "坏考试", "2026-12-02",
                                  std::vector<std::string>(1, "S_NONE")))
               .success,
          "学期包含不存在的课程时被拒绝");
    check(!dataAdmin.removeExam(dataAdminUser, "E_T1").success,
          "仍有成绩的学期不能删除");
    check(dataAdmin.removeExam(dataAdminUser, "E_QUIZ").success &&
              dataAdmin.removeSubject(dataAdminUser, "S_TMP").success,
          "无成绩的学期与课程可以删除");

    {
        FlakyStore dataAdminFlaky(dataAdminDir);
        Repository flakyRepo(dataAdminFlaky);
        check(flakyRepo.load(error), "数据管理回滚测试加载成功");
        DataAdminService flakyData(flakyRepo);
        size_t before = flakyRepo.data().classes.size();
        dataAdminFlaky.failNextSave();
        Result rollback = flakyData.addClass(
            dataAdminUser, ClassGroup("C2609", "回滚班", 2026, ""));
        check(!rollback.success && contains(rollback.message, "回滚") &&
                  flakyRepo.data().classes.size() == before,
              "保存失败时班级改动回滚");
    }

    StatisticsService dataAdminStats(dataAdminRepo);
    CompareService compare(dataAdminRepo, dataAdminStats);
    std::vector<ClassCompareRow> compareRows;
    Result compareResult = compare.compareClasses(
        dataAdminUser, "E_T1", "S_MATH", std::vector<std::string>(),
        compareRows);
    check(compareResult.success && compareRows.size() == 2,
          "管理员可以横向对比全部班级");
    check(compareRows[0].classId == "C2601",
          "对比结果按平均分降序（软件2601 在前）");

    SubjectStatistics singleStats;
    check(dataAdminStats.compute(dataAdminUser, "C2601", "E_T1", "S_MATH",
                                 singleStats)
              .success,
          "单班统计可用于核对对比口径");
    checkNear(compareRows[0].average, singleStats.average, 1e-9,
              "对比的平均分与单班统计一致");
    checkNear(compareRows[0].excellentRate, 0.2, 1e-9,
              "优秀率由 90-100 档派生（软件2601 数学 1/5）");

    compareResult = compare.compareClasses(dataAdminUser, "E_T1", "",
                                           std::vector<std::string>(),
                                           compareRows);
    check(compareResult.success && compareRows.size() == 2,
          "管理员可按学期整体对比全部课程");
    check(compareRows[0].classId == "C2601" &&
              compareRows[0].normalCount == 15 &&
              compareRows[1].normalCount == 11,
          "学期整体对比：软件2601 15 人次、软件2602 11 人次，按平均分降序");
    checkNear(compareRows[0].average, 1158.0 / 15.0, 1e-9,
              "软件2601 第一学期全部课程平均分 77.20");
    checkNear(compareRows[0].averageGpa, 135.0 / 60.0, 1e-9,
              "软件2601 第一学期全部课程平均绩点 2.25");
    checkNear(compareRows[0].passRate, 100.0 * 13.0 / 15.0, 1e-9,
              "软件2601 第一学期全部课程及格率 86.67%");

    compareResult = compare.compareClasses(teacher, "E_T1", "S_MATH",
                                           std::vector<std::string>(1, "C2602"),
                                           compareRows);
    check(compareResult.success && compareRows.size() == 1,
          "教师可以对比自己任教的班级");
    compareResult = compare.compareClasses(teacher2, "E_T1", "S_MATH",
                                           std::vector<std::string>(1, "C2602"),
                                           compareRows);
    check(!compareResult.success && contains(compareResult.message, "越权"),
          "教师不能对比未任教的班级");
    compareResult = compare.compareClasses(student, "E_T1", "S_MATH",
                                           std::vector<std::string>(),
                                           compareRows);
    check(!compareResult.success, "学生不能做班级横向对比");
    compareResult = compare.compareClasses(dataAdminUser, "E_T1", "S_NONE",
                                           std::vector<std::string>(),
                                           compareRows);
    check(!compareResult.success, "不存在的科目被拒绝");

    check(dataAdmin.addSubject(dataAdminUser, Subject("S_X", "临时科目", 100, 60))
              .success &&
              dataAdmin.addExam(dataAdminUser,
                                Exam("E_X", "临时考试", "2026-12-02",
                                     std::vector<std::string>(1, "S_X")))
                  .success,
          "临时科目与考试可用于可比性校验");
    compareResult = compare.compareClasses(dataAdminUser, "E_X", "S_MATH",
                                           std::vector<std::string>(),
                                           compareRows);
    check(!compareResult.success && contains(compareResult.message, "不属于"),
          "科目不属于所选考试时拒绝对比");
    check(dataAdmin.removeExam(dataAdminUser, "E_X").success &&
              dataAdmin.removeSubject(dataAdminUser, "S_X").success,
          "临时科目与考试清理成功");

    // ---------- 15. （四）1 批量导入导出与（五）4 多条件组合筛选 ----------
    {
        const std::string batchDir = root + "/batch";
        const std::string batchDataDir = batchDir + "/data";
        const std::string batchExportDir = batchDir + "/exports";
        const std::string batchLogDir = batchDir + "/logs";

        TextDataStore batchStore(batchDataDir);
        Repository batchRepo(batchStore);
        demo::seed(batchRepo.data());
        check(batchRepo.save(error), "批量导入测试数据保存成功");

        LogService batchLogs(batchLogDir, batchExportDir);
        GradeService batchGrades(batchRepo, &batchLogs);
        ImportService importer(batchRepo, batchGrades, &batchLogs);
        SessionUser batchAdmin("admin", Role::Admin, "", "系统管理员");
        SessionUser batchStudent("s20260013", Role::Student, "20260013", "学生辛");

        // 合法导入：4 列，一行正常、一行缺考
        const std::string importFile = batchDir + "/import-ok.txt";
        fileio::writeFile(importFile,
                          "学号\t考试编号\t科目编号\t分数\n"
                          "20260013\tE_T1\tS_MATH\t70\n"
                          "20260014\tE_T1\tS_MATH\t缺考\n",
                          error);
        int imported = 0;
        std::string report;
        Result importResult =
            importer.importScores(batchAdmin, importFile, "", imported, report);
        check(importResult.success && imported == 2,
              "批量导入 2 行成功并跳过表头");
        check(batchRepo.findScore("20260013", "E_T1", "S_MATH") != 0 &&
                  batchRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 70,
              "批量导入后成绩已写入");
        check(batchRepo.findScore("20260014", "E_T1", "S_MATH") != 0 &&
                  !batchRepo.findScore("20260014", "E_T1", "S_MATH")->isNormal(),
              "分数列写缺考时按缺考导入");

        // 非法行整批拒绝，原数据不动
        const std::string badFile = batchDir + "/import-bad.txt";
        fileio::writeFile(badFile,
                          "20260013\tE_T1\tS_MATH\t80\n"
                          "20260014\tE_T1\tS_MATH\t101\n",
                          error);
        int badCount = 0;
        std::string badReport;
        Result badResult =
            importer.importScores(batchAdmin, badFile, "", badCount, badReport);
        check(!badResult.success && contains(badResult.message, "第 2 行"),
              "越界分数定位到出错行并整批拒绝");
        check(batchRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() == 70,
              "导入失败时原成绩保持不变");

        // 教师只能导入任教班级
        SessionUser batchTeacher2("t002", Role::Teacher, "t002", "李老师");
        const std::string otherFile = batchDir + "/import-other.txt";
        fileio::writeFile(otherFile, "20260013\tE_T1\tS_ENG\t88\n", error);
        int otherCount = 0;
        Result otherResult =
            importer.importScores(batchTeacher2, otherFile, "", otherCount, badReport);
        check(!otherResult.success && contains(otherResult.message, "越权"),
              "教师导入非任教班级成绩被拒绝");

        // 3 列文件 + 默认考试
        const std::string threeFile = batchDir + "/import-3col.txt";
        fileio::writeFile(threeFile, "20260013\tS_ENG\t88\n", error);
        int threeCount = 0;
        Result threeResult =
            importer.importScores(batchAdmin, threeFile, "E_T1", threeCount, report);
        check(threeResult.success && threeCount == 1 &&
                  batchRepo.findScore("20260013", "E_T1", "S_ENG")->getScore() == 88,
              "3 列文件按默认考试导入");

        // 文件内重复行拒绝
        const std::string dupFile = batchDir + "/import-dup.txt";
        fileio::writeFile(dupFile,
                          "20260013\tE_T1\tS_MATH\t81\n"
                          "20260013\tE_T1\tS_MATH\t82\n",
                          error);
        Result dupResult =
            importer.importScores(batchAdmin, dupFile, "", badCount, badReport);
        check(!dupResult.success && contains(dupResult.message, "重复"),
              "同一学生/考试/科目重复行被拒绝");

        // 保存失败时回滚（导入过程中第二行写盘失败）
        FlakyStore importFlaky(batchDataDir);
        Repository importFlakyRepo(importFlaky);
        check(importFlakyRepo.load(error), "导入回滚测试加载成功");
        GradeService flakyGrades(importFlakyRepo);
        ImportService flakyImporter(importFlakyRepo, flakyGrades);
        const std::string rollbackFile = batchDir + "/import-rollback.txt";
        fileio::writeFile(rollbackFile,
                          "20260013\tE_T1\tS_CS\t91\n"
                          "20260014\tE_T1\tS_CS\t92\n",
                          error);
        int rbCount = 0;
        // 第一行 setScore 只做内存修改，第二行触发保存失败前先快照；这里验证失败后
        // 内存回到导入前状态。
        const ScoreRecord *beforeRecord = importFlakyRepo.findScore("20260013", "E_T1", "S_CS");
        const int beforeScore = beforeRecord != 0 ? beforeRecord->getScore() : -1;
        const size_t beforeCount = importFlakyRepo.data().scores.size();
        importFlaky.failNextSave();
        Result rbResult =
            flakyImporter.importScores(batchAdmin, rollbackFile, "", rbCount, badReport);
        const ScoreRecord *afterRecord = importFlakyRepo.findScore("20260013", "E_T1", "S_CS");
        check(!rbResult.success &&
                  (afterRecord != 0 ? afterRecord->getScore() : -1) == beforeScore &&
                  importFlakyRepo.data().scores.size() == beforeCount,
              "批量导入保存失败时回滚到导入前状态");

        // 批量导出：五类分类存储
        RankingService batchRankings(batchRepo);
        StatisticsService batchStats(batchRepo);
        TrendService batchTrends(batchRepo);
        BatchExportService batchExport(batchRepo, batchRankings, batchStats,
                                       batchTrends, batchLogs, batchExportDir);
        std::vector<std::string> exportPaths;
        Result exportResult =
            batchExport.exportAll(batchAdmin, "E_T1", exportPaths);
        check(exportResult.success && exportPaths.size() == 9,
              "管理员批量导出五类共 9 个文件（2 班 × 4 类 + 日志）");
        bool allExist = true;
        bool categorized = true;
        for (size_t i = 0; i < exportPaths.size(); ++i)
        {
            if (!fileio::pathExists(exportPaths[i]))
                allExist = false;
            if (exportPaths[i].find(batchExportDir + "/") == std::string::npos)
                categorized = false;
        }
        check(allExist && categorized && exportPaths.size() > 0 &&
                  contains(exportPaths[0], "/学生信息/"),
              "导出文件按类型分目录存放且全部存在");
        check(contains(exportPaths[0], "软件2601") ||
                  contains(exportPaths[0], "C2601"),
              "导出文件名含班级标识");

        SessionUser batchTeacher1("t001", Role::Teacher, "t001", "王老师");
        exportPaths.clear();
        Result teacherExport =
            batchExport.exportAll(batchTeacher1, "E_T1", exportPaths);
        check(teacherExport.success && exportPaths.size() == 9,
              "教师批量导出覆盖任教的两个班级");
        check(!batchExport.exportAll(batchStudent, "E_T1", exportPaths).success,
              "学生不能批量导出");

        // 多条件组合筛选
        const std::string screenDir = root + "/screen";
        TextDataStore screenStore(screenDir);
        Repository screenRepo(screenStore);
        demo::seed(screenRepo.data());
        check(screenRepo.save(error), "筛选测试数据保存成功");
        ScreenService screen(screenRepo);
        SessionUser screenAdmin("admin", Role::Admin, "", "系统管理员");
        SessionUser screenTeacher2("t002", Role::Teacher, "t002", "李老师");

        ScreenFilter filter;
        filter.classIds.push_back("C2602");
        filter.examId = "E_T1";
        filter.subjectIds.push_back("S_MATH");
        filter.status = "normal";
        std::vector<ScreenRow> screenRows;
        Result screenResult = screen.screen(screenAdmin, filter,
                                            std::vector<ScreenSortKey>(),
                                            screenRows);
        check(screenResult.success && screenRows.size() == 3,
              "组合筛选：班级+考试+科目+正常状态命中 3 行");

        filter.keyword = "学生辛";
        screenRows.clear();
        screenResult = screen.screen(screenAdmin, filter,
                                     std::vector<ScreenSortKey>(),
                                     screenRows);
        check(screenResult.success && screenRows.size() == 1 &&
                  screenRows[0].studentId == "20260013",
              "关键字按姓名模糊匹配命中 1 行");

        filter.keyword.clear();
        filter.minScore = 70;
        filter.maxScore = 100;
        screenRows.clear();
        screenResult = screen.screen(screenAdmin, filter,
                                     std::vector<ScreenSortKey>(),
                                     screenRows);
        check(screenResult.success && screenRows.size() == 2 &&
                  screenRows[0].score == 80 && screenRows[1].score == 80,
              "分数段 70-100 只保留正常成绩且命中 2 行");

        filter.minScore = 0;
        filter.maxScore = 100;
        filter.status = "missing";
        screenRows.clear();
        screenResult = screen.screen(screenAdmin, filter,
                                     std::vector<ScreenSortKey>(),
                                     screenRows);
        check(screenResult.success && screenRows.size() == 1 &&
                  !screenRows[0].hasRecord,
              "状态筛选 missing 命中未录入记录");

        ScreenFilter failedFilter;
        failedFilter.examId = "E_T1";
        failedFilter.status = "failed";
        screenRows.clear();
        screenResult = screen.screen(screenAdmin, failedFilter,
                                     std::vector<ScreenSortKey>(),
                                     screenRows);
        check(screenResult.success && screenRows.size() == 4,
              "状态筛选 failed 命中第一学期 4 条不及格记录");
        ScreenSummary failedSummary = ScreenService::summarize(screenRows);
        check(failedSummary.normalCount == 4 &&
                  failedSummary.failedCount == 4 &&
                  failedSummary.passRate == 0.0,
              "筛选结果汇总：4 条正常成绩全部不及格");

        // 多列排序：班级升序 → 分数降序
        ScreenFilter allFilter;
        allFilter.examId = "E_T1";
        allFilter.subjectIds.push_back("S_MATH");
        allFilter.status = "normal";
        std::vector<ScreenSortKey> keys;
        keys.push_back(ScreenSortKey(3, true));
        keys.push_back(ScreenSortKey(5, false));
        screenRows.clear();
        screenResult = screen.screen(screenAdmin, allFilter, keys, screenRows);
        check(screenResult.success && screenRows.size() == 8 &&
                  screenRows[0].classId == "C2601" &&
                  screenRows[0].score == 95 &&
                  screenRows[7].classId == "C2602",
              "多列排序：班级升序、分数降序");
        ScreenSummary allSummary = ScreenService::summarize(screenRows);
        check(allSummary.normalCount == 8 &&
                  allSummary.passedCount == 6 &&
                  allSummary.failedCount == 2,
              "筛选结果汇总：8 条正常成绩，6 及格 2 不及格");
        checkNear(allSummary.average, 602.0 / 8.0, 1e-9,
                  "筛选结果汇总平均分 75.25");
        checkNear(allSummary.passRate, 75.0, 1e-9,
                  "筛选结果汇总及格率 75.0%");

        ScreenFilter mismatch;
        mismatch.examId = "E_T2";
        mismatch.subjectIds.push_back("S_MATH");
        screenRows.clear();
        screenResult = screen.screen(screenAdmin, mismatch,
                                     std::vector<ScreenSortKey>(), screenRows);
        check(!screenResult.success &&
                  contains(screenResult.message, "不属于"),
              "课程不属于所选学期时拒绝筛选");

        // 越权
        ScreenFilter otherClass;
        otherClass.classIds.push_back("C2602");
        screenRows.clear();
        screenResult = screen.screen(screenTeacher2, otherClass,
                                     std::vector<ScreenSortKey>(),
                                     screenRows);
        check(!screenResult.success && contains(screenResult.message, "越权"),
              "教师不能筛选未任教班级");
        check(!screen.screen(batchStudent, ScreenFilter(),
                             std::vector<ScreenSortKey>(), screenRows)
                   .success,
              "学生不能使用组合筛选");

        // 筛选结果导出
        const std::string screenExport = root + "/screen-export.txt";
        allFilter.status = "normal";
        screenRows.clear();
        screen.screen(screenAdmin, allFilter, std::vector<ScreenSortKey>(),
                      screenRows);
        check(screen.exportRows(screenAdmin, screenRows, screenExport).success &&
                  contains(readText(screenExport), "学号\t姓名\t班级"),
              "筛选结果可导出为 TXT");
    }

    // ---------- 16. 全项目核查与缺口补齐专项验证 ----------
    {
        const std::string auditDir = root + "/full-audit";
        const std::string auditDataDir = auditDir + "/data";
        const std::string auditLogDir = auditDir + "/logs";
        const std::string auditExportDir = auditDir + "/exports";
        const std::string auditBackupDir = auditDir + "/backups";

        TextDataStore auditStore(auditDataDir);
        Repository auditRepo(auditStore);
        demo::seed(auditRepo.data());
        check(auditRepo.save(error), "专项审计测试数据保存成功");

        LogService auditLogs(auditLogDir, auditExportDir);
        DataAdminService auditDataAdmin(auditRepo, &auditLogs);
        AccountService auditAccounts(auditRepo, &auditLogs);
        ScreenService auditScreen(auditRepo, &auditLogs);
        BackupService auditBackups(auditRepo, auditBackupDir, &auditLogs);
        StatisticsService auditStats(auditRepo);
        CompareService auditCompare(auditRepo, auditStats);

        SessionUser auditAdmin("admin", Role::Admin, "", "系统管理员");
        SessionUser auditTeacher("t001", Role::Teacher, "t001", "王老师");
        SessionUser auditStudent("s20260013", Role::Student, "20260013", "学生辛");

        // 1. ScreenService 缺考筛选 Bug 2 修复与筛选导出日志埋点
        ScreenFilter absentFilter;
        absentFilter.examId = "E_T2";
        absentFilter.subjectIds.push_back("S_DM");
        absentFilter.status = "absent";
        std::vector<ScreenRow> absentRows;
        Result absentRes = auditScreen.screen(
            auditAdmin, absentFilter, std::vector<ScreenSortKey>(), absentRows);
        check(absentRes.success && absentRows.size() == 1 &&
                  absentRows[0].studentId == "20260004",
              "ScreenService status=absent 准确命中第二学期英语缺考学生丁");

        const std::string screenLogExport = auditExportDir + "/audit-screen.txt";
        check(auditScreen.exportRows(auditTeacher, absentRows, screenLogExport)
                  .success,
              "教师可导出筛选结果并写入日志");

        // 2. CompareService passRate 百分数单位校验（应为 0-100 而非 0-1）
        std::vector<ClassCompareRow> cmpRows;
        check(auditCompare.compareClasses(auditAdmin, "E_T1", "S_MATH",
                                          std::vector<std::string>(), cmpRows)
                      .success &&
                  cmpRows.size() == 2,
              "多班级对比返回 2 个班级");
        checkNear(cmpRows[0].passRate, 80.0, 1e-9,
                  "软件2601 第一学期数学及格率口径为 80.0（百分比数值）");

        // 3. DataAdminService 学生改名同步账号 + 教师增删改 + 成绩删除与清空
        check(auditDataAdmin
                  .updateStudent(auditAdmin,
                                 Student("20260001", "学生甲超管改", "男", 2026,
                                         "C2601", "13800000000"))
                  .success,
              "管理员修改学生姓名成功");
        check(auditRepo.findAccount("s20260001") != 0 &&
                  auditRepo.findAccount("s20260001")->getDisplayName() ==
                      "学生甲超管改",
              "DataAdminService 修改学生姓名同步更新账号显示名");

        std::vector<std::string> tClasses;
        tClasses.push_back("C2601");
        check(auditDataAdmin
                  .addTeacher(auditAdmin, Teacher("t003", "张老师", tClasses))
                  .success,
              "管理员可以新增教师");
        std::vector<const Teacher *> c1Teachers =
            auditRepo.teachersOfClass("C2601");
        bool t003InC1 = false;
        for (size_t i = 0; i < c1Teachers.size(); ++i)
            if (c1Teachers[i]->getId() == "t003")
                t003InC1 = true;
        check(t003InC1, "新增教师后班级任课教师列表立即包含该教师");
        tClasses.push_back("C2602");
        check(auditDataAdmin
                  .updateTeacher(auditAdmin, Teacher("t003", "张老师改", tClasses))
                  .success,
              "管理员可以修改教师姓名与任教班级");
        check(!auditDataAdmin.removeTeacher(auditAdmin, "t001").success,
              "担任班主任或绑定账号的教师不能删除");

        // 新增测试学生与成绩 -> 删单条成绩 -> 清空剩余成绩 -> 删学生
        check(auditDataAdmin
                  .addStudent(auditAdmin, Student("20269999", "待清理学生", "男",
                                                  2026, "C2601", "13900009999"))
                  .success,
              "管理员新增待清理学生成功");
        GradeService auditGrades(auditRepo, &auditLogs);
        check(auditGrades
                  .setScore(auditAdmin, "C2601", "E_T1", "20269999", "S_MATH",
                            77)
                  .success &&
                  auditGrades
                      .setScore(auditAdmin, "C2601", "E_T1", "20269999",
                                "S_ENG", 88)
                      .success,
              "管理员为待清理学生录入两科成绩成功");
        check(!auditDataAdmin.removeStudent(auditAdmin, "20269999").success,
              "仍有成绩的学生无法直接删除");
        check(auditDataAdmin
                  .removeScore(auditAdmin, "20269999", "E_T1", "S_MATH")
                  .success &&
                  auditRepo.findScore("20269999", "E_T1", "S_MATH") == 0,
              "管理员可以删除单条成绩记录");
        int clearedCount = 0;
        check(auditDataAdmin
                  .clearStudentScores(auditAdmin, "20269999", clearedCount)
                  .success &&
                  clearedCount == 1,
              "管理员可以一键清空学生剩余成绩记录");
        check(auditDataAdmin.removeStudent(auditAdmin, "20269999").success,
              "清空成绩后可顺利删除学生");

        // 4. AccountService 批量初始化、批量启停、批量删除
        check(auditDataAdmin
                  .addStudent(auditAdmin, Student("20268888", "批量新生", "女",
                                                  2026, "C2602", "13700008888"))
                  .success,
              "新增无账号学生成功");
        int batchCreated = 0;
        check(auditAccounts
                  .batchCreateMissingAccounts(auditAdmin, "654321", batchCreated)
                  .success &&
                  batchCreated == 2 &&
                  auditRepo.findAccount("s20268888") != 0 &&
                  auditRepo.findAccount("t003") != 0,
              "批量初始化自动为未建号学生与教师生成默认账号");

        std::vector<std::string> batchNames;
        batchNames.push_back("s20268888");
        batchNames.push_back("t003");
        int batchUpdated = 0;
        check(auditAccounts
                  .batchSetAccountsEnabled(auditAdmin, batchNames, false,
                                           batchUpdated)
                  .success &&
                  batchUpdated == 2 &&
                  !auditRepo.findAccount("s20268888")->getEnabled() &&
                  !auditRepo.findAccount("t003")->getEnabled(),
              "管理员可以批量禁用多个账号");

        std::vector<std::string> badBatch = batchNames;
        badBatch.push_back("admin");
        check(!auditAccounts
                   .batchSetAccountsEnabled(auditAdmin, badBatch, false,
                                            batchUpdated)
                   .success,
              "批量禁用包含当前管理员账号时整批拒绝");

        check(!auditAccounts.batchDeleteAccounts(auditAdmin, batchNames,
                                                 batchUpdated)
                   .success,
              "批量删除仍绑定学生/教师的账号整批拒绝");

        // 5. BackupService 一键备份、列表查询、篡改后恢复、损坏备份拒绝与越权拦截
        std::string backupPath;
        check(!auditBackups.createBackup(auditTeacher, backupPath).success,
              "非管理员不能备份系统数据");
        check(auditBackups.createBackup(auditAdmin, backupPath).success &&
                  fileio::isDirectory(backupPath),
              "管理员可创建完整系统数据备份");
        std::vector<BackupInfo> backupList;
        check(auditBackups.listBackups(auditAdmin, backupList).success &&
                  backupList.size() == 1,
              "管理员可列出已创建的备份目录");

        // 篡改一个成绩后再从备份恢复
        check(auditGrades
                  .setScore(auditAdmin, "C2602", "E_T1", "20260013", "S_MATH",
                            99)
                  .success &&
                  auditRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() ==
                      99,
              "恢复前成绩已修改为 99");
        check(!auditBackups.restoreBackup(auditStudent, backupPath).success,
              "非管理员不能恢复系统数据");
        check(auditBackups.restoreBackup(auditAdmin, backupPath).success &&
                  auditRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() ==
                      59,
              "从备份恢复后内存与磁盘数据均还原至备份时状态");

        const std::string brokenBackup = auditBackupDir + "/broken";
        fileio::ensureDirectory(brokenBackup, error);
        fileio::writeFile(brokenBackup + "/students.txt", "S1\t坏数据\n", error);
        check(!auditBackups.restoreBackup(auditAdmin, brokenBackup).success,
              "残缺或损坏的备份目录被拒绝恢复，当前数据不受影响");

        std::vector<LogEntry> auditLogRows;
        check(auditLogs.query(auditAdmin, LogFilter(), auditLogRows).success,
              "审计日志查询成功");
        bool hasScreenExportLog = false;
        bool hasBackupLog = false;
        bool hasRestoreLog = false;
        for (size_t i = 0; i < auditLogRows.size(); ++i)
        {
            if (auditLogRows[i].action == "筛选结果导出" &&
                auditLogRows[i].result == "成功")
                hasScreenExportLog = true;
            if (auditLogRows[i].action == "数据备份" &&
                auditLogRows[i].result == "成功")
                hasBackupLog = true;
            if (auditLogRows[i].action == "数据恢复" &&
                auditLogRows[i].result == "成功")
                hasRestoreLog = true;
        }
        check(hasScreenExportLog && hasBackupLog && hasRestoreLog,
              "操作日志完整记录筛选导出、数据备份与数据恢复事件");
    }

    // ---------- 16. 大学学期课程：每学期课程可不同，学生按学期查看 ----------
    {
        const std::string courseDir = root + "/courseview";
        TextDataStore courseStore(courseDir);
        Repository courseRepo(courseStore);
        demo::seed(courseRepo.data());
        check(courseRepo.save(error), "学期课程测试数据保存成功");

        check(courseRepo.findSubject("S_MATH") != 0 &&
                  courseRepo.findSubject("S_MATH")->getName() == "高等数学" &&
                  courseRepo.findSubject("S_ENG") != 0 &&
                  courseRepo.findSubject("S_ENG")->getName() == "大学英语" &&
                  courseRepo.findSubject("S_CS") != 0 &&
                  courseRepo.findSubject("S_CS")->getName() == "C++程序设计" &&
                  courseRepo.findSubject("S_LA") != 0 &&
                  courseRepo.findSubject("S_LA")->getName() == "线性代数" &&
                  courseRepo.findSubject("S_DM") != 0 &&
                  courseRepo.findSubject("S_DM")->getName() == "离散数学" &&
                  courseRepo.findSubject("S_DS") != 0 &&
                  courseRepo.findSubject("S_DS")->getName() == "数据结构",
              "演示课程采用大学课程名称（高等数学/大学英语/C++程序设计/线性代数/离散数学/数据结构）");

        const Exam *firstExam = courseRepo.findExam("E_T1");
        const Exam *secondExam = courseRepo.findExam("E_T2");
        check(firstExam != 0 && secondExam != 0 &&
                  firstExam->includesSubject("S_CS") &&
                  firstExam->includesSubject("S_MATH") &&
                  firstExam->includesSubject("S_ENG") &&
                  !firstExam->includesSubject("S_DS") &&
                  !firstExam->includesSubject("S_LA") &&
                  !firstExam->includesSubject("S_DM") &&
                  secondExam->includesSubject("S_LA") &&
                  secondExam->includesSubject("S_DM") &&
                  secondExam->includesSubject("S_DS") &&
                  !secondExam->includesSubject("S_CS") &&
                  !secondExam->includesSubject("S_MATH") &&
                  !secondExam->includesSubject("S_ENG") &&
                  courseRepo.findExamForSubject("S_MATH") != 0 &&
                  courseRepo.findExamForSubject("S_MATH")->getId() == "E_T1" &&
                  courseRepo.findExamForSubject("S_DS") != 0 &&
                  courseRepo.findExamForSubject("S_DS")->getId() == "E_T2",
              "一门课程只属于一个学期：第一学期与第二学期课程互不重复");

        GradeService semesterGrades(courseRepo);
        SessionUser semesterStudent("s20260013", Role::Student, "20260013",
                                    "学生辛");

        StudentExamReport secondReport;
        Result result = semesterGrades.queryForStudent(
            semesterStudent, "20260013", "E_T2", secondReport);
        check(result.success && secondReport.subjects.size() == 3 &&
                  secondReport.subjects[0].subjectName == "线性代数" &&
                  secondReport.subjects[0].score == 66 &&
                  secondReport.subjects[1].subjectName == "离散数学" &&
                  secondReport.subjects[1].score == 70 &&
                  secondReport.subjects[2].subjectName == "数据结构" &&
                  secondReport.subjects[2].score == 60,
              "学生按学期查看第二学期课程：线性代数 66、离散数学 70、数据结构 60");
        check(secondReport.total == 196 && secondReport.complete,
              "学生第二学期按学期汇总总分 196");

        StudentExamReport firstReport;
        result = semesterGrades.queryForStudent(
            semesterStudent, "20260013", "E_T1", firstReport);
        check(result.success && firstReport.subjects.size() == 3 &&
                  firstReport.subjects[2].subjectName == "C++程序设计" &&
                  firstReport.subjects[2].score == 55,
              "第一学期课程列表保持独立（C++程序设计 55）");

        result = semesterGrades.queryForStudent(
            semesterStudent, "20260011", "E_T2", secondReport);
        check(!result.success && contains(result.message, "越权"),
              "学生不能按学期查看他人成绩");

        SessionUser otherTeacher("t002", Role::Teacher, "t002", "李老师");
        result = semesterGrades.queryForStudent(otherTeacher, "20260013", "E_T2",
                                                secondReport);
        check(!result.success && contains(result.message, "越权"),
              "教师不能查看未任教班级学生的学期成绩");
    }

    // ---------- 17. 新成绩录入与已有成绩修改 ----------
    {
        const std::string insertDir = root + "/insert";
        TextDataStore insertStore(insertDir);
        Repository insertRepo(insertStore);
        demo::seed(insertRepo.data());
        check(insertRepo.save(error), "录入测试数据保存成功");
        GradeService insertGrades(insertRepo);
        SessionUser insertTeacher("t001", Role::Teacher, "t001", "王老师");

        Result inserted = insertGrades.setScore(
            insertTeacher, "C2602", "E_T1", "20260014", "S_MATH", 90);
        check(inserted.success &&
                  insertRepo.findScore("20260014", "E_T1", "S_MATH") != 0 &&
                  insertRepo.findScore("20260014", "E_T1", "S_MATH")->isNormal() &&
                  insertRepo.findScore("20260014", "E_T1", "S_MATH")->getScore() ==
                      90,
              "未录入学生可以直接录入新成绩");

        Result updated = insertGrades.setScore(
            insertTeacher, "C2602", "E_T1", "20260013", "S_MATH", 61);
        check(updated.success &&
                  insertRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() ==
                      61,
              "已有成绩可以直接修改");
    }

    // ---------- 18. 按课程批量导入 ----------
    {
        const std::string importDir = root + "/course-import";
        TextDataStore importStore(importDir);
        Repository importRepo(importStore);
        demo::seed(importRepo.data());
        check(importRepo.save(error), "按课程导入测试数据保存成功");
        GradeService importGrades(importRepo);
        ImportService courseImporter(importRepo, importGrades);
        SessionUser importTeacher("t001", Role::Teacher, "t001", "王老师");
        SessionUser importTeacher2("t002", Role::Teacher, "t002", "李老师");

        const std::string importFile = root + "/course-import.txt";
        fileio::writeFile(importFile,
                          "\xEF\xBB\xBF"
                          "学号\t分数\t状态\n"
                          "20260013\t61\tnormal\n"
                          "20260014\t90\tnormal\n"
                          "20260012\t缺考\tabsent\n",
                          error);
        std::vector<CourseImportRow> previewRows;
        Result preview = courseImporter.previewCourseScores(
            importTeacher, "C2602", "S_MATH", importFile, previewRows);
        check(preview.success && previewRows.size() == 3 &&
                  previewRows[0].studentId == "20260013" &&
                  previewRows[0].hasCurrent &&
                  previewRows[0].currentScore == 59 &&
                  previewRows[1].studentId == "20260014" &&
                  !previewRows[1].hasCurrent &&
                  previewRows[2].studentId == "20260012" &&
                  previewRows[2].currentScore == 80,
              "按课程导入预检：显示当前成绩并区分新增/修改");

        const std::string templateFile = root + "/course-import-template.txt";
        Result templateResult = courseImporter.writeCourseImportTemplate(
            importTeacher, "C2602", "S_MATH", templateFile);
        std::string templateText = readText(templateFile);
        check(templateResult.success &&
                  contains(templateText, "20260013 学生辛：") &&
                  contains(templateText, "当前成绩参考") &&
                  contains(templateText, "学生壬") &&
                  contains(templateText, "未录入") &&
                  contains(templateText, "示例：20260001 学生甲：81"),
              "按课程导入模板带姓名和冒号，当前成绩放在注释中参考");

        const std::string placeholderFile = root + "/course-import-placeholder.txt";
        fileio::writeFile(placeholderFile,
                          "20260013 学生辛：\n"
                          "20260014 学生壬：88\n",
                          error);
        std::vector<CourseImportRow> placeholderRows;
        Result placeholderPreview = courseImporter.previewCourseScores(
            importTeacher, "C2602", "S_MATH", placeholderFile, placeholderRows);
        check(placeholderPreview.success && placeholderRows.size() == 1 &&
                  placeholderRows[0].studentId == "20260014" &&
                  placeholderRows[0].studentName == "学生壬" &&
                  placeholderRows[0].score == 88,
              "冒号后填写的成绩生效，未填写的行自动跳过");

        const std::string misplacedFile = root + "/course-import-misplaced.txt";
        fileio::writeFile(misplacedFile,
                          "学号\t姓名\t分数\t状态\n"
                          "20260013\t学生辛\t【请在此填分数】\t71\n",
                          error);
        std::vector<CourseImportRow> misplacedRows;
        Result misplacedPreview = courseImporter.previewCourseScores(
            importTeacher, "C2602", "S_MATH", misplacedFile, misplacedRows);
        check(!misplacedPreview.success &&
                  contains(misplacedPreview.message, "状态列不能填分数"),
              "分数误填到状态列时给出明确提示");

        const std::string unfilledFile = root + "/course-import-unfilled.txt";
        fileio::writeFile(unfilledFile,
                          "20260013 学生辛：\n",
                          error);
        std::vector<CourseImportRow> unfilledRows;
        Result unfilledPreview = courseImporter.previewCourseScores(
            importTeacher, "C2602", "S_MATH", unfilledFile, unfilledRows);
        check(!unfilledPreview.success &&
                  contains(unfilledPreview.message, "Ctrl+S"),
              "所有行仍未填写时提示保存后再导入");

        const std::string reorderFile = root + "/course-import-reordered.txt";
        fileio::writeFile(reorderFile,
                          "姓名\t分数\t状态\t学号\n"
                          "学生壬\t91\t正常\t20260014\n",
                          error);
        std::vector<CourseImportRow> reorderRows;
        Result reorderPreview = courseImporter.previewCourseScores(
            importTeacher, "C2602", "S_MATH", reorderFile, reorderRows);
        check(reorderPreview.success && reorderRows.size() == 1 &&
                  reorderRows[0].studentId == "20260014" &&
                  reorderRows[0].studentName == "学生壬" &&
                  reorderRows[0].score == 91,
              "有表头时按列名识别，列顺序可以调整");

        int importCount = 0;
        std::string importReport;
        Result courseImport = courseImporter.importCourseScores(
            importTeacher, "C2602", "S_MATH", importFile, importCount,
            importReport);
        check(courseImport.success && importCount == 3 &&
                  contains(importReport, "软件2602") &&
                  contains(importReport, "高等数学") &&
                  importRepo.findScore("20260013", "E_T1", "S_MATH") != 0 &&
                  importRepo.findScore("20260013", "E_T1", "S_MATH")->getScore() ==
                      61 &&
                  importRepo.findScore("20260014", "E_T1", "S_MATH")->getScore() ==
                      90 &&
                  importRepo.findScore("20260012", "E_T1", "S_MATH")->getStatus() ==
                      ScoreStatus::Absent,
              "按课程批量导入：正常成绩与缺考一次写入");

        const std::string wrongFile = root + "/course-import-wrong.txt";
        fileio::writeFile(wrongFile, "20260001\t80\n", error);
        check(!courseImporter
                   .importCourseScores(importTeacher, "C2602", "S_MATH",
                                       wrongFile, importCount, importReport)
                   .success,
              "按课程导入拒绝其他班级学生");
        check(!courseImporter
                   .importCourseScores(importTeacher2, "C2602", "S_MATH",
                                       importFile, importCount, importReport)
                   .success,
              "教师不能按课程导入未任教班级");
    }

    std::cout << "\n========================================\n";
    std::cout << "验收检查：" << gChecks << " 项，失败 " << gFailures << " 项\n";
    std::cout << "========================================\n";
    return gFailures == 0 ? 0 : 1;
}
