// ============================================================
//  TeacherSession.h
//  说明：（二）3/4/5 +（四）2 +（五）1 的教师菜单。所有操作先选
//        “自己任教的班级”，服务层再校验班级归属，界面与服务双重拦截。
// ============================================================

#ifndef GRADEHUB_VIEW_TEACHERSESSION_H
#define GRADEHUB_VIEW_TEACHERSESSION_H

#include "UserSession.h"

namespace gradehub
{

class TeacherSession : public UserSession
{
public:
    TeacherSession(const SessionUser &user, Repository &repo,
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

private:
    bool handleScoreEntry();
    bool handleRanking();
    bool handleStatistics();
    bool handleReport();
    bool handleTrends();
    bool handleAbsence();

    bool chooseMetric(RankMetric &metric) const;
    bool chooseOrder(SortOrder &order) const;
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_TEACHERSESSION_H
