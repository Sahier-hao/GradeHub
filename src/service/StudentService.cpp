// ============================================================
//  StudentService.cpp
//  说明：学生档案读取、检索与信息维护。编辑保留原学号、班级和年级归属，
//        只修改姓名、性别和联系方式；字段无变更时直接短路不重写磁盘；
//        保存失败时学生与账号显示名一起回滚，并通过 ILogger 留痕。
// ============================================================

#include "StudentService.h"

#include "../core/TextUtil.h"
#include "AccessGuard.h"

namespace gradehub
{

namespace
{

bool isValidPhoneText(const std::string &phone)
{
    for (size_t i = 0; i < phone.size(); ++i)
    {
        char c = phone[i];
        bool ok = (c >= '0' && c <= '9') || c == '+' || c == '-' ||
                  c == ' ' || c == '(' || c == ')';
        if (!ok)
            return false;
    }
    return true;
}

} // namespace

void StudentService::logEvent(const SessionUser &user,
                              const std::string &action,
                              const std::string &target,
                              const std::string &result,
                              const std::string &detail) const
{
    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), action, target,
                        result, detail);
    }
}

Result StudentService::getStudentProfile(const SessionUser &user,
                                         const std::string &studentId,
                                         StudentProfile &out) const
{
    out = StudentProfile();

    if (user.isStudent())
    {
        Result selfCheck = access::requireSelfStudent(
            user, studentId, "越权：学生只能查看本人个人信息");
        if (!selfCheck.success)
            return selfCheck;
    }

    const Student *student = repo_.findStudent(studentId);
    if (student == 0)
        return Result::fail("学生不存在: " + studentId);

    if (!user.isStudent())
    {
        Result accessResult = access::requireTeacherOrAdminForClass(
            repo_, user, student->getClassId());
        if (!accessResult.success)
            return accessResult;
    }

    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
        return Result::fail("学生所在班级不存在");

    out.student = *student;
    out.classGroup = *cls;
    return Result::ok();
}

Result StudentService::listStudents(
    const SessionUser &user, const std::string &classId,
    std::vector<const Student *> &out) const
{
    out.clear();
    Result accessResult =
        access::requireTeacherOrAdminForClass(repo_, user, classId);
    if (!accessResult.success)
        return accessResult;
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
    Result accessResult = access::requireTeacherOrAdminForClass(
        repo_, user, updated.getClassId());
    if (!accessResult.success)
    {
        logEvent(user, "编辑学生信息", updated.getId(), "失败",
                 accessResult.message);
        return accessResult;
    }

    Student *student = repo_.findStudent(updated.getId());
    if (student == 0)
        return Result::fail("学生不存在: " + updated.getId());
    if (student->getClassId() != updated.getClassId())
    {
        logEvent(user, "编辑学生信息", updated.getId(), "失败",
                 "尝试跨班迁移学生");
        return Result::fail("不允许通过信息编辑迁移学生班级");
    }

    std::string name = trimText(updated.getName());
    std::string gender = trimText(updated.getGender());
    std::string phone = trimText(updated.getPhone());
    if (name.empty())
        return Result::fail("姓名不能为空");
    if (gender != "男" && gender != "女" && gender != "其他")
        return Result::fail("性别只能填写：男、女、其他");
    if (phone.size() > 32)
        return Result::fail("联系方式不能超过 32 个字符");
    if (!isValidPhoneText(phone))
        return Result::fail("联系方式格式非法，仅允许数字、+、-、空格或括号");

    bool accountsSynced = true;
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        const Account &account = repo_.data().accounts[i];
        if (account.getRole() == Role::Student &&
            account.getLinkId() == updated.getId() &&
            account.getDisplayName() != name)
        {
            accountsSynced = false;
            break;
        }
    }

    // 无实质变更时直接短路，避免无意义重写 7 个数据文件
    if (student->getName() == name && student->getGender() == gender &&
        student->getPhone() == phone && accountsSynced)
    {
        return Result::ok("学生信息已更新（内容未变更）：" + name + "（" +
                          updated.getId() + "）");
    }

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
        logEvent(user, "编辑学生信息", updated.getId(), "失败", error);
        return Result::fail("保存失败，学生信息未修改：" + error);
    }

    logEvent(user, "编辑学生信息", updated.getId(), "成功", name);
    return Result::ok("学生信息已更新：" + name + "（" + updated.getId() + "）");
}

} // namespace gradehub
