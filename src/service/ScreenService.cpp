// ============================================================
//  ScreenService.cpp
// ============================================================

#include "ScreenService.h"

#include <algorithm>
#include <sstream>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"

namespace gradehub
{

namespace
{

std::string keyText(const ScreenRow &row, int field)
{
    if (field == 2)
        return toLowerAscii(row.studentName);
    if (field == 3)
        return row.classId;
    if (field == 4)
        return row.subjectId;
    if (field == 6)
        return row.examId;
    return row.studentId;
}

int keyScore(const ScreenRow &row)
{
    return row.hasRecord && row.scoreStatus == ScoreStatus::Normal ? row.score
                                                                   : -1;
}

bool rowLess(const ScreenRow &left, const ScreenRow &right,
             const std::vector<ScreenSortKey> &keys)
{
    for (size_t i = 0; i < keys.size(); ++i)
    {
        const ScreenSortKey &key = keys[i];
        int cmp = 0;
        if (key.field == 5)
        {
            int a = keyScore(left);
            int b = keyScore(right);
            cmp = a < b ? -1 : (a > b ? 1 : 0);
        }
        else
        {
            std::string a = keyText(left, key.field);
            std::string b = keyText(right, key.field);
            cmp = a < b ? -1 : (a > b ? 1 : 0);
        }
        if (cmp != 0)
            return key.ascending ? cmp < 0 : cmp > 0;
    }
    return false;
}

struct ScreenRowComparator
{
    const std::vector<ScreenSortKey> &keys;
    explicit ScreenRowComparator(const std::vector<ScreenSortKey> &k)
        : keys(k) {}
    bool operator()(const ScreenRow &a, const ScreenRow &b) const
    {
        return rowLess(a, b, keys);
    }
};

} // namespace

void ScreenService::logEvent(const SessionUser &user, const std::string &action,
                             const std::string &target,
                             const std::string &result,
                             const std::string &detail) const
{
    if (logger_ != 0)
    {
        logger_->record(user.username, roleToToken(user.role), action, target,
                        result, detail);
    }
}

std::string ScreenService::fieldName(int field)
{
    switch (field)
    {
    case 1:
        return "学号";
    case 2:
        return "姓名";
    case 3:
        return "班级";
    case 4:
        return "课程";
    case 5:
        return "分数";
    case 6:
        return "学期";
    default:
        return "未知";
    }
}

std::string ScreenService::statusText(const ScreenRow &row)
{
    if (!row.hasRecord)
        return "未录入";
    if (row.scoreStatus == ScoreStatus::Normal)
        return "正常";
    return "缺考";
}

ScreenSummary ScreenService::summarize(const std::vector<ScreenRow> &rows)
{
    ScreenSummary summary;
    summary.totalCount = static_cast<int>(rows.size());
    int scoreSum = 0;
    std::vector<int> normalScores;

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const ScreenRow &row = rows[i];
        if (!row.hasRecord)
        {
            ++summary.missingCount;
            continue;
        }
        if (row.scoreStatus != ScoreStatus::Normal)
        {
            ++summary.absentCount;
            continue;
        }
        ++summary.normalCount;
        scoreSum += row.score;
        normalScores.push_back(row.score);
        if (row.score >= row.passMark)
            ++summary.passedCount;
        else
            ++summary.failedCount;
    }

    summary.hasScores = summary.normalCount > 0;
    summary.average =
        summary.hasScores
            ? static_cast<double>(scoreSum) / summary.normalCount
            : 0.0;
    summary.passRate =
        summary.hasScores
            ? 100.0 * static_cast<double>(summary.passedCount) /
                  summary.normalCount
            : 0.0;
    summary.distribution = makeDistribution(normalScores);
    summary.excellentRate =
        summary.hasScores
            ? 100.0 * static_cast<double>(summary.distribution[4]) /
                  summary.normalCount
            : 0.0;
    return summary;
}

bool ScreenService::classVisible(const SessionUser &user,
                                 const std::string &classId) const
{
    if (user.isAdmin())
        return repo_.findClass(classId) != 0;
    if (!user.isTeacher())
        return false;
    const Teacher *teacher = repo_.findTeacher(user.linkId);
    return teacher != 0 && teacher->teaches(classId) &&
           repo_.findClass(classId) != 0;
}

Result ScreenService::screen(const SessionUser &user, const ScreenFilter &filter,
                            const std::vector<ScreenSortKey> &sortKeys,
                            std::vector<ScreenRow> &out) const
{
    out.clear();
    if (!user.isAdmin() && !user.isTeacher())
        return Result::fail("越权：学生不能使用组合筛选");

    // 1. 确定可见班级
    std::vector<std::string> classes;
    if (filter.classIds.empty())
    {
        for (size_t i = 0; i < repo_.data().classes.size(); ++i)
        {
            std::string id = repo_.data().classes[i].getId();
            if (classVisible(user, id))
                classes.push_back(id);
        }
    }
    else
    {
        for (size_t i = 0; i < filter.classIds.size(); ++i)
        {
            if (!classVisible(user, filter.classIds[i]))
                return Result::fail("越权：不能筛选未任教或不存在班级 " +
                                    filter.classIds[i]);
            classes.push_back(filter.classIds[i]);
        }
    }

    // 2. 确定学期
    std::vector<std::string> exams;
    if (filter.examId.empty())
    {
        for (size_t i = 0; i < repo_.data().exams.size(); ++i)
            exams.push_back(repo_.data().exams[i].getId());
    }
    else
    {
        if (repo_.findExam(filter.examId) == 0)
            return Result::fail("学期不存在：" + filter.examId);
        exams.push_back(filter.examId);
    }

    std::string needle = toLowerAscii(trimText(filter.keyword));
    bool rangeFilter = filter.minScore > 0 || filter.maxScore < 100;
    if (filter.minScore < 0 || filter.maxScore > 100 ||
        filter.minScore > filter.maxScore)
        return Result::fail("分数段非法：应为 0-100 且下限不大于上限");
    if (!filter.status.empty() && filter.status != "normal" &&
        filter.status != "absent" && filter.status != "missing" &&
        filter.status != "failed" && filter.status != "passed")
        return Result::fail("状态筛选非法：" + filter.status);
    for (size_t i = 0; i < filter.subjectIds.size(); ++i)
    {
        const Subject *subject = repo_.findSubject(filter.subjectIds[i]);
        if (subject == 0)
            return Result::fail("课程不存在：" + filter.subjectIds[i]);
        if (!filter.examId.empty())
        {
            const Exam *exam = repo_.findExam(filter.examId);
            if (exam != 0 && !exam->includesSubject(subject->getId()))
                return Result::fail("课程不属于所选学期：" + subject->getId());
        }
    }

    // 3. 组合过滤
    for (size_t c = 0; c < classes.size(); ++c)
    {
        const ClassGroup *cls = repo_.findClass(classes[c]);
        if (cls == 0)
            continue;
        std::vector<const Student *> students = repo_.studentsOfClass(classes[c]);
        for (size_t s = 0; s < students.size(); ++s)
        {
            const Student *student = students[s];
            if (!needle.empty())
            {
                std::string id = toLowerAscii(student->getId());
                std::string name = toLowerAscii(student->getName());
                if (id.find(needle) == std::string::npos &&
                    name.find(needle) == std::string::npos)
                    continue;
            }
            for (size_t e = 0; e < exams.size(); ++e)
            {
                const Exam *exam = repo_.findExam(exams[e]);
                if (exam == 0)
                    continue;
                const std::vector<std::string> &allSubjects =
                    exam->getSubjectIds();
                for (size_t sub = 0; sub < allSubjects.size(); ++sub)
                {
                    const std::string &subjectId = allSubjects[sub];
                    if (!filter.subjectIds.empty())
                    {
                        bool wanted = false;
                        for (size_t k = 0; k < filter.subjectIds.size(); ++k)
                        {
                            if (filter.subjectIds[k] == subjectId)
                                wanted = true;
                        }
                        if (!wanted)
                            continue;
                    }
                    const Subject *subject = repo_.findSubject(subjectId);
                    if (subject == 0)
                        continue;

                    ScreenRow row;
                    row.studentId = student->getId();
                    row.studentName = student->getName();
                    row.classId = cls->getId();
                    row.className = cls->getName();
                    row.examId = exam->getId();
                    row.examName = exam->getName();
                    row.subjectId = subject->getId();
                    row.subjectName = subject->getName();
                    row.passMark = subject->getPassMark();

                    const ScoreRecord *record =
                        repo_.findScore(student->getId(), exam->getId(),
                                        subject->getId());
                    row.hasRecord = record != 0;
                    if (record == 0)
                    {
                        row.scoreStatus = ScoreStatus::Normal;
                        row.score = -1;
                    }
                    else if (record->isNormal())
                    {
                        row.scoreStatus = ScoreStatus::Normal;
                        row.score = record->getScore();
                    }
                    else
                    {
                        row.scoreStatus = ScoreStatus::Absent;
                        row.score = -1;
                    }

                    if (filter.status == "normal" &&
                        (!row.hasRecord ||
                         row.scoreStatus != ScoreStatus::Normal))
                        continue;
                    if (filter.status == "absent" &&
                        (!row.hasRecord || row.scoreStatus != ScoreStatus::Absent))
                        continue;
                    if (filter.status == "missing" && row.hasRecord)
                        continue;
                    if (filter.status == "failed" &&
                        (!row.hasRecord ||
                         row.scoreStatus != ScoreStatus::Normal ||
                         row.score >= row.passMark))
                        continue;
                    if (filter.status == "passed" &&
                        (!row.hasRecord ||
                         row.scoreStatus != ScoreStatus::Normal ||
                         row.score < row.passMark))
                        continue;
                    if (rangeFilter)
                    {
                        if (!row.hasRecord ||
                            row.scoreStatus != ScoreStatus::Normal ||
                            row.score < filter.minScore ||
                            row.score > filter.maxScore)
                            continue;
                    }
                    out.push_back(row);
                }
            }
        }
    }

    // 4. 多列稳定排序（默认：班级 → 学号 → 学期 → 科目）
    std::vector<ScreenSortKey> keys = sortKeys;
    if (keys.empty())
    {
        keys.push_back(ScreenSortKey(3, true));
        keys.push_back(ScreenSortKey(1, true));
        keys.push_back(ScreenSortKey(6, true));
        keys.push_back(ScreenSortKey(4, true));
    }
    std::stable_sort(out.begin(), out.end(), ScreenRowComparator(keys));
    return Result::ok();
}

Result ScreenService::exportRows(const SessionUser &user,
                                 const std::vector<ScreenRow> &rows,
                                 const std::string &path) const
{
    if (user.isStudent())
    {
        logEvent(user, "筛选结果导出", path, "失败", "越权：学生不能导出");
        return Result::fail("越权：学生不能导出筛选结果");
    }

    std::ostringstream oss;
    oss << "学号\t姓名\t班级\t学期\t课程\t状态\t分数\n";
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const ScreenRow &row = rows[i];
        oss << sanitizeTsvField(row.studentId) << '\t'
            << sanitizeTsvField(row.studentName) << '\t'
            << sanitizeTsvField(row.className) << '\t'
            << sanitizeTsvField(row.examName) << '\t'
            << sanitizeTsvField(row.subjectName) << '\t' << statusText(row)
            << '\t';
        if (statusText(row) == "正常")
            oss << row.score;
        oss << '\n';
    }
    std::string error;
    if (!fileio::writeFile(path, ensureUtf8Bom(oss.str()), error))
    {
        logEvent(user, "筛选结果导出", path, "失败", error);
        return Result::fail("筛选结果导出失败：" + error);
    }
    std::string msg = "已导出 " + std::to_string(rows.size()) + " 条到 " + path;
    logEvent(user, "筛选结果导出", path, "成功", msg);
    return Result::ok(msg);
}

} // namespace gradehub
