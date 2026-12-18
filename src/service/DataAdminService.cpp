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

Teacher *DataAdminService::findTeacherMutable(const std::string &id)
{
    for (size_t i = 0; i < repo_.data().teachers.size(); ++i)
        if (repo_.data().teachers[i].getId() == id)
            return &repo_.data().teachers[i];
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

bool DataAdminService::accountBindsTeacher(const std::string &teacherId,
                                           std::string &reason) const
{
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        const Account &a = repo_.data().accounts[i];
        if (a.getRole() == Role::Teacher && a.getLinkId() == teacherId)
        {
            reason = "该教师仍绑定账号 " + a.getUsername() + "，请先删除或禁用账号";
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
    if (!item.getHeadTeacherId().empty() &&
        repo_.findTeacher(item.getHeadTeacherId()) == 0)
        return Result::fail("班主任教师不存在：" + item.getHeadTeacherId());

    RepositoryData snapshot = repo_.data();
    repo_.data().classes.push_back(item);
    bool attached = false;
    if (!item.getHeadTeacherId().empty())
    {
        Teacher *head = findTeacherMutable(item.getHeadTeacherId());
        if (head != 0)
            attached = head->addClassId(item.getId());
    }
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    std::string detail = item.getName();
    if (attached)
        detail += "；已加入班主任任教班级";
    logEvent(actor, "新增班级", item.getId(), "成功", detail);
    return Result::ok("已新增班级：" + item.getName() +
                      (attached ? "；已加入班主任任教班级" : ""));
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
    if (!item.getHeadTeacherId().empty() &&
        repo_.findTeacher(item.getHeadTeacherId()) == 0)
        return Result::fail("班主任教师不存在：" + item.getHeadTeacherId());

    RepositoryData snapshot = repo_.data();
    *target = item;
    bool attached = false;
    if (!item.getHeadTeacherId().empty())
    {
        Teacher *head = findTeacherMutable(item.getHeadTeacherId());
        if (head != 0)
            attached = head->addClassId(item.getId());
    }
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    std::string detail = item.getName();
    if (attached)
        detail += "；已加入班主任任教班级";
    logEvent(actor, "修改班级", item.getId(), "成功", detail);
    return Result::ok("已修改班级：" + item.getName() +
                      (attached ? "；已加入班主任任教班级" : ""));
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

    // 换班时成绩仍在原班级的学期记录里，但统计按“当前班级 + 成绩表”计算，
    // 因此只提示，不阻断；跨班成绩的既有口径由 GradeService 的归属校验保证。
    // 同步更新绑定学生账号的显示名，保持登录名与档案姓名一致。
    RepositoryData snapshot = repo_.data();
    *target = item;
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        Account &acc = repo_.data().accounts[i];
        if (acc.getRole() == Role::Student && acc.getLinkId() == item.getId())
            acc.setDisplayName(item.getName());
    }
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
            logEvent(actor, "删除科目", id, "失败", "学期仍包含该科目");
            return Result::fail("拒绝删除：学期 " +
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

// ---------------- 学期 ----------------

Result DataAdminService::addExam(const SessionUser &actor, const Exam &item)
{
    Result guard = requireAdmin(actor, "新增学期");
    if (!guard.success)
        return guard;
    if (item.getId().empty())
        return Result::fail("学期编号不能为空");
    if (repo_.findExam(item.getId()) != 0)
        return Result::fail("学期编号已存在：" + item.getId());
    if (item.getSubjectIds().empty())
        return Result::fail("学期至少要包含一科");
    for (size_t i = 0; i < item.getSubjectIds().size(); ++i)
    {
        const std::string &subjectId = item.getSubjectIds()[i];
        if (repo_.findSubject(subjectId) == 0)
            return Result::fail("科目不存在：" + subjectId);
        for (size_t k = 0; k < i; ++k)
        {
            if (item.getSubjectIds()[k] == subjectId)
                return Result::fail("课程重复：" + subjectId);
        }
        for (size_t k = 0; k < repo_.data().exams.size(); ++k)
        {
            if (repo_.data().exams[k].includesSubject(subjectId))
                return Result::fail("课程 " + subjectId + " 已属于学期 " +
                                    repo_.data().exams[k].getId() +
                                    "，一门课程只能属于一个学期");
        }
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().exams.push_back(item);
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "新增学期", item.getId(), "成功", item.getName());
    return Result::ok("已新增学期：" + item.getName());
}

Result DataAdminService::updateExam(const SessionUser &actor, const Exam &item)
{
    Result guard = requireAdmin(actor, "修改学期");
    if (!guard.success)
        return guard;
    Exam *target = findExamMutable(item.getId());
    if (target == 0)
        return Result::fail("学期不存在：" + item.getId());
    if (item.getSubjectIds().empty())
        return Result::fail("学期至少要包含一科");
    for (size_t i = 0; i < item.getSubjectIds().size(); ++i)
    {
        const std::string &subjectId = item.getSubjectIds()[i];
        if (repo_.findSubject(subjectId) == 0)
            return Result::fail("科目不存在：" + subjectId);
        for (size_t k = 0; k < i; ++k)
        {
            if (item.getSubjectIds()[k] == subjectId)
                return Result::fail("课程重复：" + subjectId);
        }
        for (size_t k = 0; k < repo_.data().exams.size(); ++k)
        {
            const Exam &other = repo_.data().exams[k];
            if (other.getId() != item.getId() &&
                other.includesSubject(subjectId))
                return Result::fail("课程 " + subjectId + " 已属于学期 " +
                                    other.getId() +
                                    "，一门课程只能属于一个学期");
        }
    }
    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        const ScoreRecord &r = repo_.data().scores[i];
        if (r.getExamId() == item.getId() && !item.includesSubject(r.getSubjectId()))
        {
            return Result::fail("该学期已有科目 " + r.getSubjectId() +
                                " 的成绩，不能从学期中移除该科");
        }
    }

    RepositoryData snapshot = repo_.data();
    *target = item;
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "修改学期", item.getId(), "成功", item.getName());
    return Result::ok("已修改学期：" + item.getName());
}

Result DataAdminService::removeExam(const SessionUser &actor,
                                    const std::string &id)
{
    Result guard = requireAdmin(actor, "删除学期");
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
        return Result::fail("学期不存在：" + id);

    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        if (repo_.data().scores[i].getExamId() == id)
        {
            logEvent(actor, "删除学期", id, "失败", "仍有成绩记录");
            return Result::fail("拒绝删除：该学期仍有成绩记录");
        }
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().exams.erase(repo_.data().exams.begin() +
                             static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "删除学期", id, "成功", "");
    return Result::ok("已删除学期：" + id);
}

// ---------------- 教师 ----------------

Result DataAdminService::addTeacher(const SessionUser &actor,
                                    const Teacher &item)
{
    Result guard = requireAdmin(actor, "新增教师");
    if (!guard.success)
        return guard;
    if (item.getId().empty())
        return Result::fail("教师编号不能为空");
    if (item.getName().empty())
        return Result::fail("教师姓名不能为空");
    if (repo_.findTeacher(item.getId()) != 0)
        return Result::fail("教师编号已存在：" + item.getId());
    for (size_t i = 0; i < item.getClassIds().size(); ++i)
    {
        if (repo_.findClass(item.getClassIds()[i]) == 0)
            return Result::fail("任教班级不存在：" + item.getClassIds()[i]);
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().teachers.push_back(item);
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "新增教师", item.getId(), "成功", item.getName());
    return Result::ok("已新增教师：" + item.getName());
}

Result DataAdminService::updateTeacher(const SessionUser &actor,
                                       const Teacher &item)
{
    Result guard = requireAdmin(actor, "修改教师");
    if (!guard.success)
        return guard;
    Teacher *target = findTeacherMutable(item.getId());
    if (target == 0)
        return Result::fail("教师不存在：" + item.getId());
    if (item.getName().empty())
        return Result::fail("教师姓名不能为空");
    for (size_t i = 0; i < item.getClassIds().size(); ++i)
    {
        if (repo_.findClass(item.getClassIds()[i]) == 0)
            return Result::fail("任教班级不存在：" + item.getClassIds()[i]);
    }
    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
    {
        const ClassGroup &cls = repo_.data().classes[i];
        if (cls.getHeadTeacherId() == item.getId() &&
            !item.teaches(cls.getId()))
            return Result::fail("教师仍是班级 " + cls.getId() +
                                " 的班主任，任教班级必须包含该班");
    }

    RepositoryData snapshot = repo_.data();
    *target = item;
    for (size_t i = 0; i < repo_.data().accounts.size(); ++i)
    {
        Account &acc = repo_.data().accounts[i];
        if (acc.getRole() == Role::Teacher && acc.getLinkId() == item.getId())
            acc.setDisplayName(item.getName());
    }
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "修改教师", item.getId(), "成功", item.getName());
    return Result::ok("已修改教师：" + item.getName());
}

Result DataAdminService::removeTeacher(const SessionUser &actor,
                                       const std::string &id)
{
    Result guard = requireAdmin(actor, "删除教师");
    if (!guard.success)
        return guard;

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().teachers.size(); ++i)
    {
        if (repo_.data().teachers[i].getId() == id)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("教师不存在：" + id);

    for (size_t i = 0; i < repo_.data().classes.size(); ++i)
    {
        if (repo_.data().classes[i].getHeadTeacherId() == id)
        {
            logEvent(actor, "删除教师", id, "失败", "仍担任班主任");
            return Result::fail("拒绝删除：班级 " +
                                repo_.data().classes[i].getId() +
                                " 仍指定该教师为班主任");
        }
    }
    std::string reason;
    if (accountBindsTeacher(id, reason))
    {
        logEvent(actor, "删除教师", id, "失败", reason);
        return Result::fail("拒绝删除：" + reason);
    }

    RepositoryData snapshot = repo_.data();
    repo_.data().teachers.erase(repo_.data().teachers.begin() +
                                static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    logEvent(actor, "删除教师", id, "成功", "");
    return Result::ok("已删除教师：" + id);
}

// ---------------- 成绩记录清理/删除 ----------------

Result DataAdminService::removeScore(const SessionUser &actor,
                                     const std::string &studentId,
                                     const std::string &examId,
                                     const std::string &subjectId)
{
    Result guard = requireAdmin(actor, "删除成绩");
    if (!guard.success)
        return guard;

    size_t index = 0;
    bool found = false;
    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        const ScoreRecord &r = repo_.data().scores[i];
        if (r.getStudentId() == studentId && r.getExamId() == examId &&
            r.getSubjectId() == subjectId)
        {
            index = i;
            found = true;
            break;
        }
    }
    if (!found)
        return Result::fail("未找到对应的成绩记录");

    RepositoryData snapshot = repo_.data();
    repo_.data().scores.erase(repo_.data().scores.begin() +
                              static_cast<long>(index));
    std::string error;
    if (!saveOrRollback(snapshot, error))
        return Result::fail("保存失败，已回滚：" + error);

    std::string target = studentId + "/" + examId + "/" + subjectId;
    logEvent(actor, "删除成绩", target, "成功", "管理员清理成绩记录");
    return Result::ok("已删除成绩记录：" + target);
}

Result DataAdminService::clearStudentScores(const SessionUser &actor,
                                            const std::string &studentId,
                                            int &removedCount)
{
    removedCount = 0;
    Result guard = requireAdmin(actor, "清空学生成绩");
    if (!guard.success)
        return guard;
    if (repo_.findStudent(studentId) == 0)
        return Result::fail("学生不存在：" + studentId);

    RepositoryData snapshot = repo_.data();
    std::vector<ScoreRecord> remaining;
    remaining.reserve(repo_.data().scores.size());
    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        if (repo_.data().scores[i].getStudentId() == studentId)
            ++removedCount;
        else
            remaining.push_back(repo_.data().scores[i]);
    }

    if (removedCount == 0)
        return Result::ok("该学生没有成绩记录");

    repo_.data().scores.swap(remaining);
    std::string error;
    if (!saveOrRollback(snapshot, error))
    {
        removedCount = 0;
        return Result::fail("保存失败，已回滚：" + error);
    }

    std::ostringstream oss;
    oss << "已清空学生 " << studentId << " 的 " << removedCount << " 条成绩记录";
    logEvent(actor, "清空学生成绩", studentId, "成功", oss.str());
    return Result::ok(oss.str());
}

} // namespace gradehub
