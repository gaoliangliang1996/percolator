// include/distributed_lock/reentrant_lock.h
#pragma once
#include "mutex_lock.h"
#include <map>

namespace percolator {

// 可重入分布式锁 - 继承自 MutexLock（它继承自 IDistributedLock）
class ReentrantLock : public MutexLock {
public:
    ReentrantLock(const std::string& resource_id,
                  std::shared_ptr<StorageInterface> storage);
    ~ReentrantLock() override = default;
    
    Result<bool> Lock(const std::string& owner_id, int64_t ttl_ms = 30000) override;
    Result<bool> Unlock(const std::string& owner_id) override;
    
    // 获取重入计数
    int GetReentrantCount(const std::string& owner_id) const;
    
private:
    mutable std::mutex reentrant_mutex_;
    std::map<std::string, int> reentrant_counts_;
};

} // namespace percolator