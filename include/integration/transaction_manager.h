// include/integration/transaction_manager.h
#pragma once
#include "../common/types.h"
#include "../storage/storage_interface.h"
#include "../transaction/two_phase_commit.h"
#include "../transaction/participant.h"
#include "../transaction/tcc.h"
#include "../distributed_lock/distributed_lock.h"
#include "../distributed_lock/mutex_lock.h"
#include "../distributed_lock/reentrant_lock.h"
#include "../distributed_lock/rw_lock.h"
#include <memory>
#include <map>

namespace percolator {

// 前向声明
class DistributedLockFactory;

// 统一事务管理器 (门面层)
class TransactionManager {
public:
    TransactionManager();
    ~TransactionManager();
    
    // ============== 初始化 ==============
    Result<bool> Initialize(const std::vector<NodeId>& participants,
                            std::shared_ptr<StorageInterface> storage);
    
    // ============== 2PC 分布式事务 ==============
    TransactionId Begin2PC();
    Result<bool> Add2PCWrite(const TransactionId& txn_id,
                              const NodeId& participant_id,
                              const std::string& key,
                              const std::string& value);
    Result<bool> Commit2PC(const TransactionId& txn_id);
    Result<bool> Rollback2PC(const TransactionId& txn_id);
    
    // ============== TCC 事务 ==============
    std::shared_ptr<TCCTransaction> BeginTCC(int timeout_seconds = 30);
    Result<bool> CommitTCC(std::shared_ptr<TCCTransaction> txn);
    Result<bool> RollbackTCC(std::shared_ptr<TCCTransaction> txn);
    
    // ============== 分布式锁 ==============
    // 互斥锁（返回基类指针）
    std::unique_ptr<IDistributedLock> GetMutexLock(const ResourceId& resource_id);
    std::unique_ptr<IDistributedLock> GetReentrantLock(const ResourceId& resource_id);
    
    // 读写锁（返回具体类型，以便调用 LockRead/LockWrite）
    std::unique_ptr<ReadWriteLock> GetReadWriteLock(const ResourceId& resource_id);
    
    // ============== 恢复与统计 ==============
    void Recover();
    struct Stats {
        size_t tpc_total = 0;
        size_t tpc_committed = 0;
        size_t tpc_aborted = 0;
        size_t tcc_total = 0;
        size_t tcc_committed = 0;
        size_t tcc_aborted = 0;
    };
    Stats GetStats() const;
    
private:
    // 依赖关系: 上层依赖下层
    std::shared_ptr<StorageInterface> storage_;                        // 最底层
    std::unique_ptr<TwoPhaseCommitCoordinator> coordinator_;          // 依赖 storage_
    std::map<NodeId, std::shared_ptr<Participant>> participants_;     // 2PC 参与者
    std::unique_ptr<TCCManager> tcc_manager_;                         // TCC 管理器
    
    // 分布式锁工厂
    std::unique_ptr<DistributedLockFactory> lock_factory_;            // 分布式锁工厂
    
    Stats stats_;
    mutable std::mutex mutex_;
};

} // namespace percolator