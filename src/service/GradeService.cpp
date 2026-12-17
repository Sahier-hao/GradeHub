// ============================================================
//  GradeService.cpp
//  说明：查询与成绩修改实现。修改流程固定为：
//        权限 -> 班级归属 -> 考试科目 -> 区间 -> 快照 -> 修改 -> 保存
//        保存失败则用快照回滚，保证“非法输入/保存失败保留原记录”。
// ============================================================

#include "GradeService.h"

#include <algorithm>
#include <sstream>

#include "AccessGuard.h"

namespace gradehub
{

Result GradeService::checkClassAccess(const SessionUser &user,
                                      const std::string &classId) const
{
    return access::requireTeacherOrAdminForClass(repo_, user, classId);
}

Result GradeService::checkStudentInClass(const std::string &classId,
                                         const std::string &studentId,
                                         const Student *&student) const
{
    student = repo_.findStudent(studentId);
    if (student == 0)
        return Result::fail("学生不存在: " + studentId);
    if (student->getClassId() != classId)
        return Result::fail("记录归属错误：该学生不属于所选班级");
    return Result::ok();
}

Result GradeService::checkExamSubject(const std::string &examId,
                                      const std::string &subjectId,
                                      const Exam *&exam,
                                      const Subject *&subject) const
{
    exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在: " + subjectId);

    if (!exam->includesSubject(subjectId))
        return Result::fail("该科目不属于所选考试");

    return Result::ok();
}

Result GradeService::queryForStudent(const SessionUser &user,
                                     const std::string &studentId,
                                     const std::string &examId,
                                     StudentExamReport &out) const
{
    out = StudentExamReport();

    if (user.isStudent() && user.linkId != studentId)
        return Result::fail("越权：学生只能查看本人成绩");

    const Student *student = repo_.findStudent(studentId);
    if (student == 0)
        return Result::fail("学生不存在: " + studentId);

    if (user.isTeacher())
    {
        Result access = checkClassAccess(user, student->getClassId());
        if (!access.success)
            return access;
    }
    else if (!user.isStudent() && !user.isAdmin())
    {
        return Result::fail("未知角色，拒绝访问");
    }

    const ClassGroup *cls = repo_.findClass(student->getClassId());
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);
    if (cls == 0)
        return Result::fail("学生所在班级不存在");

    out.studentId = student->getId();
    out.studentName = student->getName();
    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();
    out.examDate = exam->getDate();

    const std::vector<std::string> &subjectIds = exam->getSubjectIds();
    for (size_t i = 0; i < subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(subjectIds[i]);
        if (subject == 0)
            continue;

        SubjectScoreView view;
        view.subjectId = subject->getId();
        view.subjectName = subject->getName();
        view.fullMark = subject->getFullMark();
        view.passMark = subject->getPassMark();

        const ScoreRecord *record = repo_.findScore(studentId, examId,
                                                    subject->getId());
        if (record == 0)
        {
            view.hasRecord = false;
            view.status = ScoreStatus::Normal;
            view.score = 0;
            ++out.missingCount;
        }
        else if (record->isNormal())
        {
            view.hasRecord = true;
            view.status = ScoreStatus::Normal;
            view.score = record->getScore();
            out.total += record->getScore();
            ++out.normalCount;
        }
        else
        {
            view.hasRecord = true;
            view.status = ScoreStatus::Absent;
            view.score = -1;
            ++out.absentCount;
        }

        out.subjects.push_back(view);
    }

    out.average = out.normalCount > 0
                      ? static_cast<double>(out.total) / out.normalCount
                      : 0.0;
    out.complete = (out.missingCount == 0 && out.absentCount == 0);

    return Result::ok();
}

Result GradeService::queryCourseForStudent(const SessionUser &user,
                                           const std::string &studentId,
                                           const std::string &subjectId,
                                           StudentCourseReport &out) const
{
    out = StudentCourseReport();

    if (user.isStudent() && user.linkId != studentId)
        return Result::fail("越权：学生只能查看本人成绩");

    const Student *student = repo_.findStudent(studentId);
    if (student == 0)
        return Result::fail("学生不存在: " + studentId);

    if (user.isTeacher())
    {
        Result access = checkClassAccess(user, student->getClassId());
        if (!access.success)
            return access;
    }
    else if (!user.isStudent() && !user.isAdmin())
    {
        return Result::fail("未知角色，拒绝访问");
    }

    const ClassGroup *cls = repo_.findClass(student->getClassId());
    if (cls == 0)
        return Result::fail("学生所在班级不存在");
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("科目不存在: " + subjectId);

    out.studentId = student->getId();
    out.studentName = student->getName();
    out.classId = cls->getId();
    out.className = cls->getName();
    out.subjectId = subject->getId();
    out.subjectName = subject->getName();
    out.fullMark = subject->getFullMark();
    out.passMark = subject->getPassMark();

    // 收集包含该课程的考核，并按考试日期升序（同日期按编号）排列。
    std::vector<const Exam *> exams;
    for (size_t i = 0; i < repo_.data().exams.size(); ++i)
    {
        const Exam &exam = repo_.data().exams[i];
        if (exam.includesSubject(subjectId))
            exams.push_back(&exam);
    }
    std::stable_sort(exams.begin(), exams.end(),
                     [](const Exam *left, const Exam *right) {
                         if (left->getDate() != right->getDate())
                             return left->getDate() < right->getDate();
                         return left->getId() < right->getId();
                     });

    int total = 0;
    for (size_t i = 0; i < exams.size(); ++i)
    {
        const Exam *exam = exams[i];
        CourseExamScoreView view;
        view.examId = exam->getId();
        view.examName = exam->getName();
        view.examDate = exam->getDate();

        const ScoreRecord *record =
            repo_.findScore(studentId, exam->getId(), subjectId);
        if (record == 0)
        {
            view.hasRecord = false;
            view.status = ScoreStatus::Normal;
            view.score = 0;
            ++out.missingCount;
        }
        else if (record->isNormal())
        {
            view.hasRecord = true;
            view.status = ScoreStatus::Normal;
            view.score = record->getScore();
            total += record->getScore();
            ++out.normalCount;
        }
        else
        {
            view.hasRecord = true;
            view.status = ScoreStatus::Absent;
            view.score = -1;
            ++out.absentCount;
        }
        out.exams.push_back(view);
    }

    out.average = out.normalCount > 0
                      ? static_cast<double>(total) / out.normalCount
                      : 0.0;
    return Result::ok();
}

Result GradeService::setScore(const SessionUser &user,
                              const std::string &classId,
                              const std::string &examId,
                              const std::string &studentId,
                              const std::string &subjectId, int score)
{
    Result access = checkClassAccess(user, classId);
    if (!access.success)
        return access;

    const Student *student = 0;
    Result belong = checkStudentInClass(classId, studentId, student);
    if (!belong.success)
        return belong;

    const Exam *exam = 0;
    const Subject *subject = 0;
    Result examCheck = checkExamSubject(examId, subjectId, exam, subject);
    if (!examCheck.success)
        return examCheck;

    if (score < 0 || score > 100)
        return Result::fail("成绩必须在 0-100 之间，本次修改未生效");

    ScoreRecord *existing = repo_.findScore(studentId, examId, subjectId);
    if (existing != 0)
    {
        ScoreRecord snapshot = *existing;
        existing->setScore(score);

        std::string error;
        if (!repo_.save(error))
        {
            *existing = snapshot; // 保存失败回滚内存
            return Result::fail("保存失败，已保留原成绩：" + error);
        }
    }
    else
    {
        repo_.data().scores.push_back(ScoreRecord(studentId, examId, subjectId,
                                                  score, ScoreStatus::Normal));
        std::string error;
        if (!repo_.save(error))
        {
            repo_.data().scores.pop_back(); // 新记录保存失败则撤销
            return Result::fail("保存失败，未新增成绩：" + error);
        }
    }

    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), "成绩修改",
                        studentId + " " + student->getName(), "成功",
                        exam->getName() + "/" + subject->getName());
    }

    std::ostringstream oss;
    oss << "已保存：" << student->getName() << "（" << studentId << "）"
        << exam->getName() << " / " << subject->getName() << " = " << score;
    return Result::ok(oss.str());
}

Result GradeService::setAbsent(const SessionUser &user,
                               const std::string &classId,
                               const std::string &examId,
                               const std::string &studentId,
                               const std::string &subjectId, bool absent)
{
    Result access = checkClassAccess(user, classId);
    if (!access.success)
        return access;

    const Student *student = 0;
    Result belong = checkStudentInClass(classId, studentId, student);
    if (!belong.success)
        return belong;

    const Exam *exam = 0;
    const Subject *subject = 0;
    Result examCheck = checkExamSubject(examId, subjectId, exam, subject);
    if (!examCheck.success)
        return examCheck;

    ScoreRecord *existing = repo_.findScore(studentId, examId, subjectId);

    if (absent)
    {
        if (existing != 0)
        {
            ScoreRecord snapshot = *existing;
            existing->markAbsent();
            std::string error;
            if (!repo_.save(error))
            {
                *existing = snapshot;
                return Result::fail("保存失败，已保留原记录：" + error);
            }
        }
        else
        {
            repo_.data().scores.push_back(
                ScoreRecord::makeAbsent(studentId, examId, subjectId));
            std::string error;
            if (!repo_.save(error))
            {
                repo_.data().scores.pop_back();
                return Result::fail("保存失败，未标记缺考：" + error);
            }
        }
        if (logger_ != 0)
        {
            logger_->record(user.username, roleToToken(user.role), "标记缺考",
                            studentId + " " + student->getName(), "成功",
                            subject->getName());
        }
        return Result::ok("已标记缺考：" + student->getName() + " / " +
                          subject->getName());
    }

    if (existing == 0)
        return Result::fail("该成绩本就未录入，无需取消缺考");
    if (existing->isNormal())
        return Result::fail("该记录是正常成绩，无需取消缺考");

    ScoreRecord snapshot = *existing;
    size_t index = 0;
    for (size_t i = 0; i < repo_.data().scores.size(); ++i)
    {
        const ScoreRecord &r = repo_.data().scores[i];
        if (r.getStudentId() == studentId && r.getExamId() == examId &&
            r.getSubjectId() == subjectId)
        {
            index = i;
            break;
        }
    }
    repo_.data().scores.erase(repo_.data().scores.begin() +
                              static_cast<long>(index));

    std::string error;
    if (!repo_.save(error))
    {
        repo_.data().scores.insert(
            repo_.data().scores.begin() + static_cast<long>(index), snapshot);
        return Result::fail("保存失败，缺考标记未取消：" + error);
    }

    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), "取消缺考",
                        studentId + " " + student->getName(), "成功",
                        subject->getName());
    }

    return Result::ok("已取消缺考，记录回到未录入状态：" +
                      student->getName() + " / " + subject->getName());
}

} // namespace gradehub
