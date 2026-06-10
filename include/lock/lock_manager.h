// percolator/include/lock/lock_manager.h
#pragma once
#include "lock_info.h"
#include <map>
#include <mutex>
#include <memory>

namespace percolator {

// 锁管理器 (底层)
class LockManager {
public:
    LockManager() = default;
    ~LockManager() = default;
    
    Result<bool> AddLock(const LockInfo& lock);
    Result<bool> RemoveLock(const std::string& key, Timestamp start_ts);
    Result<LockInfo> GetLock(const std::string& key);
    Result<int> RemoveLocksForTransaction(Timestamp start_ts);
    Result<int> CleanupExpiredLocks();
    
    size_t GetLockCount() const;
    std::map<std::string, LockInfo> GetAllLocks() const;
    
private:
    mutable std::mutex mutex_;
    std::map<std::string, LockInfo> locks_;
};

} // namespace percolator