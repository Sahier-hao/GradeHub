// ============================================================
//  FileIO.cpp
// ============================================================

#include "FileIO.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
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
#ifdef _MSC_VER
    FILE *fp = 0;
    if (_wfopen_s(&fp, wide.c_str(), mode) != 0)
        return 0;
    return fp;
#else
    return _wfopen(wide.c_str(), mode);
#endif
}

std::string wideToUtf8(const wchar_t *text)
{
    if (text == 0 || text[0] == L'\0')
        return std::string();
    int len = WideCharToMultiByte(CP_UTF8, 0, text, -1, 0, 0, 0, 0);
    if (len <= 0)
        return std::string();
    std::vector<char> buffer(static_cast<size_t>(len));
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &buffer[0], len, 0, 0);
    return std::string(&buffer[0]);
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

bool appendFile(const std::string &path, const std::string &content,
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
    FILE *fp = openFile(path, L"ab");
#else
    FILE *fp = openFile(path, "ab");
#endif
    if (fp == 0)
    {
        error = "无法打开文件追加: " + path;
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
        error = "追加写入文件失败: " + path;
        return false;
    }
    return true;
}

bool listFiles(const std::string &dir, const std::string &suffix,
               std::vector<std::string> &out, std::string &error)
{
    out.clear();
    error.clear();
    if (!isDirectory(dir))
        return true;

#ifdef _WIN32
    std::wstring wideDir = utf8ToWide(dir);
    std::wstring pattern = wideDir + L"\\*";
    WIN32_FIND_DATAW data;
    HANDLE handle = FindFirstFileW(pattern.c_str(), &data);
    if (handle == INVALID_HANDLE_VALUE)
    {
        error = "无法列出目录: " + dir;
        return false;
    }
    while (true)
    {
        bool isDir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!isDir)
        {
            std::string name = wideToUtf8(data.cFileName);
            bool match = true;
            if (!suffix.empty())
            {
                match = name.size() >= suffix.size() &&
                        name.compare(name.size() - suffix.size(),
                                     suffix.size(), suffix) == 0;
            }
            if (match)
                out.push_back(dir + "/" + name);
        }
        if (FindNextFileW(handle, &data) == 0)
            break;
    }
    FindClose(handle);
#else
    DIR *handle = opendir(dir.c_str());
    if (handle == 0)
    {
        error = "无法列出目录: " + dir;
        return false;
    }
    struct dirent *entry = 0;
    while ((entry = readdir(handle)) != 0)
    {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;
        bool match = true;
        if (!suffix.empty())
        {
            match = name.size() >= suffix.size() &&
                    name.compare(name.size() - suffix.size(), suffix.size(),
                                 suffix) == 0;
        }
        if (match)
        {
            std::string path = dir + "/" + name;
            if (!isDirectory(path))
                out.push_back(path);
        }
    }
    closedir(handle);
#endif

    std::sort(out.begin(), out.end());
    return true;
}

bool listDirectories(const std::string &dir, std::vector<std::string> &out,
                     std::string &error)
{
    out.clear();
    error.clear();
    if (!isDirectory(dir))
        return true;

#ifdef _WIN32
    std::wstring wideDir = utf8ToWide(dir);
    std::wstring pattern = wideDir + L"\\*";
    WIN32_FIND_DATAW data;
    HANDLE handle = FindFirstFileW(pattern.c_str(), &data);
    if (handle == INVALID_HANDLE_VALUE)
    {
        error = "无法列出目录: " + dir;
        return false;
    }
    while (true)
    {
        bool isDir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (isDir)
        {
            std::string name = wideToUtf8(data.cFileName);
            if (name != "." && name != "..")
                out.push_back(dir + "/" + name);
        }
        if (FindNextFileW(handle, &data) == 0)
            break;
    }
    FindClose(handle);
#else
    DIR *handle = opendir(dir.c_str());
    if (handle == 0)
    {
        error = "无法列出目录: " + dir;
        return false;
    }
    struct dirent *entry = 0;
    while ((entry = readdir(handle)) != 0)
    {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;
        std::string path = dir + "/" + name;
        if (isDirectory(path))
            out.push_back(path);
    }
    closedir(handle);
#endif

    std::sort(out.begin(), out.end());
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

bool openInBrowser(const std::string &path)
{
    if (path.empty())
        return false;
#ifdef _WIN32
    std::wstring wide = utf8ToWide(path);
    if (wide.empty())
        return false;

    // 转为规范绝对路径，避免相对路径或正斜杠导致 cmd /c start 定位失败。
    DWORD needed = GetFullPathNameW(wide.c_str(), 0, 0, 0);
    std::wstring target = wide;
    if (needed > 0)
    {
        std::vector<wchar_t> buf(static_cast<size_t>(needed) + 1);
        DWORD written = GetFullPathNameW(wide.c_str(), needed, &buf[0], 0);
        if (written > 0 && written < needed)
            target = std::wstring(&buf[0]);
    }

    std::wstring command = L"cmd.exe /c start \"\" \"" + target + L"\"";
    std::vector<wchar_t> mutableCmd(command.begin(), command.end());
    mutableCmd.push_back(L'\0');

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    BOOL ok = CreateProcessW(0, &mutableCmd[0], 0, 0, FALSE, CREATE_NO_WINDOW,
                             0, 0, &si, &pi);
    if (!ok)
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#elif defined(__APPLE__)
    std::string cmd = "open \"" + path + "\" >/dev/null 2>&1 &";
    return std::system(cmd.c_str()) == 0;
#else
    std::string cmd = "xdg-open \"" + path + "\" >/dev/null 2>&1 &";
    return std::system(cmd.c_str()) == 0;
#endif
}

bool openInNotepad(const std::string &path)
{
    if (path.empty())
        return false;
#ifdef _WIN32
    std::wstring wide = utf8ToWide(path);
    if (wide.empty())
        return false;

    DWORD needed = GetFullPathNameW(wide.c_str(), 0, 0, 0);
    std::wstring target = wide;
    if (needed > 0)
    {
        std::vector<wchar_t> buf(static_cast<size_t>(needed) + 1);
        DWORD written = GetFullPathNameW(wide.c_str(), needed, &buf[0], 0);
        if (written > 0 && written < needed)
            target = std::wstring(&buf[0]);
    }

    std::wstring command = L"notepad.exe \"" + target + L"\"";
    std::vector<wchar_t> mutableCmd(command.begin(), command.end());
    mutableCmd.push_back(L'\0');

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    BOOL ok = CreateProcessW(0, &mutableCmd[0], 0, 0, FALSE, 0, 0, 0, &si,
                             &pi);
    if (!ok)
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    (void)path;
    return false;
#endif
}

} // namespace fileio
} // namespace gradehub
