// ============================================================
//  TeacherSession.h
//  说明：（二）1/2/3/4/5/6 +（四）2 +（五）1/2 的教师菜单。
//        所有业务操作先选“自己任教的班级”，服务层再校验班级归属。
// ============================================================

#ifndef GRADEHUB_VIEW_TEACHERSESSION_H
#define GRADEHUB_VIEW_TEACHERSESSION_H

#include "UserSession.h"

namespace gradehub
{

class TeacherSession : public UserSession
{
public:
    TeacherSession(const SessionUser &user, ServiceContext &ctx)
        : UserSession(user, ctx) {}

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
    bool handleStudentManagement();
    bool handleExports();
    bool handleWarning();
    bool handleScholarship();
    bool handleBatchImport();
    bool handleScreen();
    bool handleCompare();

    bool chooseMetric(RankMetric &metric);
    bool chooseOrder(SortOrder &order);
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_TEACHERSESSION_H
