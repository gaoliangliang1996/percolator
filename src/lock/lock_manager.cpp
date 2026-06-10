// src/lock/lock_manager.cpp
#include "../../include/lock/lock_manager.h"
#include <iostream>

namespace percolator {

Result<bool> LockManager::AddLock(const LockInfo& lock) {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    
    auto it = locks_.find(lock.key);
    if (it != locks_.end()) {
        LockInfo& existing = it->second;
        
        // 相同事务的锁允许（可重入）
        if (existing.start_timestamp == lock.start_timestamp) {
            return Result<bool>(true);
        }
        
        // 检查锁是否过期
        if (!existing.IsExpired()) {
            return Result<bool>(ErrorCode::LOCK_FAILED, "Lock conflict");
        }
        
        // 过期锁，覆盖
        locks_.erase(it);
    }
    
    locks_[lock.key] = lock;
    return Result<bool>(true);
}

Result<bool> LockManager::RemoveLock(const std::string& key, Timestamp start_ts) {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    
    auto it = locks_.find(key);
    if (it == locks_.end()) {
        return Result<bool>(false);
    }
    
    if (it->second.start_timestamp == start_ts) {
        locks_.erase(it);
        return Result<bool>(true);
    }
    
    return Result<bool>(false);
}

Result<LockInfo> LockManager::GetLock(const std::string& key) {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    
    auto it = locks_.find(key);
    if (it == locks_.end()) {
        return Result<LockInfo>(ErrorCode::NOT_FOUND, "Lock not found");
    }
    
    return Result<LockInfo>(it->second);
}

Result<int> LockManager::RemoveLocksForTransaction(Timestamp start_ts) {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    
    int removed = 0;
    auto it = locks_.begin();
    while (it != locks_.end()) {
        if (it->second.start_timestamp == start_ts) {
            it = locks_.erase(it);
            removed++;
        } else {
            ++it;
        }
    }
    
    return Result<int>(removed);
}

Result<int> LockManager::CleanupExpiredLocks() {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    
    int cleaned = 0;
    auto it = locks_.begin();
    while (it != locks_.end()) {
        if (it->second.IsExpired()) {
            it = locks_.erase(it);
            cleaned++;
        } else {
            ++it;
        }
    }
    
    return Result<int>(cleaned);
}

size_t LockManager::GetLockCount() const {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    return locks_.size();
}

std::map<std::string, LockInfo> LockManager::GetAllLocks() const {
    std::lock_guard<std::mutex> lock_guard(mutex_);
    return locks_;
}

} // namespace percolator