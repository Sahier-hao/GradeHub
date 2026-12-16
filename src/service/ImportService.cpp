// ============================================================
//  ImportService.cpp
// ============================================================

#include "ImportService.h"

#include <set>
#include <sstream>
#include <vector>

#include "../core/FileIO.h"
#include "../core/TextUtil.h"

namespace gradehub
{

namespace
{

struct ImportRow
{
    int line;
    std::string studentId;
    std::string examId;
    std::string subjectId;
    int score;
    bool absent;
};

std::vector<std::string> splitLine(const std::string &line, char delimiter)
{
    std::vector<std::string> fields;
    std::string current;
    for (size_t i = 0; i < line.size(); ++i)
    {
        if (line[i] == delimiter)
        {
            fields.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(line[i]);
        }
    }
    fields.push_back(current);
    return fields;
}

bool parseScore(const std::string &text, int &score)
{
    std::istringstream iss(text);
    int value = 0;
    char extra = 0;
    if (!(iss >> value) || (iss >> extra))
        return false;
    if (value < 0 || value > 100)
        return false;
    score = value;
    return true;
}

std::string lineError(int line, const std::string &reason)
{
    std::ostringstream oss;
    oss << "第 " << line << " 行：" << reason;
    return oss.str();
}

} // namespace

void ImportService::logEvent(const SessionUser &actor,
                             const std::string &action,
                             const std::string &target,
                             const std::string &result,
                             const std::string &detail) const
{
    if (logger_ == 0)
        return;
    logger_->record(actor.username, roleToToken(actor.role), action, target,
                    result, detail);
}

Result ImportService::importScores(const SessionUser &actor,
                                   const std::string &path,
                                   const std::string &defaultExamId,
                                   int &importedCount, std::string &report)
{
    importedCount = 0;
    report.clear();

    if (!actor.isAdmin() && !actor.isTeacher())
        return Result::fail("越权：仅教师或管理员可以批量导入成绩");
    if (!fileio::pathExists(path))
        return Result::fail("导入文件不存在：" + path);

    std::string content;
    std::string error;
    if (!fileio::readFile(path, content, error))
        return Result::fail("导入文件读取失败：" + error);
    if (hasUtf8Bom(content))
        content = content.substr(3);

    std::vector<ImportRow> rows;
    std::set<std::string> seenKeys;
    std::istringstream input(content);
    std::string line;
    int lineNo = 0;
    while (std::getline(input, line))
    {
        ++lineNo;
        std::string trimmed = trimText(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;

        char delimiter = trimmed.find('\t') != std::string::npos ? '\t' : ',';
        std::vector<std::string> fields;
        std::vector<std::string> raw = splitLine(trimmed, delimiter);
        for (size_t i = 0; i < raw.size(); ++i)
            fields.push_back(trimText(raw[i]));

        if (fields[0] == "学号" || fields[0] == "studentId")
            continue; // 表头

        ImportRow row;
        row.line = lineNo;
        row.absent = false;
        row.score = 0;

        if (fields.size() == 3)
        {
            if (defaultExamId.empty())
                return Result::fail(
                    lineError(lineNo, "3 列文件必须指定默认考试编号"));
            row.studentId = fields[0];
            row.examId = defaultExamId;
            row.subjectId = fields[1];
            std::string scoreToken = fields[2];
            if (scoreToken == "缺考" || scoreToken == "absent")
                row.absent = true;
            else if (!parseScore(scoreToken, row.score))
                return Result::fail(
                    lineError(lineNo, "分数非法（应为 0-100 整数或缺考）"));
        }
        else if (fields.size() == 4 || fields.size() == 5)
        {
            row.studentId = fields[0];
            row.examId = fields[1];
            row.subjectId = fields[2];

            if (fields.size() == 5 && !fields[4].empty())
            {
                std::string status = toLowerAscii(fields[4]);
                if (status == "normal" || status == "正常")
                {
                    if (!parseScore(fields[3], row.score))
                        return Result::fail(
                            lineError(lineNo, "分数非法（应为 0-100 整数）"));
                }
                else if (status == "absent" || status == "缺考")
                {
                    row.absent = true;
                }
                else
                {
                    return Result::fail(
                        lineError(lineNo, "状态非法（应为 normal/absent）"));
                }
            }
            else
            {
                std::string scoreToken = fields[3];
                if (scoreToken == "缺考" || scoreToken == "absent")
                    row.absent = true;
                else if (!parseScore(scoreToken, row.score))
                    return Result::fail(
                        lineError(lineNo, "分数非法（应为 0-100 整数或缺考）"));
            }
        }
        else
        {
            return Result::fail(
                lineError(lineNo, "列数非法（需要 3-5 列，用制表符或逗号分隔）"));
        }

        std::string key = row.studentId + "\t" + row.examId + "\t" +
                          row.subjectId;
        if (seenKeys.find(key) != seenKeys.end())
            return Result::fail(lineError(lineNo, "同一学生/考试/科目在文件中重复"));
        seenKeys.insert(key);

        rows.push_back(row);
    }

    if (rows.empty())
        return Result::fail("导入文件没有可用的数据行");

    // 整批先校验，再逐条落盘；任何一条失败都回滚到导入前状态。
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const ImportRow &row = rows[i];
        const Student *student = repo_.findStudent(row.studentId);
        if (student == 0)
            return Result::fail(lineError(row.line, "学号不存在：" + row.studentId));
        if (repo_.findExam(row.examId) == 0)
            return Result::fail(lineError(row.line, "考试不存在：" + row.examId));
        if (repo_.findSubject(row.subjectId) == 0)
            return Result::fail(lineError(row.line, "科目不存在：" + row.subjectId));
        if (!repo_.findExam(row.examId)->includesSubject(row.subjectId))
            return Result::fail(lineError(row.line, "科目不属于该考试"));
        if (!actor.isAdmin())
        {
            const Teacher *teacher = repo_.findTeacher(actor.linkId);
            if (teacher == 0 || !teacher->teaches(student->getClassId()))
                return Result::fail(
                    lineError(row.line, "越权：该学生不在您任教的班级"));
        }
    }

    RepositoryData snapshot = repo_.data();
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const ImportRow &row = rows[i];
        const Student *student = repo_.findStudent(row.studentId);
        Result result = row.absent
                            ? grades_.setAbsent(actor, student->getClassId(),
                                                row.examId, row.studentId,
                                                row.subjectId, true)
                            : grades_.setScore(actor, student->getClassId(),
                                               row.examId, row.studentId,
                                               row.subjectId, row.score);
        if (!result.success)
        {
            repo_.data() = snapshot;
            std::string restoreError;
            repo_.save(restoreError);
            logEvent(actor, "批量导入", path, "失败", result.message);
            return Result::fail(lineError(row.line, result.message));
        }
    }

    importedCount = static_cast<int>(rows.size());
    std::ostringstream oss;
    oss << "批量导入完成：成功 " << importedCount << " 行";
    report = oss.str();
    logEvent(actor, "批量导入", path, "成功", report);
    return Result::ok(report);
}

} // namespace gradehub
