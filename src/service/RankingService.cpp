// ============================================================
//  RankingService.cpp
//  说明：排名只操作“下标数组”，不移动原始成绩表/学生表；同分规则与
//        实验一 printRank() 一致。总分和平均分只统计该考试所有科目
//        都正常录入的学生；缺考/未录入学生单列，避免不完整总分参与比较。
// ============================================================

#include "RankingService.h"

#include <algorithm>
#include <sstream>

namespace gradehub
{

namespace
{

Result checkClassScope(const Repository &repo, const SessionUser &user,
                       const std::string &classId)
{
    if (repo.findClass(classId) == 0)
        return Result::fail("班级不存在: " + classId);
    if (user.isAdmin())
        return Result::ok();
    if (user.isStudent())
    {
        const Student *student = repo.findStudent(user.linkId);
        if (student == 0)
            return Result::fail("学生信息不存在: " + user.linkId);
        if (student->getClassId() != classId)
            return Result::fail("越权：学生只能查看本班排名");
        return Result::ok();
    }
    if (!user.isTeacher())
        return Result::fail("越权：该操作仅限教师或管理员");
    const Teacher *teacher = repo.findTeacher(user.linkId);
    if (teacher == 0)
        return Result::fail("教师信息不存在: " + user.linkId);
    if (!teacher->teaches(classId))
        return Result::fail("越权：您不任教该班级");
    return Result::ok();
}

struct SortItem
{
    size_t rowIndex;
    double metric;
};

bool metricGreater(const SortItem &a, const SortItem &b)
{
    return a.metric > b.metric;
}

} // namespace

Result RankingService::build(const SessionUser &user,
                             const std::string &classId,
                             const std::string &examId, RankMetric metric,
                             const std::string &subjectId, SortOrder order,
                             RankingResult &out) const
{
    out = RankingResult();
    out.metric = metric;
    out.order = order;
    out.subjectId = subjectId;

    Result access = checkClassScope(repo_, user, classId);
    if (!access.success)
        return access;

    const ClassGroup *cls = repo_.findClass(classId);
    const Exam *exam = repo_.findExam(examId);
    if (exam == 0)
        return Result::fail("考试不存在: " + examId);

    out.classId = cls->getId();
    out.className = cls->getName();
    out.examId = exam->getId();
    out.examName = exam->getName();

    const Subject *subject = 0;
    if (metric == RankMetric::Subject)
    {
        subject = repo_.findSubject(subjectId);
        if (subject == 0)
            return Result::fail("科目不存在: " + subjectId);
        if (!exam->includesSubject(subjectId))
            return Result::fail("该科目不属于所选考试");
        out.subjectName = subject->getName();
    }

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    std::vector<SortItem> items;
    items.reserve(students.size());

    for (size_t i = 0; i < students.size(); ++i)
    {
        const Student *student = students[i];

        if (metric == RankMetric::Subject)
        {
            const ScoreRecord *record = repo_.findScore(student->getId(), examId,
                                                        subjectId);
            if (record == 0)
            {
                out.excluded.push_back(student->getName() + "（" +
                                       student->getId() + "）：未录入");
                continue;
            }
            if (!record->isNormal())
            {
                out.excluded.push_back(student->getName() + "（" +
                                       student->getId() + "）：缺考");
                continue;
            }

            RankRow row;
            row.studentId = student->getId();
            row.studentName = student->getName();
            row.metric = record->getScore();
            out.rows.push_back(row);
            items.push_back(SortItem{out.rows.size() - 1, row.metric});
            continue;
        }

        // 总分 / 平均分：要求该考试所有科目均有正常成绩。
        int total = 0;
        bool complete = true;
        std::string reason;
        const std::vector<std::string> &subjectIds = exam->getSubjectIds();

        for (size_t k = 0; k < subjectIds.size(); ++k)
        {
            const Subject *s = repo_.findSubject(subjectIds[k]);
            std::string subjectName = s != 0 ? s->getName() : subjectIds[k];
            const ScoreRecord *record = repo_.findScore(student->getId(), examId,
                                                        subjectIds[k]);
            if (record == 0)
            {
                complete = false;
                if (!reason.empty())
                    reason += "、";
                reason += subjectName + "未录入";
                continue;
            }
            if (!record->isNormal())
            {
                complete = false;
                if (!reason.empty())
                    reason += "、";
                reason += subjectName + "缺考";
                continue;
            }
            total += record->getScore();
        }

        if (!complete)
        {
            out.excluded.push_back(student->getName() + "（" +
                                   student->getId() + "）：" + reason);
            continue;
        }

        RankRow row;
        row.studentId = student->getId();
        row.studentName = student->getName();
        row.metric = (metric == RankMetric::Total)
                         ? static_cast<double>(total)
                         : static_cast<double>(total) /
                               static_cast<double>(subjectIds.size());
        out.rows.push_back(row);
        items.push_back(SortItem{out.rows.size() - 1, row.metric});
    }

    std::stable_sort(items.begin(), items.end(), metricGreater);

    int currentRank = 0;
    double previous = 0.0;
    bool first = true;
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (first || items[i].metric != previous)
        {
            currentRank = static_cast<int>(i) + 1;
            previous = items[i].metric;
            first = false;
        }
        out.rows[items[i].rowIndex].rank = currentRank;
    }

    std::vector<RankRow> sortedRows;
    sortedRows.reserve(items.size());
    for (size_t i = 0; i < items.size(); ++i)
        sortedRows.push_back(out.rows[items[i].rowIndex]);
    out.rows.swap(sortedRows);

    // 名次按降序固定；升序只把展示顺序反过来，名次数字保持原样。
    if (order == SortOrder::Ascending)
        std::reverse(out.rows.begin(), out.rows.end());

    if (metric == RankMetric::Total)
        out.note = "总分排名仅纳入该考试所有科目均有正常成绩的学生；"
                   "缺考/未录入学生在下方单列。";
    else if (metric == RankMetric::Average)
        out.note = "平均分 = 该考试所有正常科目总分 / 科目数；"
                   "缺考/未录入学生不参与平均分排名。";
    else
        out.note = "单科排名只纳入该科有正常成绩的学生；缺考/未录入学生单列。";

    if (order == SortOrder::Ascending)
        out.note += " 当前为升序展示，名次仍按降序规则计算，不随展示顺序改变。";

    return Result::ok();
}

} // namespace gradehub
