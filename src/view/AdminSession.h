// ============================================================
//  AdminSession.h
//  说明：（三）1 账号管理 +（三）2 权限管控的管理员菜单。账号写操作一律
//        调用 AccountService，界面层不做授权判断，避免出现第二种权限口径。
// ============================================================

#ifndef GRADEHUB_VIEW_ADMINSESSION_H
#define GRADEHUB_VIEW_ADMINSESSION_H

#include <vector>

#include "UserSession.h"

namespace gradehub
{

class AdminSession : public UserSession
{
public:
    AdminSession(const SessionUser &user, ServiceContext &ctx)
        : UserSession(user, ctx) {}

protected:
    virtual std::string roleTitle() const;
    virtual void printMenu() const;
    virtual bool handle(int choice);

private:
    bool handleList();
    bool handleCreate();
    bool handleResetPassword();
    bool handleToggleEnabled();
    bool handleDelete();
    bool handleChangeOwnPassword();
    bool handleLogs();
    bool handleLogQuery();
    bool handleLogClear();
    bool handleDataAdmin();
    bool handleCompare();
    bool handleBatch();
    bool handleScreen();
    bool handleBackups();
    bool handleClassData();
    bool handleStudentData();
    bool handleSubjectData();
    bool handleExamData();
    bool handleTeacherData();
    bool handleScoreData();
    void printLogRows(const std::vector<LogEntry> &rows) const;

    void printAccounts(const std::vector<const Account *> &rows) const;
    bool readUsername(const std::string &prompt, std::string &username) const;
    bool readKeepText(const std::string &label, const std::string &current,
                      std::string &out) const;
    bool readKeepInt(const std::string &label, int current, int &out) const;
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_ADMINSESSION_H
