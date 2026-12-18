// ============================================================
//  Entities.h
//  课程：面向对象程序设计（C++）· 学生成绩管理系统
//  说明：领域模型。Student 延续实验二“数据私有、接口公开”的封装方式，
//        但去掉了固定三科、最多八人等实验设定：
//        - 科目由 Subject/Exam 动态描述；
//        - 成绩由 ScoreRecord 单独保存，可区分“正常、缺考、未录入”；
//        - 班级、教师、账号分别建模，为组内其他模块提供统一数据结构。
// ============================================================

#ifndef GRADEHUB_MODEL_ENTITIES_H
#define GRADEHUB_MODEL_ENTITIES_H

#include <string>
#include <vector>

namespace gradehub
{

// ---------- 角色与成绩状态 ----------
enum class Role
{
    Student,
    Teacher,
    Admin
};

enum class ScoreStatus
{
    Normal, // 正常录入的成绩（0 分也算正常成绩）
    Absent  // 缺考：有记录但不计入统计分母
};

std::string roleToToken(Role role);       // student / teacher / admin
std::string roleToChinese(Role role);     // 学生 / 教师 / 超级管理员
bool roleFromToken(const std::string &token, Role &out);

std::string scoreStatusToToken(ScoreStatus status); // normal / absent
bool scoreStatusFromToken(const std::string &token, ScoreStatus &out);

// ---------- 学生 ----------
// grade_ 表示入学年份（如 2026），与班级的年级归属保持一致。
class Student
{
public:
    Student() : grade_(0) {}
    Student(const std::string &id, const std::string &name,
            const std::string &gender, int grade,
            const std::string &classId, const std::string &phone)
        : id_(id), name_(name), gender_(gender),
          classId_(classId), phone_(phone), grade_(grade) {}

    const std::string &getId() const { return id_; }
    const std::string &getName() const { return name_; }
    const std::string &getGender() const { return gender_; }
    const std::string &getClassId() const { return classId_; }
    const std::string &getPhone() const { return phone_; }
    int getGrade() const { return grade_; }

private:
    std::string id_;
    std::string name_;
    std::string gender_;
    std::string classId_;
    std::string phone_;
    int grade_;
};

// ---------- 班级 ----------
class ClassGroup
{
public:
    ClassGroup() : grade_(0) {}
    ClassGroup(const std::string &id, const std::string &name,
               int grade, const std::string &headTeacherId)
        : id_(id), name_(name), grade_(grade), headTeacherId_(headTeacherId) {}

    const std::string &getId() const { return id_; }
    const std::string &getName() const { return name_; }
    int getGrade() const { return grade_; }
    const std::string &getHeadTeacherId() const { return headTeacherId_; }

private:
    std::string id_;
    std::string name_;
    int grade_;
    std::string headTeacherId_;
};

// ---------- 科目 ----------
class Subject
{
public:
    Subject() : fullMark_(100), passMark_(60), credit_(1.0) {}
    Subject(const std::string &id, const std::string &name,
            int fullMark, int passMark, double credit = 1.0)
        : id_(id), name_(name), fullMark_(fullMark), passMark_(passMark),
          credit_(credit) {}

    const std::string &getId() const { return id_; }
    const std::string &getName() const { return name_; }
    int getFullMark() const { return fullMark_; }
    int getPassMark() const { return passMark_; }
    // 学分：用于学分绩点（GPA = Σ学分×绩点 / Σ学分）。
    double getCredit() const { return credit_; }

private:
    std::string id_;
    std::string name_;
    int fullMark_;
    int passMark_;
    double credit_;
};

// ---------- 学期 ----------
class Exam
{
public:
    Exam() {}
    Exam(const std::string &id, const std::string &name,
         const std::string &date, const std::vector<std::string> &subjectIds)
        : id_(id), name_(name), date_(date), subjectIds_(subjectIds) {}

    const std::string &getId() const { return id_; }
    const std::string &getName() const { return name_; }
    const std::string &getDate() const { return date_; }
    const std::vector<std::string> &getSubjectIds() const { return subjectIds_; }

    bool includesSubject(const std::string &subjectId) const;

private:
    std::string id_;
    std::string name_;
    std::string date_;
    std::vector<std::string> subjectIds_;
};

// ---------- 教师 ----------
class Teacher
{
public:
    Teacher() {}
    Teacher(const std::string &id, const std::string &name,
            const std::vector<std::string> &classIds)
        : id_(id), name_(name), classIds_(classIds) {}

    const std::string &getId() const { return id_; }
    const std::string &getName() const { return name_; }
    const std::vector<std::string> &getClassIds() const { return classIds_; }

    bool teaches(const std::string &classId) const;
    // 加入一个任教班级；已存在时返回 false，不产生重复。
    bool addClassId(const std::string &classId);

private:
    std::string id_;
    std::string name_;
    std::vector<std::string> classIds_;
};

// ---------- 成绩记录 ----------
// 一条记录由“学生 + 学期 + 科目”唯一确定，分数与状态放在一起，
// 避免实验二 scoreAt() 返回可写引用导致总分过期的问题。
class ScoreRecord
{
public:
    ScoreRecord() : score_(-1), status_(ScoreStatus::Absent) {}
    ScoreRecord(const std::string &studentId, const std::string &examId,
                const std::string &subjectId, int score,
                ScoreStatus status = ScoreStatus::Normal)
        : studentId_(studentId), examId_(examId), subjectId_(subjectId),
          score_(score), status_(status) {}

    static ScoreRecord makeAbsent(const std::string &studentId,
                                  const std::string &examId,
                                  const std::string &subjectId)
    {
        return ScoreRecord(studentId, examId, subjectId, -1, ScoreStatus::Absent);
    }

    const std::string &getStudentId() const { return studentId_; }
    const std::string &getExamId() const { return examId_; }
    const std::string &getSubjectId() const { return subjectId_; }
    int getScore() const { return score_; }
    ScoreStatus getStatus() const { return status_; }
    bool isNormal() const { return status_ == ScoreStatus::Normal; }

    void setScore(int score)
    {
        score_ = score;
        status_ = ScoreStatus::Normal;
    }
    void markAbsent()
    {
        score_ = -1;
        status_ = ScoreStatus::Absent;
    }

private:
    std::string studentId_;
    std::string examId_;
    std::string subjectId_;
    int score_;
    ScoreStatus status_;
};

// ---------- 登录账号 ----------
class Account
{
public:
    Account() : role_(Role::Student), enabled_(true) {}
    Account(const std::string &username, const std::string &password,
            Role role, const std::string &linkId,
            const std::string &displayName, bool enabled = true)
        : username_(username), password_(password), role_(role),
          linkId_(linkId), displayName_(displayName), enabled_(enabled) {}

    const std::string &getUsername() const { return username_; }
    const std::string &getPassword() const { return password_; }
    Role getRole() const { return role_; }
    const std::string &getLinkId() const { return linkId_; }
    const std::string &getDisplayName() const { return displayName_; }

    // （三）1 账号启用位：禁用后不能登录，但不删除账号，便于随时恢复。
    bool getEnabled() const { return enabled_; }
    void setEnabled(bool enabled) { enabled_ = enabled; }
    void setPassword(const std::string &password) { password_ = password; }
    void setDisplayName(const std::string &displayName)
    {
        displayName_ = displayName;
    }

private:
    std::string username_;
    std::string password_;
    Role role_;
    std::string linkId_; // 学生账号绑定学号，教师账号绑定教师编号
    std::string displayName_;
    bool enabled_;
};

// ---------- 一份完整数据的聚合 ----------
struct RepositoryData
{
    std::vector<ClassGroup> classes;
    std::vector<Student> students;
    std::vector<Teacher> teachers;
    std::vector<Subject> subjects;
    std::vector<Exam> exams;
    std::vector<ScoreRecord> scores;
    std::vector<Account> accounts;

    bool empty() const
    {
        return classes.empty() && students.empty() && teachers.empty() &&
               subjects.empty() && exams.empty() && scores.empty() &&
               accounts.empty();
    }
};

} // namespace gradehub

#endif // GRADEHUB_MODEL_ENTITIES_H
