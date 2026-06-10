// include/distributed_lock/lease_manager.h
#pragma once
#include "../common/types.h"
#include <map>
#include <mutex>
#include <thread>
#include <atomic>

namespace percolator {

// 租约管理器
class LeaseManager {
public:
    LeaseManager();
    ~LeaseManager();
    
    // 创建租约
    LeaseId CreateLease(int64_t ttl_ms, const std::string& holder_id);
    
    // 续约
    bool RenewLease(LeaseId lease_id, int64_t ttl_ms);
    
    // 撤销租约
    bool RevokeLease(LeaseId lease_id);
    
    // 检查租约是否有效
    bool IsLeaseValid(LeaseId lease_id);
    
    // 获取租约剩余时间
    int64_t GetLeaseRemainingMs(LeaseId lease_id);
    
    // 清理过期租约
    int CleanupExpiredLeases();
    
private:
    struct Lease {
        LeaseId lease_id;
        int64_t ttl_ms;
        int64_t created_at;
        int64_t expire_at;
        std::string holder_id;
    };
    
    std::map<LeaseId, Lease> leases_;
    mutable std::mutex mutex_;
    std::atomic<LeaseId> next_lease_id_{1};
    std::thread cleanup_thread_;
    std::atomic<bool> running_{true};
    
    void CleanupLoop();
    void PersistLease(const Lease& lease);
    void RemoveLease(LeaseId lease_id);
};

} // namespace percolator