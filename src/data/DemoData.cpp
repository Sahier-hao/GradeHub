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
    data.subjects.push_back(Subject("S_MATH", "高等数学", 100, 60));
    data.subjects.push_back(Subject("S_ENG", "大学英语", 100, 60));
    data.subjects.push_back(Subject("S_CS", "C++程序设计", 100, 60));

    // ---------- 考试 ----------
    data.exams.push_back(Exam("E_MID", "2026-2027学年第一学期期中考试",
                              "2026-11-05",
                              std::vector<std::string>{"S_MATH", "S_ENG", "S_CS"}));
    data.exams.push_back(Exam("E_FINAL", "2026-2027学年第一学期期末考试",
                              "2026-12-20",
                              std::vector<std::string>{"S_MATH", "S_ENG", "S_CS"}));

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

    // ---------- 成绩：软件2601 期中 ----------
    addScore(data, "20260001", "E_MID", "S_MATH", 88);
    addScore(data, "20260001", "E_MID", "S_ENG", 85);
    addScore(data, "20260001", "E_MID", "S_CS", 92);
    addScore(data, "20260002", "E_MID", "S_MATH", 76);
    addScore(data, "20260002", "E_MID", "S_ENG", 80);
    addScore(data, "20260002", "E_MID", "S_CS", 68);
    addScore(data, "20260003", "E_MID", "S_MATH", 95);
    addScore(data, "20260003", "E_MID", "S_ENG", 97);
    addScore(data, "20260003", "E_MID", "S_CS", 89);
    addScore(data, "20260004", "E_MID", "S_MATH", 52);
    addScore(data, "20260004", "E_MID", "S_ENG", 58);
    addScore(data, "20260004", "E_MID", "S_CS", 61);
    addScore(data, "20260005", "E_MID", "S_MATH", 72);
    addScore(data, "20260005", "E_MID", "S_ENG", 70);
    addScore(data, "20260005", "E_MID", "S_CS", 75);

    // ---------- 成绩：软件2602 期中（验收样例） ----------
    addScore(data, "20260011", "E_MID", "S_MATH", 80);
    addScore(data, "20260011", "E_MID", "S_ENG", 75);
    addScore(data, "20260011", "E_MID", "S_CS", 90);
    addScore(data, "20260012", "E_MID", "S_MATH", 80);
    addScore(data, "20260012", "E_MID", "S_ENG", 82);
    addScore(data, "20260012", "E_MID", "S_CS", 78);
    addScore(data, "20260013", "E_MID", "S_MATH", 59);
    addScore(data, "20260013", "E_MID", "S_ENG", 64);
    addScore(data, "20260013", "E_MID", "S_CS", 55);
    // 20260014 学生壬的数学期中未录入，用于验收缺考/未录入标记。
    addScore(data, "20260014", "E_MID", "S_ENG", 88);
    addScore(data, "20260014", "E_MID", "S_CS", 92);

    // ---------- 成绩：软件2601 期末 ----------
    addScore(data, "20260001", "E_FINAL", "S_MATH", 92);
    addScore(data, "20260001", "E_FINAL", "S_ENG", 88);
    addScore(data, "20260001", "E_FINAL", "S_CS", 94);
    addScore(data, "20260002", "E_FINAL", "S_MATH", 81);
    addScore(data, "20260002", "E_FINAL", "S_ENG", 84);
    addScore(data, "20260002", "E_FINAL", "S_CS", 75);
    addScore(data, "20260003", "E_FINAL", "S_MATH", 96);
    addScore(data, "20260003", "E_FINAL", "S_ENG", 98);
    addScore(data, "20260003", "E_FINAL", "S_CS", 91);
    addScore(data, "20260004", "E_FINAL", "S_MATH", 60);
    addAbsent(data, "20260004", "E_FINAL", "S_ENG");
    addScore(data, "20260004", "E_FINAL", "S_CS", 68);
    addScore(data, "20260005", "E_FINAL", "S_MATH", 78);
    addScore(data, "20260005", "E_FINAL", "S_ENG", 74);
    addScore(data, "20260005", "E_FINAL", "S_CS", 80);

    // ---------- 成绩：软件2602 期末 ----------
    addScore(data, "20260011", "E_FINAL", "S_MATH", 85);
    addScore(data, "20260011", "E_FINAL", "S_ENG", 80);
    addScore(data, "20260011", "E_FINAL", "S_CS", 93);
    addScore(data, "20260012", "E_FINAL", "S_MATH", 83);
    addScore(data, "20260012", "E_FINAL", "S_ENG", 86);
    addScore(data, "20260012", "E_FINAL", "S_CS", 82);
    addScore(data, "20260013", "E_FINAL", "S_MATH", 66);
    addScore(data, "20260013", "E_FINAL", "S_ENG", 70);
    addScore(data, "20260013", "E_FINAL", "S_CS", 60);
    addScore(data, "20260014", "E_FINAL", "S_MATH", 90);
    addScore(data, "20260014", "E_FINAL", "S_ENG", 91);
    addScore(data, "20260014", "E_FINAL", "S_CS", 95);
}

} // namespace demo
} // namespace gradehub
