// ============================================================
//  TextDataStore.cpp
//  说明：文本存储实现。文件读写交给 FileIO，Windows 下自动使用宽字符
//        API，中文路径与中文内容都不会因代码页截断。
// ============================================================

#include "TextDataStore.h"

#include "../core/FileIO.h"
#include "../core/TextUtil.h"
#include <sstream>

namespace gradehub
{

namespace
{

std::string trim(const std::string &s)
{
    size_t begin = 0;
    while (begin < s.size() &&
           (s[begin] == ' ' || s[begin] == '\t' ||
            s[begin] == '\r' || s[begin] == '\n'))
        ++begin;
    size_t end = s.size();
    while (end > begin &&
           (s[end - 1] == ' ' || s[end - 1] == '\t' ||
            s[end - 1] == '\r' || s[end - 1] == '\n'))
        --end;
    return s.substr(begin, end - begin);
}

std::vector<std::string> split(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::string current;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == sep)
        {
            out.push_back(current);
            current.clear();
        }
        else
        {
            current.push_back(s[i]);
        }
    }
    out.push_back(current);
    return out;
}

std::string join(const std::vector<std::string> &items, const std::string &sep)
{
    std::string out;
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (i > 0)
            out += sep;
        out += items[i];
    }
    return out;
}

bool parseInt(const std::string &text, int &value)
{
    std::istringstream iss(trim(text));
    int v = 0;
    if (!(iss >> v))
        return false;
    char extra = 0;
    if (iss >> extra)
        return false;
    value = v;
    return true;
}

std::string safeField(const std::string &text)
{
    std::string out = text;
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i] == '\t' || out[i] == '\n' || out[i] == '\r')
            out[i] = ' ';
    }
    return out;
}

} // namespace

TextDataStore::TextDataStore(const std::string &dataDir) : dataDir_(dataDir)
{
    if (dataDir_.empty())
        dataDir_ = "data";
}

std::string TextDataStore::pathOf(const std::string &fileName) const
{
    if (dataDir_.empty())
        return fileName;
    char last = dataDir_[dataDir_.size() - 1];
    if (last == '/' || last == '\\')
        return dataDir_ + fileName;
    return dataDir_ + "/" + fileName;
}

bool TextDataStore::ensureDirectory(const std::string &dir, std::string &error)
{
    return fileio::ensureDirectory(dir, error);
}

bool TextDataStore::readLines(const std::string &fileName,
                              std::vector<std::string> &lines,
                              std::string &error) const
{
    std::string content;
    if (!fileio::readFile(pathOf(fileName), content, error))
        return false;

    // 兼容记事本等编辑器保存的 UTF-8 with BOM。
    if (content.size() >= 3 &&
        static_cast<unsigned char>(content[0]) == 0xEF &&
        static_cast<unsigned char>(content[1]) == 0xBB &&
        static_cast<unsigned char>(content[2]) == 0xBF)
        content.erase(0, 3);

    lines.clear();
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line))
    {
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        lines.push_back(line);
    }
    return true;
}

bool TextDataStore::load(RepositoryData &data, std::string &error)
{
    error.clear();
    RepositoryData temp;

    // 区分“首次运行，所有文件都不存在”和“数据目录缺文件”。
    // 后者不能当成空数据加载，否则退出保存会把缺失内容永久写成空文件。
    const char *expected[7] = {"classes.txt", "students.txt", "teachers.txt",
                               "subjects.txt", "exams.txt", "accounts.txt",
                               "scores.txt"};
    int existing = 0;
    std::string missing;
    for (int i = 0; i < 7; ++i)
    {
        if (fileio::pathExists(pathOf(expected[i])))
            ++existing;
        else
            missing += std::string(i == 0 ? "" : "、") + expected[i];
    }
    if (existing == 0)
    {
        data = RepositoryData();
        return true;
    }
    if (existing < 7)
    {
        error = "数据文件不完整，缺少: " + missing +
                "。为避免把缺失当成空数据，已停止加载。";
        return false;
    }

    if (!loadClasses(temp, error) ||
        !loadStudents(temp, error) ||
        !loadTeachers(temp, error) ||
        !loadSubjects(temp, error) ||
        !loadExams(temp, error) ||
        !loadAccounts(temp, error) ||
        !loadScores(temp, error))
        return false;

    data = temp;
    return true;
}

bool TextDataStore::loadClasses(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("classes.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 4)
        {
            std::ostringstream oss;
            oss << "classes.txt 第 " << (i + 1) << " 行字段不足（需要 id/名称/年级/班主任编号）";
            error = oss.str();
            return false;
        }
        int grade = 0;
        if (!parseInt(f[2], grade))
        {
            std::ostringstream oss;
            oss << "classes.txt 第 " << (i + 1) << " 行年级不是整数";
            error = oss.str();
            return false;
        }
        data.classes.push_back(ClassGroup(trim(f[0]), trim(f[1]), grade, trim(f[3])));
    }
    return true;
}

bool TextDataStore::loadStudents(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("students.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 6)
        {
            std::ostringstream oss;
            oss << "students.txt 第 " << (i + 1)
                << " 行字段不足（需要 学号/姓名/性别/入学年份/班级/电话）";
            error = oss.str();
            return false;
        }
        int grade = 0;
        if (!parseInt(f[3], grade))
        {
            std::ostringstream oss;
            oss << "students.txt 第 " << (i + 1) << " 行入学年份不是整数";
            error = oss.str();
            return false;
        }
        data.students.push_back(Student(trim(f[0]), trim(f[1]), trim(f[2]),
                                        grade, trim(f[4]), trim(f[5])));
    }
    return true;
}

bool TextDataStore::loadTeachers(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("teachers.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 3)
        {
            std::ostringstream oss;
            oss << "teachers.txt 第 " << (i + 1) << " 行字段不足（需要 编号/姓名/班级列表）";
            error = oss.str();
            return false;
        }
        std::vector<std::string> classIds;
        std::vector<std::string> raw = split(f[2], ',');
        for (size_t k = 0; k < raw.size(); ++k)
        {
            std::string id = trim(raw[k]);
            if (!id.empty())
                classIds.push_back(id);
        }
        data.teachers.push_back(Teacher(trim(f[0]), trim(f[1]), classIds));
    }
    return true;
}

bool TextDataStore::loadSubjects(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("subjects.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 4)
        {
            std::ostringstream oss;
            oss << "subjects.txt 第 " << (i + 1)
                << " 行字段不足（需要 编号/名称/满分/及格线）";
            error = oss.str();
            return false;
        }
        int full = 0, pass = 0;
        if (!parseInt(f[2], full) || !parseInt(f[3], pass))
        {
            std::ostringstream oss;
            oss << "subjects.txt 第 " << (i + 1) << " 行满分或及格线不是整数";
            error = oss.str();
            return false;
        }
        // 旧版 4 列没有学分：按 1.0 读取，保证旧数据可直接升级。
        double credit = 1.0;
        if (f.size() >= 5 && !trim(f[4]).empty())
        {
            std::istringstream iss(trim(f[4]));
            double value = 0.0;
            char extra = 0;
            if (!(iss >> value) || (iss >> extra) || value <= 0.0)
            {
                std::ostringstream oss;
                oss << "subjects.txt 第 " << (i + 1) << " 行学分非法: " << f[4];
                error = oss.str();
                return false;
            }
            credit = value;
        }
        data.subjects.push_back(
            Subject(trim(f[0]), trim(f[1]), full, pass, credit));
    }
    return true;
}

bool TextDataStore::loadExams(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("exams.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 4)
        {
            std::ostringstream oss;
            oss << "exams.txt 第 " << (i + 1)
                << " 行字段不足（需要 编号/名称/日期/科目列表）";
            error = oss.str();
            return false;
        }
        std::vector<std::string> subjectIds;
        std::vector<std::string> raw = split(f[3], ',');
        for (size_t k = 0; k < raw.size(); ++k)
        {
            std::string id = trim(raw[k]);
            if (!id.empty())
                subjectIds.push_back(id);
        }
        data.exams.push_back(Exam(trim(f[0]), trim(f[1]), trim(f[2]), subjectIds));
    }
    return true;
}

bool TextDataStore::loadAccounts(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("accounts.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 5)
        {
            std::ostringstream oss;
            oss << "accounts.txt 第 " << (i + 1)
                << " 行字段不足（需要 账号/密码/角色/绑定编号/显示名[/启用位]）";
            error = oss.str();
            return false;
        }
        Role role = Role::Student;
        if (!roleFromToken(trim(f[2]), role))
        {
            std::ostringstream oss;
            oss << "accounts.txt 第 " << (i + 1) << " 行角色非法: " << f[2];
            error = oss.str();
            return false;
        }

        // 旧版 5 列没有启用位，读取时按“启用”处理，保证旧数据可直接升级。
        bool enabled = true;
        if (f.size() >= 6 && !trim(f[5]).empty())
        {
            std::string token = trim(f[5]);
            if (token == "1" || token == "true" || token == "enabled" ||
                token == "启用")
                enabled = true;
            else if (token == "0" || token == "false" || token == "disabled" ||
                     token == "禁用")
                enabled = false;
            else
            {
                std::ostringstream oss;
                oss << "accounts.txt 第 " << (i + 1) << " 行启用位非法: " << f[5];
                error = oss.str();
                return false;
            }
        }

        data.accounts.push_back(Account(trim(f[0]), f[1], role,
                                        trim(f[3]), trim(f[4]), enabled));
    }
    return true;
}

bool TextDataStore::loadScores(RepositoryData &data, std::string &error) const
{
    std::vector<std::string> lines;
    if (!readLines("scores.txt", lines, error))
        return false;

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> f = split(line, '\t');
        if (f.size() < 4)
        {
            std::ostringstream oss;
            oss << "scores.txt 第 " << (i + 1)
                << " 行字段不足（至少需要 学号/学期/科目/分数）";
            error = oss.str();
            return false;
        }

        // 先解析状态，再决定分数怎么读：缺考允许空分数或 -1。
        ScoreStatus status = ScoreStatus::Normal;
        if (f.size() >= 5 && !trim(f[4]).empty())
        {
            if (!scoreStatusFromToken(trim(f[4]), status))
            {
                std::ostringstream oss;
                oss << "scores.txt 第 " << (i + 1) << " 行状态非法: " << f[4];
                error = oss.str();
                return false;
            }
        }

        std::string scoreText = trim(f[3]);
        if (status == ScoreStatus::Absent)
        {
            data.scores.push_back(ScoreRecord::makeAbsent(trim(f[0]), trim(f[1]),
                                                          trim(f[2])));
            continue;
        }

        int score = 0;
        if (!parseInt(scoreText, score))
        {
            std::ostringstream oss;
            oss << "scores.txt 第 " << (i + 1) << " 行分数不是整数";
            error = oss.str();
            return false;
        }

        // 旧格式 4 列可能用 -1 表示缺考。
        if (score == -1 && f.size() == 4)
        {
            data.scores.push_back(ScoreRecord::makeAbsent(trim(f[0]), trim(f[1]),
                                                          trim(f[2])));
            continue;
        }

        if (score < 0 || score > 100)
        {
            std::ostringstream oss;
            oss << "scores.txt 第 " << (i + 1) << " 行正常成绩越界: " << score;
            error = oss.str();
            return false;
        }
        data.scores.push_back(ScoreRecord(trim(f[0]), trim(f[1]), trim(f[2]),
                                          score, status));
    }
    return true;
}

bool TextDataStore::save(const RepositoryData &data, std::string &error)
{
    error.clear();
    if (!fileio::ensureDirectory(dataDir_, error))
        return false;

    std::ostringstream classes;
    classes << utf8Bom() << "# GradeHub classes v1\n";
    for (size_t i = 0; i < data.classes.size(); ++i)
        classes << safeField(data.classes[i].getId()) << '\t'
                << safeField(data.classes[i].getName()) << '\t'
                << data.classes[i].getGrade() << '\t'
                << safeField(data.classes[i].getHeadTeacherId()) << '\n';

    std::ostringstream students;
    students << utf8Bom() << "# GradeHub students v1\n";
    for (size_t i = 0; i < data.students.size(); ++i)
        students << safeField(data.students[i].getId()) << '\t'
                 << safeField(data.students[i].getName()) << '\t'
                 << safeField(data.students[i].getGender()) << '\t'
                 << data.students[i].getGrade() << '\t'
                 << safeField(data.students[i].getClassId()) << '\t'
                 << safeField(data.students[i].getPhone()) << '\n';

    std::ostringstream teachers;
    teachers << utf8Bom() << "# GradeHub teachers v1\n";
    for (size_t i = 0; i < data.teachers.size(); ++i)
    {
        std::vector<std::string> classIds = data.teachers[i].getClassIds();
        teachers << safeField(data.teachers[i].getId()) << '\t'
                 << safeField(data.teachers[i].getName()) << '\t'
                 << safeField(join(classIds, ",")) << '\n';
    }

    std::ostringstream subjects;
    subjects << utf8Bom() << "# GradeHub subjects v2\n";
    for (size_t i = 0; i < data.subjects.size(); ++i)
        subjects << safeField(data.subjects[i].getId()) << '\t'
                 << safeField(data.subjects[i].getName()) << '\t'
                 << data.subjects[i].getFullMark() << '\t'
                 << data.subjects[i].getPassMark() << '\t'
                 << data.subjects[i].getCredit() << '\n';

    std::ostringstream exams;
    exams << utf8Bom() << "# GradeHub exams v1\n";
    for (size_t i = 0; i < data.exams.size(); ++i)
        exams << safeField(data.exams[i].getId()) << '\t'
              << safeField(data.exams[i].getName()) << '\t'
              << safeField(data.exams[i].getDate()) << '\t'
              << safeField(join(data.exams[i].getSubjectIds(), ",")) << '\n';

    std::ostringstream accounts;
    accounts << utf8Bom() << "# GradeHub accounts v2\n";
    for (size_t i = 0; i < data.accounts.size(); ++i)
        accounts << safeField(data.accounts[i].getUsername()) << '\t'
                 << safeField(data.accounts[i].getPassword()) << '\t'
                 << roleToToken(data.accounts[i].getRole()) << '\t'
                 << safeField(data.accounts[i].getLinkId()) << '\t'
                 << safeField(data.accounts[i].getDisplayName()) << '\t'
                 << (data.accounts[i].getEnabled() ? '1' : '0') << '\n';

    std::ostringstream scores;
    scores << utf8Bom() << "# GradeHub scores v1\n";
    for (size_t i = 0; i < data.scores.size(); ++i)
        scores << safeField(data.scores[i].getStudentId()) << '\t'
               << safeField(data.scores[i].getExamId()) << '\t'
               << safeField(data.scores[i].getSubjectId()) << '\t'
               << data.scores[i].getScore() << '\t'
               << scoreStatusToToken(data.scores[i].getStatus()) << '\n';

    const char *names[7] = {"classes.txt", "students.txt", "teachers.txt",
                            "subjects.txt", "exams.txt", "accounts.txt",
                            "scores.txt"};
    std::string contents[7];
    contents[0] = classes.str();
    contents[1] = students.str();
    contents[2] = teachers.str();
    contents[3] = subjects.str();
    contents[4] = exams.str();
    contents[5] = accounts.str();
    contents[6] = scores.str();

    // 先全部写临时文件，全部成功后再替换正式文件。
    std::vector<std::string> temps;
    for (int i = 0; i < 7; ++i)
    {
        std::string finalPath = pathOf(names[i]);
        std::string tempPath = finalPath + ".tmp";
        if (!fileio::writeFile(tempPath, contents[i], error))
        {
            for (size_t k = 0; k < temps.size(); ++k)
                fileio::removeFile(temps[k]);
            return false;
        }
        temps.push_back(tempPath);
    }

    for (int i = 0; i < 7; ++i)
    {
        std::string finalPath = pathOf(names[i]);
        // rename 内部是原子替换；这里不再先 remove，避免替换失败丢文件。
        if (!fileio::renameFile(temps[static_cast<size_t>(i)], finalPath))
        {
            error = "替换文件失败: " + finalPath;
            return false;
        }
    }
    return true;
}

} // namespace gradehub
