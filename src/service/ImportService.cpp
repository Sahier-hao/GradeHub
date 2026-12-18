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

bool isScorePlaceholder(const std::string &text)
{
    std::string value = trimText(text);
    return value == "请填分数" || value == "填分数" ||
           value == "请在此填分数" || value == "【请填分数】" ||
           value == "【请在此填分数】" || value == "（请填分数）" ||
           value == "(请填分数)" || value == "（请在此填分数）" ||
           value == "(请在此填分数)";
}

bool isStatusPlaceholder(const std::string &text)
{
    std::string value = trimText(text);
    return value == "可留空" || value == "【可留空】" ||
           value == "（可留空）" || value == "(可留空)";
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
                    lineError(lineNo, "3 列文件必须指定默认学期编号"));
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
            return Result::fail(lineError(lineNo, "同一学生/学期/科目在文件中重复"));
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
            return Result::fail(lineError(row.line, "学期不存在：" + row.examId));
        if (repo_.findSubject(row.subjectId) == 0)
            return Result::fail(lineError(row.line, "科目不存在：" + row.subjectId));
        if (!repo_.findExam(row.examId)->includesSubject(row.subjectId))
            return Result::fail(lineError(row.line, "科目不属于该学期"));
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

Result ImportService::previewCourseScores(const SessionUser &actor,
                                           const std::string &classId,
                                           const std::string &subjectId,
                                           const std::string &path,
                                           std::vector<CourseImportRow> &out) const
{
    out.clear();
    if (!actor.isAdmin() && !actor.isTeacher())
        return Result::fail("越权：仅教师或管理员可以批量导入成绩");
    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在：" + classId);
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("课程不存在：" + subjectId);
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (exam == 0)
        return Result::fail("该课程尚未分配到学期：" + subjectId);
    if (!actor.isAdmin())
    {
        const Teacher *teacher = repo_.findTeacher(actor.linkId);
        if (teacher == 0 || !teacher->teaches(classId))
            return Result::fail("越权：不能导入未任教班级的成绩");
    }
    if (!fileio::pathExists(path))
        return Result::fail("导入文件不存在：" + path);

    std::string content;
    std::string error;
    if (!fileio::readFile(path, content, error))
        return Result::fail("导入文件读取失败：" + error);
    if (hasUtf8Bom(content))
        content = content.substr(3);

    std::set<std::string> seenStudents;
    int skippedRows = 0;
    bool hasHeader = false;
    int idxStudent = 0;
    int idxName = -1;
    int idxScore = -1;
    int idxStatus = -1;
    std::istringstream input(content);
    std::string line;
    int lineNo = 0;
    while (std::getline(input, line))
    {
        ++lineNo;
        std::string trimmed = trimText(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;

        std::string studentId;
        std::string studentName;
        std::string scoreToken;
        std::string statusToken;
        bool colonFormat = false;

        // 模板的一行格式：学号 姓名：成绩，冒号后可直接填成绩或缺考。
        size_t asciiColon = trimmed.find(':');
        size_t cnColon = trimmed.find("：");
        size_t colonPos = std::string::npos;
        size_t colonLen = 1;
        if (asciiColon != std::string::npos &&
            (cnColon == std::string::npos || asciiColon < cnColon))
        {
            colonPos = asciiColon;
            colonLen = 1;
        }
        else if (cnColon != std::string::npos)
        {
            colonPos = cnColon;
            colonLen = 3;
        }
        if (colonPos != std::string::npos)
        {
            std::string left = trimText(trimmed.substr(0, colonPos));
            scoreToken = trimText(trimmed.substr(colonPos + colonLen));
            size_t sep = left.find_first_of(" \t");
            if (sep == std::string::npos)
                studentId = left;
            else
            {
                studentId = trimText(left.substr(0, sep));
                studentName = trimText(left.substr(sep + 1));
            }
            colonFormat = true;
        }

        if (!colonFormat)
        {
            char delimiter =
                trimmed.find('\t') != std::string::npos ? '\t' : ',';
            std::vector<std::string> raw = splitLine(trimmed, delimiter);
            std::vector<std::string> fields;
            for (size_t i = 0; i < raw.size(); ++i)
                fields.push_back(trimText(raw[i]));

            if (fields.empty())
                continue;

            // 有表头时按列名识别，列顺序可以调整；无表头时按列位置读取。
            bool isHeader = false;
            for (size_t i = 0; i < fields.size(); ++i)
            {
                if (fields[i] == "学号" ||
                    toLowerAscii(fields[i]) == "studentid")
                {
                    isHeader = true;
                    break;
                }
            }
            if (isHeader)
            {
                hasHeader = true;
                idxStudent = -1;
                idxName = -1;
                idxScore = -1;
                idxStatus = -1;
                for (size_t i = 0; i < fields.size(); ++i)
                {
                    std::string lower = toLowerAscii(fields[i]);
                    if (fields[i] == "学号" || lower == "studentid")
                        idxStudent = static_cast<int>(i);
                    else if (fields[i] == "姓名" || lower == "name")
                        idxName = static_cast<int>(i);
                    else if (fields[i] == "分数" || fields[i] == "成绩" ||
                             lower == "score")
                        idxScore = static_cast<int>(i);
                    else if (fields[i] == "状态" || lower == "status")
                        idxStatus = static_cast<int>(i);
                }
                if (idxStudent < 0 || idxScore < 0)
                    return Result::fail(
                        lineError(lineNo, "表头必须包含“学号”和“分数”列"));
                continue;
            }

            if (!hasHeader && (fields.size() < 2 || fields.size() > 5))
                return Result::fail(lineError(
                    lineNo, "列数非法（需要 2-5 列：学号 分数 [状态]）"));

            if (hasHeader)
            {
                if (idxStudent >= static_cast<int>(fields.size()) ||
                    idxScore >= static_cast<int>(fields.size()))
                    return Result::fail(
                        lineError(lineNo, "列数与表头不一致"));
                studentId = fields[static_cast<size_t>(idxStudent)];
                scoreToken = fields[static_cast<size_t>(idxScore)];
                if (idxName >= 0 && idxName < static_cast<int>(fields.size()))
                    studentName = fields[static_cast<size_t>(idxName)];
                if (idxStatus >= 0 && idxStatus < static_cast<int>(fields.size()))
                    statusToken = fields[static_cast<size_t>(idxStatus)];
            }
            else if (fields.size() == 2)
            {
                studentId = fields[0];
                scoreToken = fields[1];
            }
            else if (fields.size() == 3)
            {
                studentId = fields[0];
                scoreToken = fields[1];
                statusToken = fields[2];
            }
            else
            {
                studentId = fields[0];
                studentName = fields[1];
                scoreToken = fields[2];
                statusToken = fields[3];
            }
        }

        // 模板中的占位文字视为未填写。
        if (isScorePlaceholder(scoreToken))
            scoreToken.clear();
        if (isStatusPlaceholder(statusToken))
            statusToken.clear();
        // 整行未填写（分数和状态都为空）时跳过。
        if (scoreToken.empty() && statusToken.empty())
        {
            ++skippedRows;
            continue;
        }

        CourseImportRow row;
        row.line = lineNo;
        row.studentId = studentId;
        row.studentName = studentName;
        if (row.studentId.empty())
            return Result::fail(lineError(lineNo, "学号不能为空"));

        bool statusAbsent = false;
        if (!statusToken.empty())
        {
            std::string status = toLowerAscii(statusToken);
            if (status == "normal" || status == "正常")
            {
                if (!parseScore(scoreToken, row.score))
                    return Result::fail(
                        lineError(lineNo, "分数非法（应为 0-100 整数）"));
            }
            else if (status == "absent" || status == "缺考")
            {
                statusAbsent = true;
            }
            else
            {
                int misplacedScore = 0;
                if (parseScore(status, misplacedScore))
                    return Result::fail(lineError(
                        lineNo,
                        "分数请填在“分数”列（原“请填分数”处），状态列不能填分数"));
                return Result::fail(
                    lineError(lineNo, "状态非法（应为 normal/absent）"));
            }
        }
        else if (scoreToken == "缺考" || scoreToken == "absent")
        {
            statusAbsent = true;
        }
        else if (!parseScore(scoreToken, row.score))
        {
            return Result::fail(
                lineError(lineNo, "分数非法（应为 0-100 整数或缺考）"));
        }
        row.absent = statusAbsent;

        if (seenStudents.find(row.studentId) != seenStudents.end())
            return Result::fail(lineError(lineNo, "同一学生在文件中重复"));
        seenStudents.insert(row.studentId);

        const Student *student = repo_.findStudent(row.studentId);
        if (student == 0)
            return Result::fail(
                lineError(row.line, "学号不存在：" + row.studentId));
        if (student->getClassId() != classId)
            return Result::fail(lineError(row.line, "该学生不属于所选班级"));
        if (!row.studentName.empty() && row.studentName != student->getName())
            return Result::fail(lineError(row.line, "姓名与学号不匹配"));
        row.studentName = student->getName();

        const ScoreRecord *current =
            repo_.findScore(row.studentId, exam->getId(), subjectId);
        row.hasCurrent = current != 0;
        row.currentNormal = current != 0 && current->isNormal();
        row.currentScore = row.currentNormal ? current->getScore() : 0;

        out.push_back(row);
    }

    if (out.empty())
    {
        if (skippedRows > 0)
            return Result::fail(
                "导入文件中没有已填写的成绩：请在每行冒号后填写成绩"
                "（缺考写“缺考”），按 Ctrl+S 保存后再导入");
        return Result::fail("导入文件没有可用的数据行");
    }
    return Result::ok();
}

Result ImportService::importCourseScores(const SessionUser &actor,
                                         const std::string &classId,
                                         const std::string &subjectId,
                                         const std::string &path,
                                         int &importedCount,
                                         std::string &report)
{
    importedCount = 0;
    report.clear();

    std::vector<CourseImportRow> rows;
    Result preview = previewCourseScores(actor, classId, subjectId, path, rows);
    if (!preview.success)
        return preview;

    const ClassGroup *cls = repo_.findClass(classId);
    const Subject *subject = repo_.findSubject(subjectId);
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (cls == 0 || subject == 0 || exam == 0)
        return Result::fail("班级、课程或学期数据异常");

    RepositoryData snapshot = repo_.data();
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const CourseImportRow &row = rows[i];
        Result result = row.absent
                            ? grades_.setAbsent(actor, classId, exam->getId(),
                                                row.studentId, subjectId, true)
                            : grades_.setScore(actor, classId, exam->getId(),
                                               row.studentId, subjectId,
                                               row.score);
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
    oss << "批量导入完成：成功 " << importedCount << " 行（" << cls->getName()
        << " / " << subject->getName() << "）";
    report = oss.str();
    logEvent(actor, "批量导入", path, "成功", report);
    return Result::ok(report);
}

Result ImportService::writeCourseImportTemplate(const SessionUser &actor,
                                                const std::string &classId,
                                                const std::string &subjectId,
                                                const std::string &path) const
{
    if (!actor.isAdmin() && !actor.isTeacher())
        return Result::fail("越权：仅教师或管理员可以生成导入模板");
    const ClassGroup *cls = repo_.findClass(classId);
    if (cls == 0)
        return Result::fail("班级不存在：" + classId);
    const Subject *subject = repo_.findSubject(subjectId);
    if (subject == 0)
        return Result::fail("课程不存在：" + subjectId);
    const Exam *exam = repo_.findExamForSubject(subjectId);
    if (exam == 0)
        return Result::fail("该课程尚未分配到学期：" + subjectId);
    if (!actor.isAdmin())
    {
        const Teacher *teacher = repo_.findTeacher(actor.linkId);
        if (teacher == 0 || !teacher->teaches(classId))
            return Result::fail("越权：不能为未任教班级生成模板");
    }

    std::ostringstream oss;
    oss << "# GradeHub 按课程批量导入模板\n"
        << "# 班级：" << cls->getName() << "\n"
        << "# 课程：" << subject->getName() << "    学期：" << exam->getName()
        << "\n"
        << "# 【重要】在每行冒号后直接填写 0-100 的成绩；缺考就写“缺考”。\n"
        << "# 不用改学号、姓名；不填的行会自动跳过。\n"
        << "# 示例：20260001 学生甲：81\n"
        << "# 填写完成后请按 Ctrl+S 保存文件，再回到程序选择 2 导入。\n"
        << "# 下面的当前成绩仅供参考，不需要填写，导入时会忽略。\n"
        << "# 当前成绩参考：\n";

    std::vector<const Student *> students = repo_.studentsOfClass(classId);
    for (size_t i = 0; i < students.size(); ++i)
    {
        const ScoreRecord *record = repo_.findScore(
            students[i]->getId(), exam->getId(), subjectId);
        std::string current = "未录入";
        if (record != 0)
            current = record->isNormal() ? std::to_string(record->getScore())
                                         : "缺考";
        oss << "#   " << students[i]->getId() << " " << students[i]->getName()
            << "：" << current << "\n";
    }

    for (size_t i = 0; i < students.size(); ++i)
        oss << students[i]->getId() << ' ' << students[i]->getName()
            << "：\n";

    std::string error;
    if (!fileio::writeFile(path, ensureUtf8Bom(oss.str()), error))
        return Result::fail("模板写入失败：" + error);
    return Result::ok("导入模板已生成: " + path);
}

} // namespace gradehub
