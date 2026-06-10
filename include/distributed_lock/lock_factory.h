// include/distributed_lock/lock_factory.h
#pragma once
#include "../common/types.h"
#include "../storage/storage_interface.h"
#include "distributed_lock.h"
#include "mutex_lock.h"
#include "reentrant_lock.h"
#include "rw_lock.h"
#include <memory>

namespace percolator {

// 分布式锁工厂
class DistributedLockFactory {
public:
    explicit DistributedLockFactory(std::shared_ptr<StorageInterface> storage);
    ~DistributedLockFactory() = default;
    
    // 创建互斥锁
    std::unique_ptr<IDistributedLock> CreateMutexLock(const ResourceId& resource_id);
    
    // 创建可重入锁
    std::unique_ptr<IDistributedLock> CreateReentrantLock(const ResourceId& resource_id);
    
    // 创建读写锁（返回具体类型）
    std::unique_ptr<ReadWriteLock> CreateReadWriteLock(const ResourceId& resource_id);
    
private:
    std::shared_ptr<StorageInterface> storage_;
};

} // namespace percolator