// percolator/include/distributed_lock/mutex_lock.h
#pragma once
#include "distributed_lock.h"
#include <memory>
#include <mutex>

namespace percolator {

// 互斥锁实现 (依赖 StorageInterface)
class MutexLock : public IDistributedLock {
public:
    explicit MutexLock(const std::string& resource_id,
                       std::shared_ptr<StorageInterface> storage);
    ~MutexLock() override;
    
    Result<bool> Lock(const std::string& owner_id, int64_t ttl_ms = 30000) override;
    Result<bool> TryLock(const std::string& owner_id, int64_t ttl_ms = 30000,
                          int timeout_ms = 0) override;
    Result<bool> Unlock(const std::string& owner_id) override;
    Result<bool> Renew(const std::string& owner_id, int64_t ttl_ms) override;
    
    bool IsLocked() const override;
    std::string GetLockOwner() const override;
    Result<bool> ForceUnlock() override;
    
private:
    std::string resource_id_;
    std::shared_ptr<StorageInterface> storage_;
    mutable std::mutex mutex_;
    LockHolder current_holder_;
    
    Result<bool> AcquireLock(const LockHolder& holder);
    Result<bool> ReleaseLock(const std::string& owner_id);
    Result<LockInfo> GetLockInfo() const;
    std::string MakeLockKey() const;
};

} // namespace percolator