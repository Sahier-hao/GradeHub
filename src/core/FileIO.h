// ============================================================
//  FileIO.h
//  说明：跨平台 UTF-8 文件与目录工具。Windows 下使用宽字符 API，
//        保证含中文的绝对路径、报表文件名都能正常读写。
// ============================================================

#ifndef GRADEHUB_CORE_FILEIO_H
#define GRADEHUB_CORE_FILEIO_H

#include <string>
#include <vector>

namespace gradehub
{
namespace fileio
{

bool pathExists(const std::string &path);
bool isDirectory(const std::string &path);

// 递归创建目录；已存在视为成功。
bool ensureDirectory(const std::string &dir, std::string &error);

// 文件不存在时返回 true 且 content 为空，便于“首次运行自动播种”。
bool readFile(const std::string &path, std::string &content, std::string &error);

// 自动创建父目录，再写入 UTF-8 内容。
bool writeFile(const std::string &path, const std::string &content,
               std::string &error);

// 自动创建父目录，再以追加方式写入 UTF-8 内容（操作日志使用）。
bool appendFile(const std::string &path, const std::string &content,
                std::string &error);

// 列出目录下指定后缀的文件，返回带目录的路径并按字典序排序。
// 目录不存在时返回 true 且 out 为空，方便“还没有日志”的首次运行。
bool listFiles(const std::string &dir, const std::string &suffix,
               std::vector<std::string> &out, std::string &error);

// 列出目录下的一级子目录（不含 . 和 ..），返回带父目录的路径并按字典序排序。
bool listDirectories(const std::string &dir, std::vector<std::string> &out,
                     std::string &error);

bool removeFile(const std::string &path);
bool renameFile(const std::string &from, const std::string &to);

// 使用系统默认浏览器或关联程序打开指定文件（报表预览用）。
bool openInBrowser(const std::string &path);

// 用记事本打开文本模板；直接启动 notepad.exe，避免 cmd start 的关联路径问题。
bool openInNotepad(const std::string &path);

} // namespace fileio
} // namespace gradehub

#endif // GRADEHUB_CORE_FILEIO_H
