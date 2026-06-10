// src/distributed_lock/reentrant_lock.cpp
#include "../../include/distributed_lock/reentrant_lock.h"
#include <iostream>

namespace percolator {

ReentrantLock::ReentrantLock(const std::string& resource_id,
                             std::shared_ptr<StorageInterface> storage)
    : MutexLock(resource_id, storage) {
    std::cout << "[ReentrantLock] Created for resource: " << resource_id << std::endl;
}

Result<bool> ReentrantLock::Lock(const std::string& owner_id, int64_t ttl_ms) {
    {
        std::lock_guard<std::mutex> lock(reentrant_mutex_);
        auto it = reentrant_counts_.find(owner_id);
        if (it != reentrant_counts_.end()) {
            it->second++;
            std::cout << "[ReentrantLock] Reentrant lock by " << owner_id 
                      << " (count=" << it->second << ")" << std::endl;
            return Result<bool>(true);
        }
    }
    
    auto result = MutexLock::Lock(owner_id, ttl_ms);
    if (result.IsOk() && result.value) {
        std::lock_guard<std::mutex> lock(reentrant_mutex_);
        reentrant_counts_[owner_id] = 1;
        return Result<bool>(true);
    }
    
    return result;
}

Result<bool> ReentrantLock::Unlock(const std::string& owner_id) {
    std::lock_guard<std::mutex> lock(reentrant_mutex_);
    
    auto it = reentrant_counts_.find(owner_id);
    if (it == reentrant_counts_.end()) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Not lock owner");
    }
    
    it->second--;
    if (it->second > 0) {
        std::cout << "[ReentrantLock] Reentrant unlock by " << owner_id 
                  << " (remaining count=" << it->second << ")" << std::endl;
        return Result<bool>(true);
    }
    
    reentrant_counts_.erase(it);
    return MutexLock::Unlock(owner_id);
}

int ReentrantLock::GetReentrantCount(const std::string& owner_id) const {
    std::lock_guard<std::mutex> lock(reentrant_mutex_);
    auto it = reentrant_counts_.find(owner_id);
    return it != reentrant_counts_.end() ? it->second : 0;
}

} // namespace percolator