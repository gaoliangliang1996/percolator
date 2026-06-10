// src/distributed_lock/lease_manager.cpp
#include "../../include/distributed_lock/lease_manager.h"
#include "../../include/common/timestamp.h"
#include <iostream>

namespace percolator {

LeaseManager::LeaseManager() {
    std::cout << "[LeaseManager] Initialized" << std::endl;
    // 启动清理线程
    cleanup_thread_ = std::thread(&LeaseManager::CleanupLoop, this);
}

LeaseManager::~LeaseManager() {
    running_ = false;
    if (cleanup_thread_.joinable()) {
        cleanup_thread_.join();
    }
}

LeaseId LeaseManager::CreateLease(int64_t ttl_ms, const std::string& holder_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    LeaseId lease_id = ++next_lease_id_;
    Lease lease;
    lease.lease_id = lease_id;
    lease.ttl_ms = ttl_ms;
    lease.created_at = TimestampOracle::GetInstance().GetPhysicalTime();
    lease.expire_at = lease.created_at + ttl_ms;
    lease.holder_id = holder_id;
    
    leases_[lease_id] = lease;
    PersistLease(lease);
    
    std::cout << "[LeaseManager] Created lease " << lease_id 
              << " for " << holder_id << " with TTL " << ttl_ms << "ms" << std::endl;
    
    return lease_id;
}

bool LeaseManager::RenewLease(LeaseId lease_id, int64_t ttl_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = leases_.find(lease_id);
    if (it == leases_.end()) {
        return false;
    }
    
    it->second.ttl_ms = ttl_ms;
    it->second.expire_at = TimestampOracle::GetInstance().GetPhysicalTime() + ttl_ms;
    PersistLease(it->second);
    
    std::cout << "[LeaseManager] Renewed lease " << lease_id << std::endl;
    return true;
}

bool LeaseManager::RevokeLease(LeaseId lease_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = leases_.find(lease_id);
    if (it == leases_.end()) {
        return false;
    }
    
    leases_.erase(it);
    RemoveLease(lease_id);
    
    std::cout << "[LeaseManager] Revoked lease " << lease_id << std::endl;
    return true;
}

bool LeaseManager::IsLeaseValid(LeaseId lease_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = leases_.find(lease_id);
    if (it == leases_.end()) {
        return false;
    }
    
    return it->second.expire_at > TimestampOracle::GetInstance().GetPhysicalTime();
}

int64_t LeaseManager::GetLeaseRemainingMs(LeaseId lease_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = leases_.find(lease_id);
    if (it == leases_.end()) {
        return -1;
    }
    
    int64_t remaining = it->second.expire_at - TimestampOracle::GetInstance().GetPhysicalTime();
    return remaining > 0 ? remaining : 0;
}

int LeaseManager::CleanupExpiredLeases() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    int cleaned = 0;
    auto now = TimestampOracle::GetInstance().GetPhysicalTime();
    
    auto it = leases_.begin();
    while (it != leases_.end()) {
        if (it->second.expire_at <= now) {
            std::cout << "[LeaseManager] Cleaning expired lease " << it->first << std::endl;
            it = leases_.erase(it);
            cleaned++;
        } else {
            ++it;
        }
    }
    
    return cleaned;
}

void LeaseManager::CleanupLoop() {
    while (running_) {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        CleanupExpiredLeases();
    }
}

void LeaseManager::PersistLease(const Lease& lease) {
    // 持久化到存储
}

void LeaseManager::RemoveLease(LeaseId lease_id) {
    // 删除持久化记录
}

} // namespace percolator