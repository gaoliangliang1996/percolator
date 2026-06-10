// percolator/include/common/errors.h
#pragma once
#include "types.h"
#include <string>

namespace percolator {

class PercolatorError : public std::exception {
public:
    PercolatorError(ErrorCode code, const std::string& message)
        : code_(code), message_(message) {}
    
    const char* what() const noexcept override {
        return message_.c_str();
    }
    
    ErrorCode GetCode() const { return code_; }
    const std::string& GetMessage() const { return message_; }
    
private:
    ErrorCode code_;
    std::string message_;
};

#define THROW_ERROR(code, msg) throw PercolatorError(code, msg)
#define RETURN_IF_ERROR(expr) \
    do { \
        auto result = (expr); \
        if (result.IsError()) { \
            return result; \
        } \
    } while(0)

} // namespace percolator