// ============================================================
//  IDataStore.h
//  说明：持久化抽象接口。当前实现是 UTF-8 文本文件；组内若后续换成
//        其他介质，只需实现 load/save 两个入口，服务层不必改动。
// ============================================================

#ifndef GRADEHUB_STORAGE_IDATASTORE_H
#define GRADEHUB_STORAGE_IDATASTORE_H

#include <string>

#include "../model/Entities.h"

namespace gradehub
{

class IDataStore
{
public:
    virtual ~IDataStore() {}

    // 从介质读取一份完整数据；失败时 error 写明文件和行号。
    virtual bool load(RepositoryData &data, std::string &error) = 0;

    // 把一份完整数据写回介质；失败时 error 写明原因。
    virtual bool save(const RepositoryData &data, std::string &error) = 0;
};

} // namespace gradehub

#endif // GRADEHUB_STORAGE_IDATASTORE_H
