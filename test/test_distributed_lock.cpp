// test/test_distributed_lock.cpp
#include "../include/distributed_lock/mutex_lock.h"
#include "../include/distributed_lock/reentrant_lock.h"
#include "../include/storage/percolator_storage.h"
#include <iostream>
#include <thread>
#include <cassert>

using namespace percolator;

int main() {
    std::cout << "\n========== Distributed Lock Test ==========" << std::endl;
    
    auto storage = std::make_shared<PercolatorStorage>();
    
    // 测试互斥锁
    std::cout << "\n--- Mutex Lock Test ---" << std::endl;
    MutexLock mutex_lock("resource:test", storage);
    
    auto locked = mutex_lock.Lock("client_1", 5000);
    assert(locked.IsOk() && locked.value);
    std::cout << "✓ Lock acquired by client_1" << std::endl;
    
    auto is_locked = mutex_lock.IsLocked();
    assert(is_locked);
    auto owner = mutex_lock.GetLockOwner();
    assert(owner == "client_1");
    
    auto unlocked = mutex_lock.Unlock("client_1");
    assert(unlocked.IsOk() && unlocked.value);
    std::cout << "✓ Lock released" << std::endl;
    
    // 测试可重入锁
    std::cout << "\n--- Reentrant Lock Test ---" << std::endl;
    ReentrantLock reentrant_lock("resource:reentrant", storage);
    
    locked = reentrant_lock.Lock("client_2", 5000);
    assert(locked.IsOk() && locked.value);
    
    locked = reentrant_lock.Lock("client_2", 5000);
    assert(locked.IsOk() && locked.value);
    std::cout << "✓ Reentrant lock acquired twice" << std::endl;
    
    unlocked = reentrant_lock.Unlock("client_2");
    assert(unlocked.IsOk() && unlocked.value);
    unlocked = reentrant_lock.Unlock("client_2");
    assert(unlocked.IsOk() && unlocked.value);
    std::cout << "✓ Reentrant lock released" << std::endl;
    
    std::cout << "\n✅ All distributed lock tests passed!" << std::endl;
    
    return 0;
}