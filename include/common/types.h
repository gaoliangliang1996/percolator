// percolator/include/common/types.h
#pragma once
#include <string>
#include <cstdint>
#include <memory>

namespace percolator {

// 版本号/时间戳类型
using Timestamp = uint64_t;

// 事务 ID
using TransactionId = std::string;

// 节点 ID
using NodeId = std::string;

// 资源 ID
using ResourceId = std::string;

// 租约 ID
using LeaseId = uint64_t;

// 错误码
enum class ErrorCode : uint8_t {
    OK = 0,
    NOT_FOUND = 1,
    CONFLICT = 2,
    LOCK_FAILED = 3,
    TIMEOUT = 4,
    INVALID_STATE = 5,
    IO_ERROR = 6,
    TRANSACTION_ABORTED = 7,
    TRANSACTION_NOT_FOUND = 8
};

// 结果包装器
template<typename T>
struct Result {
    ErrorCode code;
    T value;
    std::string error_message;
    
    Result() : code(ErrorCode::OK) {}
    Result(T v) : code(ErrorCode::OK), value(v) {}
    Result(ErrorCode c, const std::string& msg) : code(c), error_message(msg) {}
    
    bool IsOk() const { return code == ErrorCode::OK; }
    bool IsError() const { return code != ErrorCode::OK; }
};

} // namespace percolator