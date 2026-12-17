// ============================================================
//  AccessGuard.h
//  说明：服务层统一的权限守卫。将“教师任教班级校验、本班查看范围校验、
//        学生本人身份校验”集中到同一处，消除各业务服务中的重复鉴权代码。
// ============================================================

#ifndef GRADEHUB_SERVICE_ACCESSGUARD_H
#define GRADEHUB_SERVICE_ACCESSGUARD_H

#include <string>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "SessionUser.h"

namespace gradehub
{
namespace access
{

// 校验班级存在，且操作者为超级管理员或任教该班级的教师。
Result requireTeacherOrAdminForClass(
    const Repository &repo, const SessionUser &user,
    const std::string &classId,
    const std::string &deniedMessage = "越权：该操作仅限教师或管理员");

// 校验班级查看范围：管理员不限、教师限任教班级、学生限本人所在班级。
Result requireClassViewScope(
    const Repository &repo, const SessionUser &user,
    const std::string &classId,
    const std::string &studentDeniedMessage = "越权：学生只能查看本班排名");

// 校验操作者为学生本人。
Result requireSelfStudent(
    const SessionUser &user, const std::string &studentId,
    const std::string &deniedMessage = "越权：学生只能查看本人数据");

} // namespace access
} // namespace gradehub

#endif // GRADEHUB_SERVICE_ACCESSGUARD_H
