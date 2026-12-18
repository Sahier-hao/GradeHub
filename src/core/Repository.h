// ============================================================
//  Repository.h
//  说明：内存数据仓库。负责加载/保存、只读查找和完整性校验。
//        服务层只通过本类接触数据，持久化细节被 IDataStore 隐藏。
// ============================================================

#ifndef GRADEHUB_CORE_REPOSITORY_H
#define GRADEHUB_CORE_REPOSITORY_H

#include <string>
#include <vector>

#include "../model/Entities.h"
#include "../storage/IDataStore.h"

namespace gradehub
{

class Repository
{
public:
    explicit Repository(IDataStore &store);

    bool load(std::string &error);
    bool save(std::string &error);

    RepositoryData &data() { return data_; }
    const RepositoryData &data() const { return data_; }

    const ClassGroup *findClass(const std::string &id) const;
    const Student *findStudent(const std::string &id) const;
    const Teacher *findTeacher(const std::string &id) const;
    const Subject *findSubject(const std::string &id) const;
    const Exam *findExam(const std::string &id) const;
    // 一门课程只能属于一个学期；返回该课程所在学期，未分配时返回 0。
    const Exam *findExamForSubject(const std::string &subjectId) const;
    const Account *findAccount(const std::string &username) const;

    Student *findStudent(const std::string &id);
    Teacher *findTeacher(const std::string &id);
    Account *findAccount(const std::string &username);

    const ScoreRecord *findScore(const std::string &studentId,
                                 const std::string &examId,
                                 const std::string &subjectId) const;
    ScoreRecord *findScore(const std::string &studentId,
                           const std::string &examId,
                           const std::string &subjectId);

    // 按原始存储顺序返回某班学生，不改变成绩表顺序。
    std::vector<const Student *> studentsOfClass(const std::string &classId) const;
    // 某班任课教师：任教班级包含该班的所有教师；班主任兜底计入。
    std::vector<const Teacher *> teachersOfClass(const std::string &classId) const;

    // 检查主键唯一、外键存在、成绩区间与记录唯一性。
    bool validate(std::string &error) const;

private:
    // 保证“班主任一定在该教师的任教班级列表中”，用于修复旧数据。
    void syncHeadTeacherClasses();

    IDataStore &store_;
    RepositoryData data_;
};

} // namespace gradehub

#endif // GRADEHUB_CORE_REPOSITORY_H
