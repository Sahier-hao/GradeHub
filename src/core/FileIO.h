// ============================================================
//  FileIO.h
//  说明：跨平台 UTF-8 文件与目录工具。Windows 下使用宽字符 API，
//        保证含中文的绝对路径、报表文件名都能正常读写。
// ============================================================

#ifndef GRADEHUB_CORE_FILEIO_H
#define GRADEHUB_CORE_FILEIO_H

#include <string>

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

bool removeFile(const std::string &path);
bool renameFile(const std::string &from, const std::string &to);

} // namespace fileio
} // namespace gradehub

#endif // GRADEHUB_CORE_FILEIO_H
