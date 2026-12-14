// ============================================================
//  UserSession.h
//  说明：登录会话基类。菜单由虚函数分发，学生/教师各自实现
//        showMenu/handle，对应实验三 User/StudentUser/TeacherUser 的
//        多态菜单结构，但权限落到真实学号与任教班级。
// ============================================================

#ifndef GRADEHUB_VIEW_USERSESSION_H
#define GRADEHUB_VIEW_USERSESSION_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../service/AccountService.h"
#include "../service/GradeService.h"
#include "../service/LogService.h"
#include "../service/AcademicService.h"
#include "../service/AuthService.h"
#include "../service/ExportService.h"
#include "../service/LoginHistoryService.h"
#include "../service/RankingService.h"
#include "../service/ReportService.h"
#include "../service/SessionUser.h"
#include "../service/StatisticsService.h"
#include "../service/StudentService.h"
#include "../service/TrendService.h"

namespace gradehub
{

class UserSession
{
public:
    UserSession(const SessionUser &user, Repository &repo, GradeService &grades,
                RankingService &rankings, StatisticsService &stats,
                TrendService &trends, ReportService &reports,
                AuthService &auth, StudentService &students,
                AcademicService &academics, ExportService &exports,
                LoginHistoryService &loginHistory,
                AccountService &accounts, LogService &logs)
        : user_(user), repo_(repo), grades_(grades), rankings_(rankings),
          stats_(stats), trends_(trends), reports_(reports), auth_(auth),
          students_(students), academics_(academics), exports_(exports),
          loginHistory_(loginHistory), accounts_(accounts), logs_(logs) {}

    virtual ~UserSession() {}

    void run();

protected:
    virtual std::string roleTitle() const = 0;
    virtual void printMenu() const = 0;
    virtual bool handle(int choice) = 0;

    void printSessionHeader() const;
    bool chooseClass(std::string &classId) const;
    bool chooseExam(std::string &examId) const;
    bool chooseSubject(const std::string &examId, std::string &subjectId) const;
    bool chooseAnySubject(std::string &subjectId) const;
    bool chooseExamForSubject(const std::string &subjectId,
                              const std::string &prompt,
                              std::string &examId) const;
    bool chooseStudent(const std::string &classId,
                       std::string &studentId) const;
    void printRoster(const std::string &classId, const std::string &examId,
                     const std::string &subjectId) const;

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
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_USERSESSION_H
