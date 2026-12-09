// ============================================================
//  TextDataStore.h
//  说明：UTF-8 制表符分隔文本存储。每个实体一个文件，便于组内分工和
//        人工检查。读取兼容旧版 4 列成绩记录（无状态列，按正常成绩处理）。
// ============================================================

#ifndef GRADEHUB_STORAGE_TEXTDATASTORE_H
#define GRADEHUB_STORAGE_TEXTDATASTORE_H

#include <string>
#include <vector>

#include "IDataStore.h"

namespace gradehub
{

class TextDataStore : public IDataStore
{
public:
    explicit TextDataStore(const std::string &dataDir);

    virtual bool load(RepositoryData &data, std::string &error);
    virtual bool save(const RepositoryData &data, std::string &error);

    const std::string &getDataDir() const { return dataDir_; }

    // 递归创建目录；Windows 下使用宽字符 API，支持中文绝对路径。
    static bool ensureDirectory(const std::string &dir, std::string &error);

private:
    bool loadClasses(RepositoryData &data, std::string &error) const;
    bool loadStudents(RepositoryData &data, std::string &error) const;
    bool loadTeachers(RepositoryData &data, std::string &error) const;
    bool loadSubjects(RepositoryData &data, std::string &error) const;
    bool loadExams(RepositoryData &data, std::string &error) const;
    bool loadAccounts(RepositoryData &data, std::string &error) const;
    bool loadScores(RepositoryData &data, std::string &error) const;

    std::string pathOf(const std::string &fileName) const;
    bool readLines(const std::string &fileName, std::vector<std::string> &lines,
                   std::string &error) const;

    std::string dataDir_;
};

} // namespace gradehub

#endif // GRADEHUB_STORAGE_TEXTDATASTORE_H
