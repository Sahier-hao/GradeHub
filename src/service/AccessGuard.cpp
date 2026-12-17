// ============================================================
//  AccessGuard.cpp
// ============================================================

#include "AccessGuard.h"

namespace gradehub
{
namespace access
{

Result requireTeacherOrAdminForClass(const Repository &repo,
                                     const SessionUser &user,
                                     const std::string &classId,
                                     const std::string &deniedMessage)
{
    if (repo.findClass(classId) == 0)
        return Result::fail("班级不存在: " + classId);
    if (user.isAdmin())
        return Result::ok();
    if (!user.isTeacher())
        return Result::fail(deniedMessage);

    const Teacher *teacher = repo.findTeacher(user.linkId);
    if (teacher == 0)
        return Result::fail("教师信息不存在: " + user.linkId);
    if (!teacher->teaches(classId))
        return Result::fail("越权：您不任教该班级");
    return Result::ok();
}

Result requireClassViewScope(const Repository &repo, const SessionUser &user,
                             const std::string &classId,
                             const std::string &studentDeniedMessage)
{
    if (repo.findClass(classId) == 0)
        return Result::fail("班级不存在: " + classId);
    if (user.isAdmin())
        return Result::ok();
    if (user.isStudent())
    {
        const Student *student = repo.findStudent(user.linkId);
        if (student == 0)
            return Result::fail("学生信息不存在: " + user.linkId);
        if (student->getClassId() != classId)
            return Result::fail(studentDeniedMessage);
        return Result::ok();
    }
    return requireTeacherOrAdminForClass(repo, user, classId);
}

Result requireSelfStudent(const SessionUser &user, const std::string &studentId,
                          const std::string &deniedMessage)
{
    if (!user.isStudent() || user.linkId != studentId)
        return Result::fail(deniedMessage);
    return Result::ok();
}

} // namespace access
} // namespace gradehub
