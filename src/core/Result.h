// ============================================================
//  Result.h
//  说明：服务层统一返回值。业务失败不抛异常，而是把“是否成功 + 原因”
//        带回界面层，便于控制台提示和验收测试断言。
// ============================================================

#ifndef GRADEHUB_CORE_RESULT_H
#define GRADEHUB_CORE_RESULT_H

#include <string>

namespace gradehub
{

struct Result
{
    bool success;
    std::string message;

    Result(bool ok, const std::string &msg) : success(ok), message(msg) {}

    static Result ok(const std::string &msg = "")
    {
        return Result(true, msg);
    }

    static Result fail(const std::string &msg)
    {
        return Result(false, msg);
    }
};

} // namespace gradehub

#endif // GRADEHUB_CORE_RESULT_H
