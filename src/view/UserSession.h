// ============================================================
//  UserSession.h
//  说明：登录会话基类。通过 ServiceContext 注入组装好的服务实例，
//        菜单由虚函数分发，学生/教师/管理员共享通用改密与选择器流程。
// ============================================================

#ifndef GRADEHUB_VIEW_USERSESSION_H
#define GRADEHUB_VIEW_USERSESSION_H

#include <string>
#include <vector>

#include "../service/SessionUser.h"
#include "ServiceContext.h"

namespace gradehub
{

class UserSession
{
public:
    UserSession(const SessionUser &user, ServiceContext &ctx)
        : user_(user), repo_(ctx.repo), grades_(ctx.grades),
          rankings_(ctx.rankings), stats_(ctx.stats), trends_(ctx.trends),
          reports_(ctx.reports), auth_(ctx.auth), students_(ctx.students),
          academics_(ctx.academics), exports_(ctx.exports),
          loginHistory_(ctx.loginHistory), accounts_(ctx.accounts),
          logs_(ctx.logs), dataAdmin_(ctx.dataAdmin), compare_(ctx.compare),
          importer_(ctx.importer), batchExports_(ctx.batchExports),
          screen_(ctx.screen), backups_(ctx.backups),
          skipNextPause_(false) {}

    virtual ~UserSession() {}

    void run();

protected:
    virtual std::string roleTitle() const = 0;
    virtual void printMenu() const = 0;
    virtual bool handle(int choice) = 0;

    void printSessionHeader() const;
    bool handlePasswordChange() const;
    // 教师批量处理入口：先选班级和课程，再选择按名单录入或文件导入。
    bool handleCourseEntryChoice();
    // 管理员文件批量导入入口：先选班级和课程，再生成模板或导入文件。
    bool handleCourseImport();
    // 已选定班级和课程后的两种批量方式。
    bool runCourseBatchEntry(const std::string &classId,
                             const std::string &subjectId);
    bool runCourseImport(const std::string &classId,
                         const std::string &subjectId);
    bool chooseClass(std::string &classId);
    bool chooseExam(std::string &examId);
    bool chooseAcademicYear(std::string &academicYear);
    bool chooseAnySubject(std::string &subjectId);
    // 课程只属于一个学期：选定课程后直接确定学期。
    bool resolveExamForSubject(const std::string &subjectId,
                               std::string &examId);
    // 只列出某学期开设的课程；allowAll 为 true 时选 0 返回空课程编号（全部课程）。
    bool chooseSubjectForExam(const std::string &examId, bool allowAll,
                              std::string &subjectId);
    bool resolveStudentInput(const std::vector<const Student *> &students,
                             const std::string &input,
                             std::string &studentId,
                             std::string &error) const;
    bool chooseStudent(const std::string &classId, std::string &studentId,
                       bool showList = true);
    void printRoster(const std::string &classId, const std::string &examId,
                     const std::string &subjectId) const;
    void printAvailableFilterHints() const;
    // 多条件筛选的交互输入：班级/学期/课程/关键字/状态/分数段/排序。
    bool collectScreenFilter(ScreenFilter &filter,
                             std::vector<ScreenSortKey> &keys);
    void offerOpenHtmlReport(const std::string &path) const;

    SessionUser user_;
    Repository &repo_;
    GradeService &grades_;
    RankingService &rankings_;
    StatisticsService &stats_;
    TrendService &trends_;
    ReportService &reports_;
    AuthService &auth_;
    StudentService &students_;
    AcademicService &academics_;
    ExportService &exports_;
    LoginHistoryService &loginHistory_;
    AccountService &accounts_;
    LogService &logs_;
    DataAdminService &dataAdmin_;
    CompareService &compare_;
    ImportService &importer_;
    BatchExportService &batchExports_;
    ScreenService &screen_;
    BackupService &backups_;

    std::string lastClassId_;
    std::string lastExamId_;
    std::string lastSubjectId_;
    bool skipNextPause_;
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_USERSESSION_H
