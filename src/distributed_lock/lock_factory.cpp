// src/distributed_lock/lock_factory.cpp
#include "../../include/distributed_lock/lock_factory.h"
#include <iostream>

namespace percolator {

DistributedLockFactory::DistributedLockFactory(std::shared_ptr<StorageInterface> storage)
    : storage_(storage) {
    std::cout << "[DistributedLockFactory] Initialized" << std::endl;
}

std::unique_ptr<IDistributedLock> DistributedLockFactory::CreateMutexLock(const ResourceId& resource_id) {
    return std::make_unique<MutexLock>(resource_id, storage_);
}

std::unique_ptr<IDistributedLock> DistributedLockFactory::CreateReentrantLock(const ResourceId& resource_id) {
    return std::make_unique<ReentrantLock>(resource_id, storage_);
}

// 返回具体的 ReadWriteLock 类型（不是 IDistributedLock）
std::unique_ptr<ReadWriteLock> DistributedLockFactory::CreateReadWriteLock(const ResourceId& resource_id) {
    return std::make_unique<ReadWriteLock>(resource_id, storage_);
}

} // namespace percolator