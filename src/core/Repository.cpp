// ============================================================
//  Repository.cpp
//  说明：查找与完整性校验实现。校验在保存前执行，避免把坏数据写进文件。
// ============================================================

#include "Repository.h"

#include <map>
#include <set>
#include <sstream>

namespace gradehub
{

Repository::Repository(IDataStore &store) : store_(store)
{
}

bool Repository::load(std::string &error)
{
    RepositoryData temp;
    if (!store_.load(temp, error))
        return false;

    data_ = temp;
    syncHeadTeacherClasses();
    if (!validate(error))
    {
        data_ = RepositoryData();
        return false;
    }
    return true;
}

bool Repository::save(std::string &error)
{
    syncHeadTeacherClasses();
    if (!validate(error))
        return false;
    return store_.save(data_, error);
}

void Repository::syncHeadTeacherClasses()
{
    for (size_t i = 0; i < data_.classes.size(); ++i)
    {
        const std::string &head = data_.classes[i].getHeadTeacherId();
        if (head.empty())
            continue;
        for (size_t j = 0; j < data_.teachers.size(); ++j)
        {
            if (data_.teachers[j].getId() == head)
            {
                data_.teachers[j].addClassId(data_.classes[i].getId());
                break;
            }
        }
    }
}

const ClassGroup *Repository::findClass(const std::string &id) const
{
    for (size_t i = 0; i < data_.classes.size(); ++i)
        if (data_.classes[i].getId() == id)
            return &data_.classes[i];
    return 0;
}

const Student *Repository::findStudent(const std::string &id) const
{
    for (size_t i = 0; i < data_.students.size(); ++i)
        if (data_.students[i].getId() == id)
            return &data_.students[i];
    return 0;
}

Student *Repository::findStudent(const std::string &id)
{
    for (size_t i = 0; i < data_.students.size(); ++i)
        if (data_.students[i].getId() == id)
            return &data_.students[i];
    return 0;
}

const Teacher *Repository::findTeacher(const std::string &id) const
{
    for (size_t i = 0; i < data_.teachers.size(); ++i)
        if (data_.teachers[i].getId() == id)
            return &data_.teachers[i];
    return 0;
}

Teacher *Repository::findTeacher(const std::string &id)
{
    for (size_t i = 0; i < data_.teachers.size(); ++i)
        if (data_.teachers[i].getId() == id)
            return &data_.teachers[i];
    return 0;
}

const Subject *Repository::findSubject(const std::string &id) const
{
    for (size_t i = 0; i < data_.subjects.size(); ++i)
        if (data_.subjects[i].getId() == id)
            return &data_.subjects[i];
    return 0;
}

const Exam *Repository::findExam(const std::string &id) const
{
    for (size_t i = 0; i < data_.exams.size(); ++i)
        if (data_.exams[i].getId() == id)
            return &data_.exams[i];
    return 0;
}

const Exam *Repository::findExamForSubject(const std::string &subjectId) const
{
    for (size_t i = 0; i < data_.exams.size(); ++i)
        if (data_.exams[i].includesSubject(subjectId))
            return &data_.exams[i];
    return 0;
}

const Account *Repository::findAccount(const std::string &username) const
{
    for (size_t i = 0; i < data_.accounts.size(); ++i)
        if (data_.accounts[i].getUsername() == username)
            return &data_.accounts[i];
    return 0;
}

Account *Repository::findAccount(const std::string &username)
{
    for (size_t i = 0; i < data_.accounts.size(); ++i)
        if (data_.accounts[i].getUsername() == username)
            return &data_.accounts[i];
    return 0;
}

const ScoreRecord *Repository::findScore(const std::string &studentId,
                                         const std::string &examId,
                                         const std::string &subjectId) const
{
    for (size_t i = 0; i < data_.scores.size(); ++i)
    {
        const ScoreRecord &r = data_.scores[i];
        if (r.getStudentId() == studentId && r.getExamId() == examId &&
            r.getSubjectId() == subjectId)
            return &r;
    }
    return 0;
}

ScoreRecord *Repository::findScore(const std::string &studentId,
                                   const std::string &examId,
                                   const std::string &subjectId)
{
    for (size_t i = 0; i < data_.scores.size(); ++i)
    {
        ScoreRecord &r = data_.scores[i];
        if (r.getStudentId() == studentId && r.getExamId() == examId &&
            r.getSubjectId() == subjectId)
            return &r;
    }
    return 0;
}

std::vector<const Student *> Repository::studentsOfClass(const std::string &classId) const
{
    std::vector<const Student *> out;
    for (size_t i = 0; i < data_.students.size(); ++i)
    {
        if (data_.students[i].getClassId() == classId)
            out.push_back(&data_.students[i]);
    }
    return out;
}

std::vector<const Teacher *> Repository::teachersOfClass(const std::string &classId) const
{
    std::vector<const Teacher *> out;
    const ClassGroup *cls = findClass(classId);
    for (size_t i = 0; i < data_.teachers.size(); ++i)
    {
        const Teacher &teacher = data_.teachers[i];
        bool teaches = teacher.teaches(classId);
        if (!teaches && cls != 0 &&
            cls->getHeadTeacherId() == teacher.getId())
            teaches = true;
        if (teaches)
            out.push_back(&teacher);
    }
    return out;
}

namespace
{

bool isIsoDate(const std::string &text)
{
    if (text.size() != 10 || text[4] != '-' || text[7] != '-')
        return false;
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (i == 4 || i == 7)
            continue;
        if (text[i] < '0' || text[i] > '9')
            return false;
    }
    int month = (text[5] - '0') * 10 + (text[6] - '0');
    int day = (text[8] - '0') * 10 + (text[9] - '0');
    return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

bool checkUnique(const std::vector<std::string> &ids, const std::string &label,
                 std::string &error)
{
    std::set<std::string> seen;
    for (size_t i = 0; i < ids.size(); ++i)
    {
        if (ids[i].empty())
        {
            error = label + "存在空主键";
            return false;
        }
        if (seen.find(ids[i]) != seen.end())
        {
            error = label + "主键重复: " + ids[i];
            return false;
        }
        seen.insert(ids[i]);
    }
    return true;
}

} // namespace

bool Repository::validate(std::string &error) const
{
    error.clear();

    std::vector<std::string> ids;
    for (size_t i = 0; i < data_.classes.size(); ++i)
        ids.push_back(data_.classes[i].getId());
    if (!checkUnique(ids, "班级", error))
        return false;

    ids.clear();
    for (size_t i = 0; i < data_.students.size(); ++i)
        ids.push_back(data_.students[i].getId());
    if (!checkUnique(ids, "学生", error))
        return false;

    ids.clear();
    for (size_t i = 0; i < data_.teachers.size(); ++i)
        ids.push_back(data_.teachers[i].getId());
    if (!checkUnique(ids, "教师", error))
        return false;

    ids.clear();
    for (size_t i = 0; i < data_.subjects.size(); ++i)
        ids.push_back(data_.subjects[i].getId());
    if (!checkUnique(ids, "科目", error))
        return false;

    ids.clear();
    for (size_t i = 0; i < data_.exams.size(); ++i)
        ids.push_back(data_.exams[i].getId());
    if (!checkUnique(ids, "学期", error))
        return false;

    ids.clear();
    for (size_t i = 0; i < data_.accounts.size(); ++i)
        ids.push_back(data_.accounts[i].getUsername());
    if (!checkUnique(ids, "账号", error))
        return false;

    for (size_t i = 0; i < data_.students.size(); ++i)
    {
        if (findClass(data_.students[i].getClassId()) == 0)
        {
            error = "学生 " + data_.students[i].getId() + " 的班级不存在: " +
                    data_.students[i].getClassId();
            return false;
        }
    }

    for (size_t i = 0; i < data_.teachers.size(); ++i)
    {
        const std::vector<std::string> &classIds = data_.teachers[i].getClassIds();
        for (size_t k = 0; k < classIds.size(); ++k)
        {
            if (findClass(classIds[k]) == 0)
            {
                error = "教师 " + data_.teachers[i].getId() + " 的任教班级不存在: " +
                        classIds[k];
                return false;
            }
        }
    }

    for (size_t i = 0; i < data_.classes.size(); ++i)
    {
        const std::string &head = data_.classes[i].getHeadTeacherId();
        if (!head.empty() && findTeacher(head) == 0)
        {
            error = "班级 " + data_.classes[i].getId() + " 的班主任不存在: " + head;
            return false;
        }
    }

    for (size_t i = 0; i < data_.subjects.size(); ++i)
    {
        const Subject &s = data_.subjects[i];
        if (s.getFullMark() <= 0 || s.getPassMark() < 0 ||
            s.getPassMark() > s.getFullMark())
        {
            error = "科目 " + s.getId() + " 的满分或及格线非法";
            return false;
        }
        if (s.getCredit() <= 0.0)
        {
            error = "课程 " + s.getId() + " 的学分必须大于 0";
            return false;
        }
    }

    std::map<std::string, std::string> subjectExam;
    for (size_t i = 0; i < data_.exams.size(); ++i)
    {
        const Exam &e = data_.exams[i];
        if (!isIsoDate(e.getDate()))
        {
            error = "学期 " + e.getId() + " 的日期必须为 YYYY-MM-DD: " +
                    e.getDate();
            return false;
        }
        if (e.getSubjectIds().empty())
        {
            error = "学期 " + e.getId() + " 没有配置科目";
            return false;
        }
        std::set<std::string> seen;
        for (size_t k = 0; k < e.getSubjectIds().size(); ++k)
        {
            const std::string &subjectId = e.getSubjectIds()[k];
            if (findSubject(subjectId) == 0)
            {
                error = "学期 " + e.getId() + " 的科目不存在: " + subjectId;
                return false;
            }
            if (seen.find(subjectId) != seen.end())
            {
                error = "学期 " + e.getId() + " 的科目重复: " + subjectId;
                return false;
            }
            seen.insert(subjectId);
            std::map<std::string, std::string>::const_iterator used =
                subjectExam.find(subjectId);
            if (used != subjectExam.end())
            {
                error = "课程 " + subjectId + " 只能属于一个学期，当前同时出现在 " +
                        used->second + " 和 " + e.getId();
                return false;
            }
            subjectExam[subjectId] = e.getId();
        }
    }

    std::set<std::string> scoreKeys;
    for (size_t i = 0; i < data_.scores.size(); ++i)
    {
        const ScoreRecord &r = data_.scores[i];
        if (findStudent(r.getStudentId()) == 0)
        {
            error = "成绩记录的学生不存在: " + r.getStudentId();
            return false;
        }
        const Exam *exam = findExam(r.getExamId());
        if (exam == 0)
        {
            error = "成绩记录的学期不存在: " + r.getExamId();
            return false;
        }
        if (findSubject(r.getSubjectId()) == 0)
        {
            error = "成绩记录的科目不存在: " + r.getSubjectId();
            return false;
        }
        if (!exam->includesSubject(r.getSubjectId()))
        {
            error = "成绩记录的科目不属于该学期: " + r.getExamId() + "/" +
                    r.getSubjectId();
            return false;
        }
        if (r.isNormal() && (r.getScore() < 0 || r.getScore() > 100))
        {
            std::ostringstream oss;
            oss << "成绩越界: " << r.getStudentId() << "/" << r.getExamId() << "/"
                << r.getSubjectId() << " = " << r.getScore();
            error = oss.str();
            return false;
        }
        if (!r.isNormal() && r.getScore() != -1)
        {
            error = "缺考记录的分数应为 -1: " + r.getStudentId();
            return false;
        }
        std::string key = r.getStudentId() + "\t" + r.getExamId() + "\t" +
                          r.getSubjectId();
        if (scoreKeys.find(key) != scoreKeys.end())
        {
            error = "成绩记录重复: " + r.getStudentId() + "/" + r.getExamId() + "/" +
                    r.getSubjectId();
            return false;
        }
        scoreKeys.insert(key);
    }

    for (size_t i = 0; i < data_.accounts.size(); ++i)
    {
        const Account &a = data_.accounts[i];
        if (a.getRole() == Role::Student && findStudent(a.getLinkId()) == 0)
        {
            error = "学生账号 " + a.getUsername() + " 绑定的学号不存在: " +
                    a.getLinkId();
            return false;
        }
        if (a.getRole() == Role::Teacher && findTeacher(a.getLinkId()) == 0)
        {
            error = "教师账号 " + a.getUsername() + " 绑定的教师编号不存在: " +
                    a.getLinkId();
            return false;
        }
    }

    return true;
}

} // namespace gradehub
