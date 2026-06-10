// src/common/errors.cpp
#include "../../include/common/errors.h"

namespace percolator {

const char* ErrorCodeToString(ErrorCode code) {
    switch (code) {
        case ErrorCode::OK: return "OK";
        case ErrorCode::NOT_FOUND: return "NOT_FOUND";
        case ErrorCode::CONFLICT: return "CONFLICT";
        case ErrorCode::LOCK_FAILED: return "LOCK_FAILED";
        case ErrorCode::TIMEOUT: return "TIMEOUT";
        case ErrorCode::INVALID_STATE: return "INVALID_STATE";
        case ErrorCode::IO_ERROR: return "IO_ERROR";
        case ErrorCode::TRANSACTION_ABORTED: return "TRANSACTION_ABORTED";
        case ErrorCode::TRANSACTION_NOT_FOUND: return "TRANSACTION_NOT_FOUND";
        default: return "UNKNOWN";
    }
}

} // namespace percolator