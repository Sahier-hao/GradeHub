// ============================================================
//  DemoData.cpp
//  说明：演示数据播种。数据规模小，所有统计结果均可手算复核。
// ============================================================

#include "DemoData.h"

namespace gradehub
{
namespace demo
{

namespace
{

void addScore(RepositoryData &data, const std::string &studentId,
              const std::string &examId, const std::string &subjectId, int score)
{
    data.scores.push_back(ScoreRecord(studentId, examId, subjectId, score,
                                      ScoreStatus::Normal));
}

void addAbsent(RepositoryData &data, const std::string &studentId,
               const std::string &examId, const std::string &subjectId)
{
    data.scores.push_back(ScoreRecord::makeAbsent(studentId, examId, subjectId));
}

void addStudent(RepositoryData &data, const std::string &id,
                const std::string &name, const std::string &gender,
                const std::string &classId, const std::string &phone)
{
    data.students.push_back(Student(id, name, gender, 2026, classId, phone));
}

void addStudentAccount(RepositoryData &data, const std::string &studentId,
                       const std::string &name)
{
    data.accounts.push_back(Account("s" + studentId, "123456", Role::Student,
                                    studentId, name));
}

} // namespace

void seed(RepositoryData &data)
{
    data = RepositoryData();

    // ---------- 班级与教师 ----------
    data.classes.push_back(ClassGroup("C2601", "软件2601", 2026, "t001"));
    data.classes.push_back(ClassGroup("C2602", "软件2602", 2026, "t001"));

    data.teachers.push_back(Teacher("t001", "王老师",
                                    std::vector<std::string>{"C2601", "C2602"}));
    data.teachers.push_back(Teacher("t002", "李老师",
                                    std::vector<std::string>{"C2601"}));

    // ---------- 科目 ----------
    // 一门课程只属于一个学期，按学期开课：
    // 第一学期 高等数学、大学英语、C++程序设计；
    // 第二学期 线性代数、离散数学、数据结构。
    data.subjects.push_back(Subject("S_MATH", "高等数学", 100, 60, 5.0));
    data.subjects.push_back(Subject("S_ENG", "大学英语", 100, 60, 3.0));
    data.subjects.push_back(Subject("S_CS", "C++程序设计", 100, 60, 4.0));
    data.subjects.push_back(Subject("S_LA", "线性代数", 100, 60, 5.0));
    data.subjects.push_back(Subject("S_DM", "离散数学", 100, 60, 3.0));
    data.subjects.push_back(Subject("S_DS", "数据结构", 100, 60, 4.0));

    // ---------- 学期成绩批次（每学期每门课程一份课程成绩，不分学期） ----------
    data.exams.push_back(Exam("E_T1", "2026-2027学年第一学期",
                              "2027-01-15",
                              std::vector<std::string>{"S_MATH", "S_ENG", "S_CS"}));
    data.exams.push_back(Exam("E_T2", "2026-2027学年第二学期",
                              "2027-07-01",
                              std::vector<std::string>{"S_LA", "S_DM", "S_DS"}));

    // ---------- 学生 ----------
    addStudent(data, "20260001", "学生甲", "男", "C2601", "00000000000");
    addStudent(data, "20260002", "学生乙", "男", "C2601", "00000000000");
    addStudent(data, "20260003", "学生丙", "女", "C2601", "00000000000");
    addStudent(data, "20260004", "学生丁", "男", "C2601", "00000000000");
    addStudent(data, "20260005", "学生戊", "女", "C2601", "00000000000");

    addStudent(data, "20260011", "学生己", "男", "C2602", "00000000000");
    addStudent(data, "20260012", "学生庚", "女", "C2602", "00000000000");
    addStudent(data, "20260013", "学生辛", "男", "C2602", "00000000000");
    addStudent(data, "20260014", "学生壬", "女", "C2602", "00000000000");

    // ---------- 账号（演示密码统一为 123456） ----------
    addStudentAccount(data, "20260001", "学生甲");
    addStudentAccount(data, "20260002", "学生乙");
    addStudentAccount(data, "20260003", "学生丙");
    addStudentAccount(data, "20260004", "学生丁");
    addStudentAccount(data, "20260005", "学生戊");
    addStudentAccount(data, "20260011", "学生己");
    addStudentAccount(data, "20260012", "学生庚");
    addStudentAccount(data, "20260013", "学生辛");
    addStudentAccount(data, "20260014", "学生壬");
    data.accounts.push_back(Account("t001", "123456", Role::Teacher, "t001",
                                    "王老师"));
    data.accounts.push_back(Account("t002", "123456", Role::Teacher, "t002",
                                    "李老师"));
    // 超级管理员账号不绑定学号/教师编号，用于（三）1 账号管理演示。
    data.accounts.push_back(Account("admin", "123456", Role::Admin, "",
                                    "系统管理员"));

    // ---------- 成绩：软件2601 第一学期 ----------
    addScore(data, "20260001", "E_T1", "S_MATH", 88);
    addScore(data, "20260001", "E_T1", "S_ENG", 85);
    addScore(data, "20260001", "E_T1", "S_CS", 92);
    addScore(data, "20260002", "E_T1", "S_MATH", 76);
    addScore(data, "20260002", "E_T1", "S_ENG", 80);
    addScore(data, "20260002", "E_T1", "S_CS", 68);
    addScore(data, "20260003", "E_T1", "S_MATH", 95);
    addScore(data, "20260003", "E_T1", "S_ENG", 97);
    addScore(data, "20260003", "E_T1", "S_CS", 89);
    addScore(data, "20260004", "E_T1", "S_MATH", 52);
    addScore(data, "20260004", "E_T1", "S_ENG", 58);
    addScore(data, "20260004", "E_T1", "S_CS", 61);
    addScore(data, "20260005", "E_T1", "S_MATH", 72);
    addScore(data, "20260005", "E_T1", "S_ENG", 70);
    addScore(data, "20260005", "E_T1", "S_CS", 75);

    // ---------- 成绩：软件2602 第一学期（验收样例） ----------
    addScore(data, "20260011", "E_T1", "S_MATH", 80);
    addScore(data, "20260011", "E_T1", "S_ENG", 75);
    addScore(data, "20260011", "E_T1", "S_CS", 90);
    addScore(data, "20260012", "E_T1", "S_MATH", 80);
    addScore(data, "20260012", "E_T1", "S_ENG", 82);
    addScore(data, "20260012", "E_T1", "S_CS", 78);
    addScore(data, "20260013", "E_T1", "S_MATH", 59);
    addScore(data, "20260013", "E_T1", "S_ENG", 64);
    addScore(data, "20260013", "E_T1", "S_CS", 55);
    // 20260014 学生壬的数学第一学期未录入，用于验收缺考/未录入标记。
    addScore(data, "20260014", "E_T1", "S_ENG", 88);
    addScore(data, "20260014", "E_T1", "S_CS", 92);

    // ---------- 成绩：软件2601 第二学期 ----------
    addScore(data, "20260001", "E_T2", "S_LA", 92);
    addScore(data, "20260001", "E_T2", "S_DM", 88);
    addScore(data, "20260001", "E_T2", "S_DS", 94);
    addScore(data, "20260002", "E_T2", "S_LA", 81);
    addScore(data, "20260002", "E_T2", "S_DM", 84);
    addScore(data, "20260002", "E_T2", "S_DS", 75);
    addScore(data, "20260003", "E_T2", "S_LA", 96);
    addScore(data, "20260003", "E_T2", "S_DM", 98);
    addScore(data, "20260003", "E_T2", "S_DS", 91);
    addScore(data, "20260004", "E_T2", "S_LA", 60);
    addAbsent(data, "20260004", "E_T2", "S_DM");
    addScore(data, "20260004", "E_T2", "S_DS", 68);
    addScore(data, "20260005", "E_T2", "S_LA", 78);
    addScore(data, "20260005", "E_T2", "S_DM", 74);
    addScore(data, "20260005", "E_T2", "S_DS", 80);

    // ---------- 成绩：软件2602 第二学期 ----------
    addScore(data, "20260011", "E_T2", "S_LA", 85);
    addScore(data, "20260011", "E_T2", "S_DM", 80);
    addScore(data, "20260011", "E_T2", "S_DS", 93);
    addScore(data, "20260012", "E_T2", "S_LA", 83);
    addScore(data, "20260012", "E_T2", "S_DM", 86);
    addScore(data, "20260012", "E_T2", "S_DS", 82);
    addScore(data, "20260013", "E_T2", "S_LA", 66);
    addScore(data, "20260013", "E_T2", "S_DM", 70);
    addScore(data, "20260013", "E_T2", "S_DS", 60);
    addScore(data, "20260014", "E_T2", "S_LA", 90);
    addScore(data, "20260014", "E_T2", "S_DM", 91);
    addScore(data, "20260014", "E_T2", "S_DS", 95);
}

} // namespace demo
} // namespace gradehub
