// ============================================================
//  StudentSession.h
//  说明：（一）1/2/4/5 +（一）3 学生菜单。会话只绑定登录账号的学号，
//        服务层再次校验“只能查本人”，界面层无法通过改参数查别人。
// ============================================================

#ifndef GRADEHUB_VIEW_STUDENTSESSION_H
#define GRADEHUB_VIEW_STUDENTSESSION_H

#include "UserSession.h"

namespace gradehub
{

class StudentSession : public UserSession
{
public:
    StudentSession(const SessionUser &user, Repository &repo,
                   GradeService &grades, RankingService &rankings,
                   StatisticsService &stats, TrendService &trends,
                   ReportService &reports, AuthService &auth,
                   StudentService &students, AcademicService &academics,
                   ExportService &exports, LoginHistoryService &loginHistory)
        : UserSession(user, repo, grades, rankings, stats, trends, reports,
                      auth, students, academics, exports, loginHistory) {}

protected:
    virtual std::string roleTitle() const;
    virtual void printMenu() const;
    virtual bool handle(int choice);

private:
    bool handleProfile() const;
    bool handleAcademic() const;
    bool handleExport() const;
    bool handleLoginHistory() const;
    bool handlePasswordChange() const;
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_STUDENTSESSION_H
