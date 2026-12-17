// ============================================================
//  ConsoleApp.h
//  说明：登录入口与角色分发。通过 ServiceContext 持有全部业务服务，
//        登录成功后用基类指针多态分发到学生/教师/管理员会话。
// ============================================================

#ifndef GRADEHUB_VIEW_CONSOLEAPP_H
#define GRADEHUB_VIEW_CONSOLEAPP_H

#include "ServiceContext.h"

namespace gradehub
{

class ConsoleApp
{
public:
    explicit ConsoleApp(ServiceContext &ctx) : ctx_(ctx) {}

    void run();

private:
    void loginAndRun();

    ServiceContext &ctx_;
};

} // namespace gradehub

#endif // GRADEHUB_VIEW_CONSOLEAPP_H
