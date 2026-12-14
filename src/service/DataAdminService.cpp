// ============================================================
//  DataAdminService.cpp
// ============================================================

#include "DataAdminService.h"

#include <sstream>

#include "../core/TextUtil.h"

namespace gradehub
{

void DataAdminService::logEvent(const SessionUser &actor,
                                const std::string &action,
                                const std::string &target,
                                const std::string &result,
                                const std::string &detail) const
{
    if (logger_ == 0)
        return;
    logger_->record(actor.username, roleToToken(actor.role), action, target,
                    result, detail);
}

Result DataAdminService::requireAdmin(const SessionUser &actor,
                                      const std::string &action) const
{
    if (actor.isAdmin())
        return Result::ok();
    logEvent(actor, action, "-", "失败", "越权：非管理员");
    return Result::fail("越权：仅超级管理员可以管理全量数据");
}

bool DataAdminService::saveOrRollback(const RepositoryData &snapshot,
                                      std::string &error)
{
    if (repo_.save(error))
        return true;
    repo_.data() = snapshot;
    return false;
}

ClassGroup *DataAdminService::findClassMutable(const std::string &id)
{
    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
        if (repo_.data().classes[i].getId() == id)
            return &repo_.data().classes[i];
    return 0;
}

Student *DataAdminService::findStudentMutable(const std::string &id)
{
    for (size_t i = 0; i < repo_.data().students.size(); ++i)
        if (repo_.data().students[i].getId() == id)
            return &repo_.data().students[i];
    return 0;
}

Subject *DataAdminService::findSubjectMutable(const std::string &id)
{
    for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
        if (repo_.data().subjects[i].getId() == id)
            return &repo_.data().subjects[i];
    return 0;
}

Exam *DataAdminService::findExamMutable(const std::string &id)
{
    for (size_t i = 0; i < repo_.data().exams.size(); ++i)
        if (repo_.data().exams[i].getId() == id)
            return &repo_.data().exams[i];
    return 0;
}

bool DataAdminService::accountBindsStudent(const std::string &studentId,
                                           std::string &reason) const
{
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        const Account &a = repo_.data().accounts[i];
        if (a.getRole() == Role::Student && a.getLinkId() == studentId)
        {
            reason = "该学生仍绑定账号 " + a.getUsername() + "，请先删除或禁用账号";
            return true;
        }
    }
    return false;
}

bool DataAdminService::teacherUsesClass(const std::string &classId,
                                        std::string &reason) const
{
    for (size_t i = 0; i < repo_.data().teachers.size(); ++i)
    {
        const Teacher &t = repo_.data().teachers[i];
        if (t.teaches(classId))
        {
            reason = "教师 " + t.getId() + " 仍在任教该班级";
            return true;
        }
    }
    return false;
}

// ---------------- 班级 ----------------

Result DataAdminService::addClass(const SessionUser &actor,
                                  const ClassGroup &item)
{
    Result guard = requireAdmin(actor, "新增班级");
    if (!guard.success)
        return guard;
    if (item.getId().empty())
        return Result::fail("班级编号不能为空");
    if (repo_.findClass(item.getId()) != 0)
        return Result::fail("班级编号已存在：" + item.getId());

    RepositoryData snapshot = repo_.data();
    repo_.data().classes.push_back(item);
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "新增班级", item.getId(), "成功", item.getName());
    return Result::ok("已新增班级：" + item.getName());
}

Result DataAdminService::updateClass(const SessionUser &actor,
                                     const ClassGroup &item)
{
    Result guard = requireAdmin(actor, "修改班级");
    if (!guard.success)
        return guard;
    ClassGroup *target = findClassMutable(item.getId());
    if (target == 0)
        return Result::fail("班级不存在：" + item.getId());

    RepositoryData snapshot = repo_.data();
    *target = item;
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "修改班级", item.getId(), "成功", item.getName());
    return Result::ok("已修改班级：" + item.getName());
}

Result DataAdminService::removeClass(const SessionUser &actor,
                                     const std::string &id)
{
    Result guard = requireAdmin(actor, "删除班级");
    if (!guard.success)
        return guard;

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
    {
        if (repo_.data().classes[i].getId() == id)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("班级不存在：" + id);

    for (size_t i = 0; i < repo_.data().students.size(); ++i)
    {
        if (repo_.data().students[i].getClassId() == id)
        {
            logEvent(actor, "删除班级", id, "失败", "班级仍有学生");
            return Result::fail("拒绝删除：班级仍有学生 " +
                                repo_.data().students[i].getId());
        }
    }
    std::string reason;
    if (teacherUsesClass(id, reason))
    {
        logEvent(actor, "删除班级", id, "失败", reason);
        return Result::fail("拒绝删除：" + reason);
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().classes.erase(repo_.data().classes.begin() +
                               static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "删除班级", id, "成功", "");
    return Result::ok("已删除班级：" + id);
}

// ---------------- 学生 ----------------

Result DataAdminService::addStudent(const SessionUser &actor,
                                    const Student &item)
{
    Result guard = requireAdmin(actor, "新增学生");
    if (!guard.success)
        return guard;
    if (item.getId().empty())
        return Result::fail("学号不能为空");
    if (repo_.findStudent(item.getId()) != 0)
        return Result::fail("学号已存在：" + item.getId());
    if (repo_.findClass(item.getClassId()) == 0)
        return Result::fail("班级不存在：" + item.getClassId());

    RepositoryData snapshot = repo_.data();
    repo_.data().students.push_back(item);
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "新增学生", item.getId(), "成功", item.getName());
    return Result::ok("已新增学生：" + item.getName());
}

Result DataAdminService::updateStudent(const SessionUser &actor,
                                       const Student &item)
{
    Result guard = requireAdmin(actor, "修改学生");
    if (!guard.success)
        return guard;
    Student *target = findStudentMutable(item.getId());
    if (target == 0)
        return Result::fail("学生不存在：" + item.getId());
    if (repo_.findClass(item.getClassId()) == 0)
        return Result::fail("班级不存在：" + item.getClassId());

    // 换班时成绩仍在原班级的考试记录里，但统计按“当前班级 + 成绩表”计算，
    // 因此只提示，不阻断；跨班成绩的既有口径由 GradeService 的归属校验保证。
    RepositoryData snapshot = repo_.data();
    *target = item;
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "修改学生", item.getId(), "成功", item.getName());
    return Result::ok("已修改学生：" + item.getName());
}

Result DataAdminService::removeStudent(const SessionUser &actor,
                                       const std::string &id)
{
    Result guard = requireAdmin(actor, "删除学生");
    if (!guard.success)
        return guard;

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().students.size(); ++i)
    {
        if (repo_.data().students[i].getId() == id)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("学生不存在：" + id);

    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        if (repo_.data().scores[i].getStudentId() == id)
        {
            logEvent(actor, "删除学生", id, "失败", "该学生仍有成绩记录");
            return Result::fail("拒绝删除：该学生仍有成绩记录，请先清理成绩");
        }
    }
    std::string reason;
    if (accountBindsStudent(id, reason))
    {
        logEvent(actor, "删除学生", id, "失败", reason);
        return Result::fail("拒绝删除：" + reason);
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().students.erase(repo_.data().students.begin() +
                                static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "删除学生", id, "成功", "");
    return Result::ok("已删除学生：" + id);
}

// ---------------- 科目 ----------------

Result DataAdminService::addSubject(const SessionUser &actor,
                                    const Subject &item)
{
    Result guard = requireAdmin(actor, "新增科目");
    if (!guard.success)
        return guard;
    if (item.getId().empty())
        return Result::fail("科目编号不能为空");
    if (repo_.findSubject(item.getId()) != 0)
        return Result::fail("科目编号已存在：" + item.getId());
    if (item.getFullMark() <= 0 || item.getPassMark() < 0 ||
        item.getPassMark() > item.getFullMark())
        return Result::fail("满分或及格线非法");

    RepositoryData snapshot = repo_.data();
    repo_.data().subjects.push_back(item);
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "新增科目", item.getId(), "成功", item.getName());
    return Result::ok("已新增科目：" + item.getName());
}

Result DataAdminService::updateSubject(const SessionUser &actor,
                                       const Subject &item)
{
    Result guard = requireAdmin(actor, "修改科目");
    if (!guard.success)
        return guard;
    Subject *target = findSubjectMutable(item.getId());
    if (target == 0)
        return Result::fail("科目不存在：" + item.getId());
    if (item.getFullMark() <= 0 || item.getPassMark() < 0 ||
        item.getPassMark() > item.getFullMark())
        return Result::fail("满分或及格线非法");

    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        if (repo_.data().scores[i].getSubjectId() == item.getId() &&
            repo_.data().scores[i].isNormal() &&
            repo_.data().scores[i].getScore() > item.getFullMark())
        {
            return Result::fail("有已录入成绩高于新的满分，修改会使数据越界");
        }
    }

    RepositoryData snapshot = repo_.data();
    *target = item;
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "修改科目", item.getId(), "成功", item.getName());
    return Result::ok("已修改科目：" + item.getName());
}

Result DataAdminService::removeSubject(const SessionUser &actor,
                                       const std::string &id)
{
    Result guard = requireAdmin(actor, "删除科目");
    if (!guard.success)
        return guard;

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().subjects.size(); ++i)
    {
        if (repo_.data().subjects[i].getId() == id)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("科目不存在：" + id);

    for (size_t i = 0; i < repo_.data().exams.size(); ++i)
    {
        if (repo_.data().exams[i].includesSubject(id))
        {
            logEvent(actor, "删除科目", id, "失败", "考试仍包含该科目");
            return Result::fail("拒绝删除：考试 " +
                                repo_.data().exams[i].getId() + " 仍包含该科目");
        }
    }
    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        if (repo_.data().scores[i].getSubjectId() == id)
        {
            logEvent(actor, "删除科目", id, "失败", "仍有成绩记录");
            return Result::fail("拒绝删除：该科目仍有成绩记录");
        }
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().subjects.erase(repo_.data().subjects.begin() +
                                static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "删除科目", id, "成功", "");
    return Result::ok("已删除科目：" + id);
}

// ---------------- 考试 ----------------

Result DataAdminService::addExam(const SessionUser &actor, const Exam &item)
{
    Result guard = requireAdmin(actor, "新增考试");
    if (!guard.success)
        return guard;
    if (item.getId().empty())
        return Result::fail("考试编号不能为空");
    if (repo_.findExam(item.getId()) != 0)
        return Result::fail("考试编号已存在：" + item.getId());
    if (item.getSubjectIds().empty())
        return Result::fail("考试至少要包含一科");
    for (size_t i = 0; i < item.getSubjectIds().size(); ++i)
    {
        if (repo_.findSubject(item.getSubjectIds()[i]) == 0)
            return Result::fail("科目不存在：" + item.getSubjectIds()[i]);
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().exams.push_back(item);
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "新增考试", item.getId(), "成功", item.getName());
    return Result::ok("已新增考试：" + item.getName());
}

Result DataAdminService::updateExam(const SessionUser &actor, const Exam &item)
{
    Result guard = requireAdmin(actor, "修改考试");
    if (!guard.success)
        return guard;
    Exam *target = findExamMutable(item.getId());
    if (target == 0)
        return Result::fail("考试不存在：" + item.getId());
    if (item.getSubjectIds().empty())
        return Result::fail("考试至少要包含一科");
    for (size_t i = 0; i < item.getSubjectIds().size(); ++i)
    {
        if (repo_.findSubject(item.getSubjectIds()[i]) == 0)
            return Result::fail("科目不存在：" + item.getSubjectIds()[i]);
    }
    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        const ScoreRecord &r = repo_.data().scores[i];
        if (r.getExamId() == item.getId() && !item.includesSubject(r.getSubjectId()))
        {
            return Result::fail("该考试已有科目 " + r.getSubjectId() +
                                " 的成绩，不能从考试中移除该科");
        }
    }

    RepositoryData snapshot = repo_.data();
    *target = item;
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "修改考试", item.getId(), "成功", item.getName());
    return Result::ok("已修改考试：" + item.getName());
}

Result DataAdminService::removeExam(const SessionUser &actor,
                                    const std::string &id)
{
    Result guard = requireAdmin(actor, "删除考试");
    if (!guard.success)
        return guard;

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().exams.size(); ++i)
    {
        if (repo_.data().exams[i].getId() == id)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("考试不存在：" + id);

    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        if (repo_.data().scores[i].getExamId() == id)
        {
            logEvent(actor, "删除考试", id, "失败", "仍有成绩记录");
            return Result::fail("拒绝删除：该考试仍有成绩记录");
        }
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().exams.erase(repo_.data().exams.begin() +
                             static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "删除考试", id, "成功", "");
    return Result::ok("已删除考试：" + id);
}

} // namespace gradehub
