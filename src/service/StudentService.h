// ============================================================
//  StudentService.h
//  说明：（一）2 学生只读查看本人档案 +（二）2 教师查看、检索和编辑所辖班级学生信息。
//        学号是主键，班级和成绩归属不允许在这里迁移；本服务不提供
//        新增、删除学生或删除账号的入口，所有修改接入 ILogger 操作日志。
// ============================================================

#ifndef GRADEHUB_SERVICE_STUDENTSERVICE_H
#define GRADEHUB_SERVICE_STUDENTSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "ILogger.h"
#include "SessionUser.h"

namespace gradehub
{

struct StudentProfile
{
    Student student;
    ClassGroup classGroup;
};

class StudentService
{
public:
    explicit StudentService(Repository &repo, ILogger *logger = 0)
        : repo_(repo), logger_(logger) {}

    // 学生仅允许查询本人档案；教师仅允许查询所辖班级学生；管理员不限。
    Result getStudentProfile(const SessionUser &user,
                             const std::string &studentId,
                             StudentProfile &out) const;

    Result listStudents(const SessionUser &user, const std::string &classId,
                        std::vector<const Student *> &out) const;

    Result searchStudents(const SessionUser &user, const std::string &classId,
                          const std::string &keyword,
                          std::vector<const Student *> &out) const;

    Result updateStudent(const SessionUser &user, const Student &updated);

private:
    void logEvent(const SessionUser &user, const std::string &action,
                  const std::string &target, const std::string &result,
                  const std::string &detail) const;

    Repository &repo_;
    ILogger *logger_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_STUDENTSERVICE_H
