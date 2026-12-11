// ============================================================
//  SessionUser.h
//  说明：登录用户在服务层的身份快照。权限判断只认这里的 role 和 linkId，
//        不依赖界面层“当前选中了谁”，避免越权调用。
// ============================================================

#ifndef GRADEHUB_SERVICE_SESSIONUSER_H
#define GRADEHUB_SERVICE_SESSIONUSER_H

#include <string>

#include "../model/Entities.h"

namespace gradehub
{

struct SessionUser
{
    std::string username;
    Role role;
    std::string linkId; // 学生=学号，教师=教师编号
    std::string displayName;

    SessionUser() : role(Role::Student) {}

    SessionUser(const std::string &user, Role r, const std::string &link,
                const std::string &name)
        : username(user), role(r), linkId(link), displayName(name) {}

    bool isStudent() const { return role == Role::Student; }
    bool isTeacher() const { return role == Role::Teacher; }
    bool isAdmin() const { return role == Role::Admin; }
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_SESSIONUSER_H
