// ============================================================
//  Entities.cpp
//  说明：领域模型的少量非内联实现，主要是文本标记与查询辅助。
// ============================================================

#include "Entities.h"

#include <algorithm>

namespace gradehub
{

std::string roleToToken(Role role)
{
    switch (role)
    {
    case Role::Student:
        return "student";
    case Role::Teacher:
        return "teacher";
    case Role::Admin:
        return "admin";
    }
    return "student";
}

std::string roleToChinese(Role role)
{
    switch (role)
    {
    case Role::Student:
        return "学生";
    case Role::Teacher:
        return "教师";
    case Role::Admin:
        return "超级管理员";
    }
    return "学生";
}

bool roleFromToken(const std::string &token, Role &out)
{
    if (token == "student" || token == "学生")
    {
        out = Role::Student;
        return true;
    }
    if (token == "teacher" || token == "教师")
    {
        out = Role::Teacher;
        return true;
    }
    if (token == "admin" || token == "管理员" || token == "超级管理员")
    {
        out = Role::Admin;
        return true;
    }
    return false;
}

std::string scoreStatusToToken(ScoreStatus status)
{
    return status == ScoreStatus::Normal ? "normal" : "absent";
}

bool scoreStatusFromToken(const std::string &token, ScoreStatus &out)
{
    if (token == "normal" || token == "正常" || token == "已录入")
    {
        out = ScoreStatus::Normal;
        return true;
    }
    if (token == "absent" || token == "缺考" || token == "A" || token == "a")
    {
        out = ScoreStatus::Absent;
        return true;
    }
    return false;
}

bool Exam::includesSubject(const std::string &subjectId) const
{
    return std::find(subjectIds_.begin(), subjectIds_.end(), subjectId) !=
           subjectIds_.end();
}

bool Teacher::teaches(const std::string &classId) const
{
    return std::find(classIds_.begin(), classIds_.end(), classId) !=
           classIds_.end();
}

bool Teacher::addClassId(const std::string &classId)
{
    if (classId.empty() || teaches(classId))
        return false;
    classIds_.push_back(classId);
    return true;
}

} // namespace gradehub
