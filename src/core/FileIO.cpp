// ============================================================
//  FileIO.cpp
// ============================================================

#include "FileIO.h"

#include <cerrno>
#include <cstdio>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

namespace gradehub
{
namespace fileio
{

namespace
{

#ifdef _WIN32

std::wstring utf8ToWide(const std::string &text)
{
    if (text.empty())
        return std::wstring();
    int len = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, 0, 0);
    if (len <= 0)
        return std::wstring();
    std::vector<wchar_t> buffer(static_cast<size_t>(len));
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &buffer[0], len);
    return std::wstring(&buffer[0]);
}

FILE *openFile(const std::string &path, const wchar_t *mode)
{
    std::wstring wide = utf8ToWide(path);
    return _wfopen(wide.c_str(), mode);
}

bool makeOneDirectory(const std::string &path)
{
    std::wstring wide = utf8ToWide(path);
    if (CreateDirectoryW(wide.c_str(), 0))
        return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

#else

FILE *openFile(const std::string &path, const char *mode)
{
    return fopen(path.c_str(), mode);
}

bool makeOneDirectory(const std::string &path)
{
    return mkdir(path.c_str(), 0777) == 0 || errno == EEXIST;
}

#endif

} // namespace

bool pathExists(const std::string &path)
{
#ifdef _WIN32
    std::wstring wide = utf8ToWide(path);
    return GetFileAttributesW(wide.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return stat(path.c_str(), &st) == 0;
#endif
}

bool isDirectory(const std::string &path)
{
#ifdef _WIN32
    std::wstring wide = utf8ToWide(path);
    DWORD attrs = GetFileAttributesW(wide.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES &&
           (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

bool ensureDirectory(const std::string &dir, std::string &error)
{
    error.clear();
    if (dir.empty() || dir == ".")
        return true;
    if (isDirectory(dir))
        return true;
    if (pathExists(dir))
    {
        error = dir + " 已存在但不是目录";
        return false;
    }

    size_t pos = dir.find_last_of("/\\");
    if (pos != std::string::npos && pos > 0)
    {
        std::string parent = dir.substr(0, pos);
        bool driveOnly = parent.size() == 2 && parent[1] == ':';
        if (!driveOnly && !ensureDirectory(parent, error))
            return false;
    }

    if (!makeOneDirectory(dir))
    {
        error = "无法创建目录: " + dir;
        return false;
    }
    return true;
}

bool readFile(const std::string &path, std::string &content, std::string &error)
{
    error.clear();
    content.clear();
    if (!pathExists(path))
        return true;

#ifdef _WIN32
    FILE *fp = openFile(path, L"rb");
#else
    FILE *fp = openFile(path, "rb");
#endif
    if (fp == 0)
    {
        error = "无法打开文件读取: " + path;
        return false;
    }

    char buffer[4096];
    size_t n = 0;
    while ((n = fread(buffer, 1, sizeof(buffer), fp)) > 0)
        content.append(buffer, n);
    bool ok = ferror(fp) == 0;
    fclose(fp);
    if (!ok)
    {
        error = "读取文件失败: " + path;
        return false;
    }
    return true;
}

bool writeFile(const std::string &path, const std::string &content,
               std::string &error)
{
    error.clear();
    size_t pos = path.find_last_of("/\\");
    if (pos != std::string::npos && pos > 0)
    {
        std::string parent = path.substr(0, pos);
        if (!ensureDirectory(parent, error))
            return false;
    }

#ifdef _WIN32
    FILE *fp = openFile(path, L"wb");
#else
    FILE *fp = openFile(path, "wb");
#endif
    if (fp == 0)
    {
        error = "无法打开文件写入: " + path;
        return false;
    }

    size_t written = content.empty()
                         ? 0
                         : fwrite(content.data(), 1, content.size(), fp);
    bool ok = (written == content.size());
    if (fclose(fp) != 0)
        ok = false;
    if (!ok)
    {
        error = "写入文件失败: " + path;
        return false;
    }
    return true;
}

bool removeFile(const std::string &path)
{
#ifdef _WIN32
    std::wstring wide = utf8ToWide(path);
    return _wremove(wide.c_str()) == 0;
#else
    return std::remove(path.c_str()) == 0;
#endif
}

bool renameFile(const std::string &from, const std::string &to)
{
#ifdef _WIN32
    std::wstring wideFrom = utf8ToWide(from);
    std::wstring wideTo = utf8ToWide(to);
    // 原子替换目标文件；不要先删除目标，否则 rename 失败会直接丢文件。
    return MoveFileExW(wideFrom.c_str(), wideTo.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    // POSIX rename 本身就是原子替换。
    return std::rename(from.c_str(), to.c_str()) == 0;
#endif
}

} // namespace fileio
} // namespace gradehub
