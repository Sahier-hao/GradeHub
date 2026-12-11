// ============================================================
//  StudentService.cpp
//  说明：学生检索与信息维护。编辑保留原学号、班级和年级归属，
//        只修改姓名、性别和联系方式；保存失败时学生与账号显示名
//        一起回滚，避免界面与实际账号信息不一致。
// ============================================================

#include "StudentService.h"

#include "../core/TextUtil.h"

namespace gradehub
{

Result StudentService::checkClassAccess(const SessionUser &user,
                                        const std::string &classId) const
{
    if (repo_.findClass(classId) == 0)
        return Result::fail("班级不存在: " + classId);
    if (user.isAdmin())
        return Result::ok();
    if (!user.isTeacher())
        return Result::fail("越权：该操作仅限教师或管理员");

    const Teacher *teacher = repo_.findTeacher(user.linkId);
    if (teacher == 0)
        return Result::fail("教师信息不存在: " + user.linkId);
    if (!teacher->teaches(classId))
        return Result::fail("越权：您不任教该班级");
    return Result::ok();
}

Result StudentService::listStudents(
    const SessionUser &user, const std::string &classId,
    std::vector<const Student *> &out) const
{
    out.clear();
    Result access = checkClassAccess(user, classId);
    if (!access.success)
        return access;
    out = repo_.studentsOfClass(classId);
    return Result::ok();
}

Result StudentService::searchStudents(
    const SessionUser &user, const std::string &classId,
    const std::string &keyword, std::vector<const Student *> &out) const
{
    out.clear();
    std::vector<const Student *> students;
    Result listed = listStudents(user, classId, students);
    if (!listed.success)
        return listed;

    std::string needle = toLowerAscii(trimText(keyword));
    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];
        if (needle.empty() ||
            toLowerAscii(student->getId()).find(needle) != std::string::npos ||
            toLowerAscii(student->getName()).find(needle) != std::string::npos ||
            toLowerAscii(student->getGender()).find(needle) != std::string::npos ||
            toLowerAscii(student->getPhone()).find(needle) != std::string::npos)
            out.push_back(student);
    }
    return Result::ok();
}

Result StudentService::updateStudent(const SessionUser &user,
                                     const Student &updated)
{
    Result access = checkClassAccess(user, updated.getClassId());
    if (!access.success)
        return access;

    Student *student = repo_.findStudent(updated.getId());
    if (student == 0)
        return Result::fail("学生不存在: " + updated.getId());
    if (student->getClassId() != updated.getClassId())
        return Result::fail("不允许通过信息编辑迁移学生班级");

    std::string name = trimText(updated.getName());
    std::string gender = trimText(updated.getGender());
    std::string phone = trimText(updated.getPhone());
    if (name.empty())
        return Result::fail("姓名不能为空");
    if (gender != "男" && gender != "女" && gender != "其他")
        return Result::fail("性别只能填写：男、女、其他");
    if (phone.size() > 32)
        return Result::fail("联系方式不能超过 32 个字符");

    Student snapshot = *student;
    std::vector<size_t> accountIndexes;
    std::vector<Account> accountSnapshots;
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        Account &account = repo_.data().accounts[i];
        if (account.getRole() == Role::Student &&
            account.getLinkId() == updated.getId())
        {
            accountIndexes.push_back(i);
            accountSnapshots.push_back(account);
            account.setDisplayName(name);
        }
    }
    *student = Student(updated.getId(), name, gender, student->getGrade(),
                       student->getClassId(), phone);

    std::string error;
    if (!repo_.save(error))
    {
        *student = snapshot;
        for (size_t i = 0; i < accountIndexes.size(); ++i)
            repo_.data().accounts[accountIndexes[i]] = accountSnapshots[i];
        return Result::fail("保存失败，学生信息未修改：" + error);
    }
    return Result::ok("学生信息已更新：" + name + "（" + updated.getId() + "）");
}

} // namespace gradehub
