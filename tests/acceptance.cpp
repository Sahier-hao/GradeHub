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
#include "../src/service/AcademicService.h"
#include "../src/service/AuthService.h"
#include "../src/service/ExportService.h"
#include "../src/service/GradeService.h"
#include "../src/service/LoginHistoryService.h"
#include "../src/service/RankingService.h"
#include "../src/service/ReportService.h"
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
    check(reloaded.findScore("20260013", "E_MID", "S_MATH") != 0 &&
              reloaded.findScore("20260013", "E_MID", "S_MATH")->getScore() == 59,
          "学生辛期中数学初始为 59");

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
    Result academicResult = academics.assessStudent(student, "E_MID", academic);
    check(academicResult.success && academic.complete,
          "学生个人学业数据生成成功");
    checkNear(academic.gpa, 1.0 / 3.0, 1e-9,
              "个人绩点按三科 4.0 制分段平均");
    check(academic.totalRank == 3 && academic.averageRank == 3 &&
              academic.participantCount == 3,
          "个人总分/平均分排名为 3 / 3 人");
    check(academic.subjects.size() == 3 && academic.subjects[0].rank == 3,
          "个人单科排名与班级排名一致");

    RankingResult studentRanking;
    check(rankings.build(student, "C2602", "E_MID", RankMetric::Subject,
                         "S_MATH", SortOrder::Descending, studentRanking)
              .success,
          "学生可查看本班单科排名");
    SessionUser firstClassStudent("s20260001", Role::Student, "20260001",
                                  "学生甲");
    check(!rankings.build(firstClassStudent, "C2602", "E_MID",
                          RankMetric::Subject, "S_MATH",
                          SortOrder::Descending, studentRanking)
               .success,
          "学生不能查看其他班排名");

    AssessmentBoard assessment;
    Result assessed =
        academics.assessClass(teacher, "C2601", "E_MID", assessment);
    check(assessed.success && assessment.rows.size() == 5,
          "教师可生成完整班级学业评定");
    const AssessmentRow *firstScholar = 0;
    const AssessmentRow *warningRow = 0;
    for (size_t i = 0; i < assessment.rows.size(); ++i)
    {
        if (assessment.rows[i].studentId == "20260003")
            firstScholar = &assessment.rows[i];
        if (assessment.rows[i].studentId == "20260004")
            warningRow = &assessment.rows[i];
    }
    check(firstScholar != 0 &&
              firstScholar->scholarship == ScholarshipLevel::First,
          "绩点高、无挂科、排名第一进入一等奖学金建议");
    check(warningRow != 0 && warningRow->failedCount == 2 &&
              warningRow->warning == WarningLevel::Red,
          "绩点过低且挂科触发红色预警");
    Result deniedAssessment =
        academics.assessClass(student, "C2602", "E_MID", assessment);
    check(!deniedAssessment.success && contains(deniedAssessment.message, "越权"),
          "学生不能生成班级评定");

    assessed = academics.assessClass(teacher, "C2602", "E_MID", assessment);
    check(assessed.success && assessment.rows.size() == 3 &&
              assessment.excluded.size() == 1 &&
              contains(assessment.excluded[0], "学生壬"),
          "缺考/未录入学生不参与学业评定并单列");

    std::string personalExport;
    Result exported = exports.exportStudentReport(student, "S_MATH",
                                                 personalExport);
    check(exported.success && !personalExport.empty(),
          "学生个人单科成绩报表导出成功");
    std::string personalText = readText(personalExport);
    check(hasUtf8Bom(personalText) && contains(personalText, "数学") &&
              contains(personalText, "59") &&
              contains(personalText, "66"),
          "个人成绩导出使用 UTF-8 BOM 且包含筛选科目与两次考试");
    std::string allPersonalExport;
    check(exports.exportStudentReport(student, "", allPersonalExport).success &&
              contains(readText(allPersonalExport), "全部成绩") &&
              contains(readText(allPersonalExport), "程序设计基础"),
          "学生可导出全部成绩报表");

    std::string rosterExport;
    check(exports.exportClassStudents(teacher, "C2601", rosterExport).success &&
              contains(readText(rosterExport), "学生甲"),
          "教师可批量导出班级学生信息");
    std::string gradeExport;
    check(exports.exportClassGrades(teacher, "C2602", "E_MID", gradeExport)
              .success &&
              contains(readText(gradeExport), "数学"),
          "教师可导出班级全科成绩单");
    std::string rankingExport;
    check(exports.exportClassRankings(teacher, "C2602", "E_MID", rankingExport)
              .success &&
              contains(readText(rankingExport), "排名"),
          "教师可导出班级排名表");
    std::string statisticsExport;
    check(exports.exportClassStatistics(teacher, "C2602", "E_MID",
                                        statisticsExport)
              .success &&
              contains(readText(statisticsExport), "及格率"),
          "教师可导出班级统计报表");
    check(!exports.exportClassStudents(teacher2, "C2602", rosterExport).success,
          "非任教班级教师不能导出班级数据");

    SubjectStatistics stats;
    Result result = statistics.compute(teacher, "C2602", "E_MID", "S_MATH",
                                       stats);
    check(result.success, "软件2602 期中数学统计成功");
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
    result = rankings.build(teacher, "C2602", "E_MID", RankMetric::Subject,
                            "S_MATH", SortOrder::Descending, ranking);
    check(result.success, "单科排名生成成功");
    check(ranking.rows.size() == 3, "单科排名 3 人");
    check(ranking.rows[0].rank == 1 && ranking.rows[1].rank == 1 &&
              ranking.rows[2].rank == 3,
          "单科排名同分规则 1、1、3");
    check(ranking.excluded.size() == 1 &&
              contains(ranking.excluded[0], "学生壬"),
          "单科排名排除未录入学生学生壬");

    result = rankings.build(teacher, "C2602", "E_MID", RankMetric::Subject,
                            "S_MATH", SortOrder::Ascending, ranking);
    check(result.success && ranking.rows.size() == 3,
          "升序排名生成成功");
    check(ranking.rows[0].studentId == "20260013" && ranking.rows[0].rank == 3,
          "升序：59 分排在前面但名次仍为 3");
    check(ranking.rows[2].rank == 1, "升序：80 分排在后面但名次仍为 1");

    result = rankings.build(teacher, "C2601", "E_FINAL", RankMetric::Total, "",
                            SortOrder::Descending, ranking);
    check(result.success, "总分排名生成成功");
    check(ranking.rows.size() == 4, "总分排名排除缺考学生（4 人）");
    check(ranking.excluded.size() == 1 &&
              contains(ranking.excluded[0], "学生丁"),
          "总分排名将缺考学生单列");

    StudentExamReport report;
    result = grades.queryForStudent(student, "20260013", "E_MID", report);
    check(result.success, "学生查询本人成绩成功");
    check(report.normalCount == 3 && report.absentCount == 0 &&
              report.missingCount == 0,
          "学生查询：三科均正常");
    check(report.total == 178, "学生查询：总分 178");
    checkNear(report.average, 178.0 / 3.0, 1e-9,
              "学生查询：平均分 59.33");
    check(report.complete, "学生查询：记录完整");

    result = grades.queryForStudent(student, "20260011", "E_MID", report);
    check(!result.success && contains(result.message, "越权"),
          "学生查询他人成绩被拦截");

    result = grades.queryForStudent(missingStudent, "20260014", "E_MID", report);
    check(result.success && report.missingCount == 1,
          "学生壬查询：数学未录入被标记");
    check(report.subjects.size() == 3 && !report.subjects[0].hasRecord,
          "学生壬查询：数学显示未录入");
    check(report.total == 180 && report.normalCount == 2,
          "学生壬查询：总分只统计已录入的 180");

    result = grades.setScore(teacher2, "C2602", "E_MID", "20260013", "S_MATH",
                             60);
    check(!result.success && contains(result.message, "越权"),
          "非任教班级教师改分被拦截");
    check(repo.findScore("20260013", "E_MID", "S_MATH")->getScore() == 59,
          "越权失败后原成绩仍为 59");

    result = grades.setScore(teacher, "C2602", "E_MID", "20260001", "S_MATH",
                             60);
    check(!result.success && contains(result.message, "归属"),
          "跨班学生记录归属校验生效");

    result = grades.setScore(teacher, "C2602", "E_MID", "20260013", "S_MATH",
                             101);
    check(!result.success, "成绩 101 被拒绝");
    result = grades.setScore(teacher, "C2602", "E_MID", "20260013", "S_MATH",
                             -1);
    check(!result.success, "成绩 -1 被拒绝");
    check(repo.findScore("20260013", "E_MID", "S_MATH")->getScore() == 59,
          "非法输入后原成绩仍为 59");

    // ---------- 3. 缺考标记与取消 ----------
    result = grades.setAbsent(teacher, "C2602", "E_MID", "20260014", "S_MATH",
                              true);
    check(result.success, "未录入记录可标记缺考");
    result = statistics.compute(teacher, "C2602", "E_MID", "S_MATH", stats);
    check(result.success && stats.absentCount == 1 && stats.missingCount == 0,
          "标记缺考后：缺考 1、未录入 0");
    check(stats.participantCount == 3 && stats.classStudentCount == 4,
          "缺考仍不计入统计分母");

    result = grades.setAbsent(teacher, "C2602", "E_MID", "20260014", "S_MATH",
                              false);
    check(result.success, "取消缺考成功");
    result = statistics.compute(teacher, "C2602", "E_MID", "S_MATH", stats);
    check(result.success && stats.absentCount == 0 && stats.missingCount == 1,
          "取消缺考后回到未录入");

    // ---------- 4. 初始 HTML 报表 ----------
    std::string reportPath;
    result = reports.generateDistribution(teacher, "C2602", "E_MID", "S_MATH",
                                          reportPath);
    check(result.success, "初始分布报表生成成功");
    std::string html = readText(reportPath);
    check(contains(html, "<svg") && contains(html, "成绩分布饼图") &&
              contains(html, "分数段柱状图"),
          "报表包含内嵌 SVG 饼图与柱状图");
    check(contains(html, "软件2602") && contains(html, "数学") &&
              contains(html, "期中考试"),
          "报表标明班级、科目、考试");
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
    result = flakyGrades.setScore(teacher, "C2602", "E_MID", "20260013",
                                  "S_MATH", 61);
    check(!result.success && contains(result.message, "保存失败"),
          "模拟保存失败被识别");
    check(flakyRepo.findScore("20260013", "E_MID", "S_MATH")->getScore() == 59,
          "保存失败后内存保留原成绩 59");

    TextDataStore diskStore(dataDir);
    Repository diskRepo(diskStore);
    check(diskRepo.load(error), "回滚后磁盘数据可加载");
    check(diskRepo.findScore("20260013", "E_MID", "S_MATH")->getScore() == 59,
          "保存失败后磁盘保留原成绩 59");

    flakyStore.failNextSave();
    result = flakyGrades.setScore(teacher, "C2602", "E_MID", "20260014",
                                  "S_MATH", 70);
    check(!result.success, "新增记录保存失败被识别");
    check(flakyRepo.findScore("20260014", "E_MID", "S_MATH") == 0,
          "新增记录保存失败后不残留");

    // ---------- 6. 正式修正 59 → 60 ----------
    result = grades.setScore(teacher, "C2602", "E_MID", "20260013", "S_MATH",
                             60);
    check(result.success, "教师将学生辛数学修正为 60");
    check(repo.findScore("20260013", "E_MID", "S_MATH")->getScore() == 60,
          "内存记录已更新为 60");

    result = grades.queryForStudent(student, "20260013", "E_MID", report);
    check(result.success && report.total == 179,
          "学生再次查询看到新总分 179");
    checkNear(report.average, 179.0 / 3.0, 1e-9,
              "学生再次查询看到新平均分 59.67");
    check(report.subjects[0].score == 60, "学生查询数学显示 60");

    result = statistics.compute(teacher, "C2602", "E_MID", "S_MATH", stats);
    check(result.success, "修正后重新统计成功");
    checkNear(stats.average, 220.0 / 3.0, 1e-9,
              "修正后平均分 73.33");
    check(stats.passCount == 3 && stats.failCount == 0,
          "修正后及格 3 人、不及格 0 人");
    checkNear(stats.passRate, 100.0, 1e-9, "修正后及格率 100%");
    check(stats.distribution[0] == 0 && stats.distribution[1] == 1 &&
              stats.distribution[3] == 2,
          "修正后分布：0-59=0、60-69=1、80-89=2");

    result = rankings.build(teacher, "C2602", "E_MID", RankMetric::Subject,
                            "S_MATH", SortOrder::Descending, ranking);
    check(result.success && ranking.rows.size() == 3 &&
              ranking.rows[2].rank == 3,
          "修正后排名仍为 1、1、3");

    std::string reportPath2;
    result = reports.generateDistribution(teacher, "C2602", "E_MID", "S_MATH",
                                          reportPath2);
    check(result.success, "修正后新报表生成成功");
    check(reportPath2 != reportPath, "修正后报表使用新的文件名");
    std::string html2 = readText(reportPath2);
    check(contains(html2, "73.33") && contains(html2, "100.0%"),
          "新报表数字随修正更新（73.33 / 100.0%）");
    check(contains(html2, "60-69") && contains(html2, "80-89"),
          "新报表格子包含 60-69 与 80-89");

    // ---------- 7. 0 分与 100 分边界 ----------
    result = grades.setScore(teacher, "C2602", "E_MID", "20260013", "S_MATH",
                             0);
    check(result.success, "0 分可正常录入");
    result = statistics.compute(teacher, "C2602", "E_MID", "S_MATH", stats);
    check(stats.participantCount == 3, "0 分计入实考人数");
    checkNear(stats.average, 160.0 / 3.0, 1e-9,
              "0 分计入平均分（53.33）");
    check(stats.failCount == 1, "0 分计入不及格人数");
    check(stats.distribution[0] == 1, "0 分落在 0-59 档");

    result = grades.setScore(teacher, "C2602", "E_MID", "20260013", "S_MATH",
                             100);
    check(result.success, "100 分可正常录入");
    result = statistics.compute(teacher, "C2602", "E_MID", "S_MATH", stats);
    check(stats.highest == 100, "100 分成为最高分");
    checkNear(stats.average, 260.0 / 3.0, 1e-9,
              "100 分计入平均分（86.67）");
    check(stats.distribution[4] == 1, "100 分落在 90-100 档");

    result = grades.setScore(teacher, "C2602", "E_MID", "20260013", "S_MATH",
                             60);
    check(result.success, "恢复为 60 分");

    // ---------- 8. 趋势、进步榜与趋势报表 ----------
    StudentTrend studentTrend;
    result = trends.studentTrend(student, "20260013", "S_MATH", studentTrend);
    check(result.success, "个人趋势生成成功");
    check(studentTrend.points.size() == 2, "个人趋势包含两次考试");
    check(studentTrend.points[0].score == 60 &&
              studentTrend.points[1].score == 66,
          "个人趋势：期中 60、期末 66");
    checkNear(studentTrend.points[0].classAverage, 220.0 / 3.0, 1e-9,
              "个人趋势：期中班级平均 73.33");
    checkNear(studentTrend.points[1].classAverage, 81.0, 1e-9,
              "个人趋势：期末班级平均 81");

    result = trends.studentTrend(otherStudent, "20260013", "S_MATH",
                                 studentTrend);
    check(!result.success && contains(result.message, "越权"),
          "学生查看他人趋势被拦截");

    ClassTrend classTrend;
    result = trends.classTrend(teacher, "C2602", "S_MATH", classTrend);
    check(result.success && classTrend.points.size() == 2,
          "班级趋势包含两次考试");
    checkNear(classTrend.points[0].classAverage, 220.0 / 3.0, 1e-9,
              "班级趋势：期中 73.33");
    checkNear(classTrend.points[1].classAverage, 81.0, 1e-9,
              "班级趋势：期末 81");

    ProgressBoard progress;
    result = trends.progressBoard(teacher, "C2602", "S_MATH", "E_MID",
                                  "E_FINAL", progress);
    check(result.success, "进步榜生成成功");
    check(progress.rows.size() == 3, "进步榜 3 人（学生壬前一次未录入）");
    check(progress.rows[0].studentId == "20260013" &&
              progress.rows[0].delta == 6 && progress.rows[0].rank == 1,
          "进步榜第一：学生辛 +6");
    check(progress.rows[1].delta == 5 && progress.rows[2].delta == 3,
          "进步榜：学生己 +5、学生庚 +3");
    check(progress.excluded.size() == 1 &&
              contains(progress.excluded[0], "学生壬"),
          "进步榜排除前一次未录入的学生壬");

    result = trends.progressBoard(teacher, "C2602", "S_MATH", "E_FINAL",
                                  "E_MID", progress);
    check(!result.success && contains(result.message, "较早"),
          "进步榜拒绝倒置的考试顺序");

    std::string trendPath;
    result = reports.generateTrend(teacher, "C2602", "S_MATH", "20260013",
                                   trendPath);
    check(result.success, "趋势报表生成成功");
    std::string trendHtml = readText(trendPath);
    check(contains(trendHtml, "<polyline") && contains(trendHtml, "进步榜"),
          "趋势报表包含折线与进步榜");
    check(contains(trendHtml, "学生辛") && contains(trendHtml, "+6"),
          "趋势报表包含学生辛与 +6");
    check(contains(trendHtml, "期中") && contains(trendHtml, "期末"),
          "趋势报表标明两次考试");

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
    result = reports.generateTrend(teacher, "C2601", "S_MATH", "20260013",
                                   crossPath);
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
    check(restartRepo.findScore("20260013", "E_MID", "S_MATH")->getScore() ==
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
            restartTeacher, "20260013", "S_MATH", restartStudentTrend);
        check(restartResult.success && restartStudentTrend.points.size() == 2,
              "重启后仍能读取两次考试历史");
    }

    std::cout << "\n========================================\n";
    std::cout << "验收检查：" << gChecks << " 项，失败 " << gFailures << " 项\n";
    std::cout << "========================================\n";
    return gFailures == 0 ? 0 : 1;
}
