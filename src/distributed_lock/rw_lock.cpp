// src/distributed_lock/rw_lock.cpp
#include "../../include/distributed_lock/rw_lock.h"
#include "../../include/common/timestamp.h"
#include <iostream>

namespace percolator {

ReadWriteLock::ReadWriteLock(const std::string& resource_id,
                             std::shared_ptr<StorageInterface> storage)
    : resource_id_(resource_id), storage_(storage) {
    std::cout << "[RWLock] Created for resource: " << resource_id << std::endl;
}

std::string ReadWriteLock::MakeLockKey() const {
    return "rwlock:" + resource_id_;
}

bool ReadWriteLock::IsWriteLockExpired() const {
    if (write_owner_.empty()) return true;
    auto now = TimestampOracle::GetInstance().GetPhysicalTime();
    return now > write_expire_at_;
}

// IDistributedLock 接口实现
Result<bool> ReadWriteLock::Lock(const std::string& owner_id, int64_t ttl_ms) {
    // 默认使用写锁
    return LockWrite(owner_id, ttl_ms);
}

Result<bool> ReadWriteLock::TryLock(const std::string& owner_id, int64_t ttl_ms, int timeout_ms) {
    // 简化实现：尝试获取写锁
    return LockWrite(owner_id, ttl_ms);
}

Result<bool> ReadWriteLock::Unlock(const std::string& owner_id) {
    // 尝试释放写锁
    if (write_owner_ == owner_id) {
        return UnlockWrite(owner_id);
    }
    // 尝试释放读锁
    return UnlockRead(owner_id);
}

Result<bool> ReadWriteLock::Renew(const std::string& owner_id, int64_t ttl_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (write_owner_ == owner_id) {
        write_expire_at_ = TimestampOracle::GetInstance().GetPhysicalTime() + ttl_ms;
        return Result<bool>(true);
    }
    
    auto it = read_locks_.find(owner_id);
    if (it != read_locks_.end()) {
        it->second.expire_at = TimestampOracle::GetInstance().GetPhysicalTime() + ttl_ms;
        return Result<bool>(true);
    }
    
    return Result<bool>(ErrorCode::INVALID_STATE, "Not lock owner");
}

bool ReadWriteLock::IsLocked() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !read_locks_.empty() || (!write_owner_.empty() && !IsWriteLockExpired());
}

std::string ReadWriteLock::GetLockOwner() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!write_owner_.empty() && !IsWriteLockExpired()) {
        return write_owner_;
    }
    if (!read_locks_.empty()) {
        return read_locks_.begin()->second.owner_id;
    }
    return "";
}

Result<bool> ReadWriteLock::ForceUnlock() {
    std::lock_guard<std::mutex> lock(mutex_);
    read_locks_.clear();
    write_owner_.clear();
    write_expire_at_ = 0;
    return Result<bool>(true);
}

// 读锁方法
Result<bool> ReadWriteLock::LockRead(const std::string& owner_id, int64_t ttl_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!CanAcquireReadLock()) {
        return Result<bool>(false);
    }
    
    ReadLockInfo info;
    info.owner_id = owner_id;
    info.acquired_at = TimestampOracle::GetInstance().GetPhysicalTime();
    info.expire_at = info.acquired_at + ttl_ms;
    read_locks_[owner_id] = info;
    
    std::cout << "[RWLock] Read lock acquired by " << owner_id 
              << " (total readers=" << read_locks_.size() << ")" << std::endl;
    return Result<bool>(true);
}

Result<bool> ReadWriteLock::UnlockRead(const std::string& owner_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = read_locks_.find(owner_id);
    if (it == read_locks_.end()) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Not read lock owner");
    }
    
    read_locks_.erase(it);
    std::cout << "[RWLock] Read lock released by " << owner_id 
              << " (remaining readers=" << read_locks_.size() << ")" << std::endl;
    return Result<bool>(true);
}

// 写锁方法
Result<bool> ReadWriteLock::LockWrite(const std::string& owner_id, int64_t ttl_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!CanAcquireWriteLock()) {
        return Result<bool>(false);
    }
    
    write_owner_ = owner_id;
    write_expire_at_ = TimestampOracle::GetInstance().GetPhysicalTime() + ttl_ms;
    
    std::cout << "[RWLock] Write lock acquired by " << owner_id << std::endl;
    return Result<bool>(true);
}

Result<bool> ReadWriteLock::UnlockWrite(const std::string& owner_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (write_owner_ != owner_id) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Not write lock owner");
    }
    
    write_owner_.clear();
    write_expire_at_ = 0;
    
    std::cout << "[RWLock] Write lock released by " << owner_id << std::endl;
    return Result<bool>(true);
}

int ReadWriteLock::GetReadLockCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return read_locks_.size();
}

bool ReadWriteLock::IsWriteLocked() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !write_owner_.empty() && !IsWriteLockExpired();
}

std::string ReadWriteLock::GetWriteLockOwner() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (IsWriteLockExpired()) {
        return "";
    }
    return write_owner_;
}

bool ReadWriteLock::CanAcquireReadLock() const {
    // 没有写锁或写锁已过期时可以获取读锁
    return write_owner_.empty() || IsWriteLockExpired();
}

bool ReadWriteLock::CanAcquireWriteLock() const {
    // 没有读锁和写锁时可以获取写锁
    return read_locks_.empty() && (write_owner_.empty() || IsWriteLockExpired());
}

} // namespace percolator