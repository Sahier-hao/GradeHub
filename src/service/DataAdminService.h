// ============================================================
//  DataAdminService.h
//  说明：（三）3 全量数据管理。超级管理员对学生、班级、科目、学期拥有
//        最高增删改权限；所有写操作先整体快照，再校验、保存，失败回滚。
//        主键（学号/班级编号/科目编号/学期编号）不可修改，避免成绩外键悬空。
// ============================================================

#ifndef GRADEHUB_SERVICE_DATAADMINSERVICE_H
#define GRADEHUB_SERVICE_DATAADMINSERVICE_H

#include <string>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

class DataAdminService
{
public:
    explicit DataAdminService(Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    // 班级
    Result addClass(const SessionUser &actor, const ClassGroup &item);
    Result updateClass(const SessionUser &actor, const ClassGroup &item);
    Result removeClass(const SessionUser &actor, const std::string &id);

    // 学生
    Result addStudent(const SessionUser &actor, const Student &item);
    Result updateStudent(const SessionUser &actor, const Student &item);
    Result removeStudent(const SessionUser &actor, const std::string &id);

    // 科目
    Result addSubject(const SessionUser &actor, const Subject &item);
    Result updateSubject(const SessionUser &actor, const Subject &item);
    Result removeSubject(const SessionUser &actor, const std::string &id);

    // 学期
    Result addExam(const SessionUser &actor, const Exam &item);
    Result updateExam(const SessionUser &actor, const Exam &item);
    Result removeExam(const SessionUser &actor, const std::string &id);

    // 教师
    Result addTeacher(const SessionUser &actor, const Teacher &item);
    Result updateTeacher(const SessionUser &actor, const Teacher &item);
    Result removeTeacher(const SessionUser &actor, const std::string &id);

    // 成绩记录清理/删除（管理员最高权限清理无效数据）
    Result removeScore(const SessionUser &actor, const std::string &studentId,
                       const std::string &examId, const std::string &subjectId);
    Result clearStudentScores(const SessionUser &actor,
                              const std::string &studentId, int &removedCount);

private:
    Result requireAdmin(const SessionUser &actor,
                        const std::string &action) const;
    bool saveOrRollback(const RepositoryData &snapshot, std::string &error);
    void logEvent(const SessionUser &actor, const std::string &action,
                  const std::string &target, const std::string &result,
                  const std::string &detail) const;

    ClassGroup *findClassMutable(const std::string &id);
    Student *findStudentMutable(const std::string &id);
    Subject *findSubjectMutable(const std::string &id);
    Exam *findExamMutable(const std::string &id);

    Teacher *findTeacherMutable(const std::string &id);

    bool accountBindsStudent(const std::string &studentId,
                             std::string &reason) const;
    bool accountBindsTeacher(const std::string &teacherId,
                             std::string &reason) const;
    bool teacherUsesClass(const std::string &classId, std::string &reason) const;

    Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_DATAADMINSERVICE_H
