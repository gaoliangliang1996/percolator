// src/distributed_lock/mutex_lock.cpp
#include "../../include/distributed_lock/mutex_lock.h"
#include "../../include/common/timestamp.h"
#include <thread>
#include <chrono>
#include <iostream>

namespace percolator {

MutexLock::MutexLock(const std::string& resource_id,
                     std::shared_ptr<StorageInterface> storage)
    : resource_id_(resource_id), storage_(storage) {
    std::cout << "[MutexLock] Created for resource: " << resource_id_ << std::endl;
}

MutexLock::~MutexLock() {
    if (!current_holder_.owner_id.empty()) {
        ForceUnlock();
    }
}

std::string MutexLock::MakeLockKey() const {
    return "dist_lock:" + resource_id_;
}

Result<bool> MutexLock::Lock(const std::string& owner_id, int64_t ttl_ms) {
    auto start = std::chrono::steady_clock::now();
    int retry = 0;
    
    while (true) {
        auto result = TryLock(owner_id, ttl_ms, 0);
        if (result.IsOk() && result.value) {
            return Result<bool>(true);
        }
        
        retry++;
        if (retry > 100) {
            return Result<bool>(ErrorCode::TIMEOUT, "Lock timeout");
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start).count();
        if (elapsed > 30) {
            return Result<bool>(ErrorCode::TIMEOUT, "Lock acquisition timeout");
        }
    }
}

Result<bool> MutexLock::TryLock(const std::string& owner_id, int64_t ttl_ms, int timeout_ms) {
    auto start = std::chrono::steady_clock::now();
    
    while (true) {
        // 检查当前是否已持有锁
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (current_holder_.owner_id == owner_id && !current_holder_.IsExpired()) {
                current_holder_.reentrant_count++;
                return Result<bool>(true);
            }
        }
        
        // 尝试获取锁
        LockHolder holder;
        holder.lock_id = MakeLockKey();
        holder.owner_id = owner_id;
        holder.resource_id = resource_id_;
        holder.lock_type = DistLockType::MUTEX;
        holder.ttl_ms = ttl_ms;
        holder.acquired_at_ms = TimestampOracle::GetInstance().GetPhysicalTime();
        holder.expire_at_ms = holder.acquired_at_ms + ttl_ms;
        holder.reentrant_count = 1;
        
        auto acquire_result = AcquireLock(holder);
        if (acquire_result.IsOk() && acquire_result.value) {
            std::lock_guard<std::mutex> lock(mutex_);
            current_holder_ = holder;
            return Result<bool>(true);
        }
        
        if (timeout_ms > 0) {
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count();
            if (elapsed >= timeout_ms) {
                return Result<bool>(false);
            }
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

Result<bool> MutexLock::Unlock(const std::string& owner_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (current_holder_.owner_id != owner_id) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Not lock owner");
    }
    
    if (current_holder_.reentrant_count > 1) {
        current_holder_.reentrant_count--;
        return Result<bool>(true);
    }
    
    auto release_result = ReleaseLock(owner_id);
    if (release_result.IsOk() && release_result.value) {
        current_holder_ = LockHolder();
        return Result<bool>(true);
    }
    
    return Result<bool>(false);
}

Result<bool> MutexLock::Renew(const std::string& owner_id, int64_t ttl_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (current_holder_.owner_id != owner_id) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Not lock owner");
    }
    
    current_holder_.expire_at_ms = TimestampOracle::GetInstance().GetPhysicalTime() + ttl_ms;
    current_holder_.ttl_ms = ttl_ms;
    
    return Result<bool>(true);
}

bool MutexLock::IsLocked() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !current_holder_.owner_id.empty() && !current_holder_.IsExpired();
}

std::string MutexLock::GetLockOwner() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (current_holder_.IsExpired()) {
        return "";
    }
    return current_holder_.owner_id;
}

Result<bool> MutexLock::ForceUnlock() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto result = ReleaseLock(current_holder_.owner_id);
    if (result.IsOk()) {
        current_holder_ = LockHolder();
        return Result<bool>(true);
    }
    return result;
}

Result<bool> MutexLock::AcquireLock(const LockHolder& holder) {
    LockInfo lock_info = LockInfo::ForDistributedLock(
        resource_id_, holder.owner_id, holder.lease_id,
        holder.lock_type, holder.ttl_ms);
    
    return storage_->AddLock(lock_info);
}

Result<bool> MutexLock::ReleaseLock(const std::string& owner_id) {
    auto lock_info = storage_->GetLock(MakeLockKey());
    if (lock_info.IsError()) {
        return Result<bool>(false);
    }
    
    return storage_->RemoveLock(MakeLockKey(), lock_info.value.start_timestamp);
}

Result<LockInfo> MutexLock::GetLockInfo() const {
    return storage_->GetLock(MakeLockKey());
}

} // namespace percolator