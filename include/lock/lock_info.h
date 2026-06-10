// percolator/include/lock/lock_info.h
#pragma once
#include "../common/types.h"

namespace percolator {

// 锁类型 (Percolator 事务锁)
enum class LockType : uint8_t {
    PRIMARY = 0,
    SECONDARY = 1
};

// 分布式锁类型
enum class DistLockType : uint8_t {
    MUTEX = 0,      // 互斥锁
    READ = 1,       // 读锁
    WRITE = 2       // 写锁
};

// 锁信息 (统一结构)
struct LockInfo {
    // 基础字段
    std::string key;
    std::string primary_key;
    Timestamp start_timestamp;
    LockType type;
    int64_t ttl_ms;
    int64_t created_at_ms;
    bool is_deleted;
    
    // 分布式锁扩展字段
    std::string owner_id;
    DistLockType dist_lock_type;
    int reentrant_count;
    LeaseId lease_id;
    
    LockInfo();
    LockInfo(const std::string& k, const std::string& pk, Timestamp ts, 
             LockType t, int64_t ttl);
    
    bool IsExpired() const;
    bool IsDistributedLock() const;
    std::string ToString() const;
    
    // 用于分布式锁的工厂方法
    static LockInfo ForDistributedLock(const std::string& resource_id,
                                        const std::string& owner,
                                        LeaseId lease,
                                        DistLockType lock_type,
                                        int64_t ttl_ms);
};

} // namespace percolator