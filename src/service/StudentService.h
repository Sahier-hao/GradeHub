// ============================================================
//  StudentService.h
//  说明：（二）2 教师查看、检索和编辑所辖班级学生信息。
//        学号是主键，班级和成绩归属不允许在这里迁移；本服务不提供
//        新增、删除学生或删除账号的入口。
// ============================================================

#ifndef GRADEHUB_SERVICE_STUDENTSERVICE_H
#define GRADEHUB_SERVICE_STUDENTSERVICE_H

#include <string>
#include <vector>

#include "../core/Repository.h"
#include "../core/Result.h"
#include "SessionUser.h"

namespace gradehub
{

class StudentService
{
public:
    explicit StudentService(Repository &repo) : repo_(repo) {}

    Result listStudents(const SessionUser &user, const std::string &classId,
                        std::vector<const Student *> &out) const;

    Result searchStudents(const SessionUser &user, const std::string &classId,
                          const std::string &keyword,
                          std::vector<const Student *> &out) const;

    Result updateStudent(const SessionUser &user, const Student &updated);

private:
    Result checkClassAccess(const SessionUser &user,
                            const std::string &classId) const;

    Repository &repo_;
};

} // namespace gradehub

#endif // GRADEHUB_SERVICE_STUDENTSERVICE_H
