// include/distributed_lock/rw_lock.h
#pragma once
#include "distributed_lock.h"
#include "../storage/storage_interface.h"
#include <map>
#include <mutex>

namespace percolator {

// 读写锁 - 实现 IDistributedLock 接口
class ReadWriteLock : public IDistributedLock {
public:
    ReadWriteLock(const std::string& resource_id,
                  std::shared_ptr<StorageInterface> storage);
    ~ReadWriteLock() override = default;
    
    // IDistributedLock 接口实现
    Result<bool> Lock(const std::string& owner_id, int64_t ttl_ms = 30000) override;
    Result<bool> TryLock(const std::string& owner_id, int64_t ttl_ms = 30000,
                          int timeout_ms = 0) override;
    Result<bool> Unlock(const std::string& owner_id) override;
    Result<bool> Renew(const std::string& owner_id, int64_t ttl_ms) override;
    bool IsLocked() const override;
    std::string GetLockOwner() const override;
    Result<bool> ForceUnlock() override;
    
    // 读锁专用方法
    Result<bool> LockRead(const std::string& owner_id, int64_t ttl_ms = 30000);
    Result<bool> UnlockRead(const std::string& owner_id);
    
    // 写锁专用方法
    Result<bool> LockWrite(const std::string& owner_id, int64_t ttl_ms = 30000);
    Result<bool> UnlockWrite(const std::string& owner_id);
    
    // 状态查询
    int GetReadLockCount() const;
    bool IsWriteLocked() const;
    std::string GetWriteLockOwner() const;
    
private:
    struct ReadLockInfo {
        std::string owner_id;
        int64_t acquired_at;
        int64_t expire_at;
    };
    
    std::string resource_id_;
    std::shared_ptr<StorageInterface> storage_;
    mutable std::mutex mutex_;
    
    std::map<std::string, ReadLockInfo> read_locks_;
    std::string write_owner_;
    int64_t write_expire_at_ = 0;
    
    bool CanAcquireReadLock() const;
    bool CanAcquireWriteLock() const;
    std::string MakeLockKey() const;
    bool IsWriteLockExpired() const;
};

} // namespace percolator