// ============================================================
//  StudentSession.h
//  说明：（一）3 学生查成绩。会话只绑定登录账号的学号，服务层再做
//        一次“只能查本人”的越权校验，界面层无法通过改参数查别人。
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
                   ReportService &reports, AccountService &accounts,
                   LogService &logs)
        : UserSession(user, repo, grades, rankings, stats, trends, reports,
                      accounts, logs) {}

protected:
    virtual std::string roleTitle() const;
    virtual void printMenu() const;
    virtual bool handle(int choice);
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_STUDENTSESSION_H
