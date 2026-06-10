// percolator/include/distributed_lock/distributed_lock.h
#pragma once
#include "../common/types.h"
#include "../storage/storage_interface.h"

namespace percolator {

// 分布式锁持有者
struct LockHolder {
    std::string lock_id;
    std::string owner_id;
    std::string resource_id;
    DistLockType lock_type;
    LeaseId lease_id;
    int64_t ttl_ms;
    int64_t acquired_at_ms;
    int64_t expire_at_ms;
    int reentrant_count;
    
    LockHolder();
    bool IsExpired() const;
    std::string ToString() const;
};

// 分布式锁接口 (中层)
class IDistributedLock {
public:
    virtual ~IDistributedLock() = default;
    
    // 获取锁 (阻塞)
    virtual Result<bool> Lock(const std::string& owner_id, int64_t ttl_ms = 30000) = 0;
    
    // 尝试获取锁 (非阻塞)
    virtual Result<bool> TryLock(const std::string& owner_id, 
                                  int64_t ttl_ms = 30000,
                                  int timeout_ms = 0) = 0;
    
    // 释放锁
    virtual Result<bool> Unlock(const std::string& owner_id) = 0;
    
    // 续期
    virtual Result<bool> Renew(const std::string& owner_id, int64_t ttl_ms) = 0;
    
    // 状态查询
    virtual bool IsLocked() const = 0;
    virtual std::string GetLockOwner() const = 0;
    
    // 强制释放 (管理员)
    virtual Result<bool> ForceUnlock() = 0;
};

} // namespace percolator