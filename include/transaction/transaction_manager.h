// include/transaction/transaction_manager.h
#pragma once
#include "../common/types.h"
#include "../storage/storage_interface.h"
#include "two_phase_commit.h"
#include "tcc.h"
#include <memory>
#include <map>

namespace percolator {

// 分布式事务管理器
class DistributedTransactionManager {
public:
    DistributedTransactionManager();
    ~DistributedTransactionManager();
    
    // 初始化
    void Initialize(const std::vector<NodeId>& participants,
                    std::shared_ptr<StorageInterface> storage);
    
    // 2PC 事务
    TransactionId Begin2PC();
    void AddWrite(const TransactionId& txn_id,
                  const NodeId& participant_id,
                  const std::string& key,
                  const std::string& value);
    bool Commit2PC(const TransactionId& txn_id);
    bool Rollback2PC(const TransactionId& txn_id);
    
    // TCC 事务
    std::shared_ptr<TCCTransaction> BeginTCC(int timeout_seconds = 30);
    bool CommitTCC(std::shared_ptr<TCCTransaction> txn);
    bool RollbackTCC(std::shared_ptr<TCCTransaction> txn);
    
    // 恢复
    void Recover();
    
    // 统计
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
    std::unique_ptr<TwoPhaseCommitCoordinator> coordinator_;
    std::map<NodeId, std::shared_ptr<Participant>> participants_;
    std::unique_ptr<TCCManager> tcc_manager_;
    std::shared_ptr<StorageInterface> storage_;
    
    Stats stats_;
    mutable std::mutex mutex_;
};

} // namespace percolator