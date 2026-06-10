// percolator/include/transaction/two_phase_commit.h
#pragma once
#include "../common/types.h"
#include "../storage/storage_interface.h"
#include "../distributed_lock/distributed_lock.h"
#include <map>
#include <memory>
#include <mutex>

namespace percolator {

// 2PC 事务状态
enum class TPCStatus : uint8_t {
    INIT, PREPARING, PREPARED, COMMITTING, COMMITTED, ABORTING, ABORTED
};

// 2PC 协调器 (中层，依赖 StorageInterface 和分布式锁)
class TwoPhaseCommitCoordinator {
public:
    explicit TwoPhaseCommitCoordinator(std::shared_ptr<StorageInterface> storage);
    ~TwoPhaseCommitCoordinator();
    
    // 开始全局事务
    TransactionId BeginTransaction();
    
    // 注册参与者
    void RegisterParticipant(const TransactionId& txn_id, 
                             const NodeId& participant_id,
                             const std::vector<std::string>& keys);
    
    // 准备阶段
    Result<bool> Prepare(const TransactionId& txn_id);
    
    // 提交阶段
    Result<bool> Commit(const TransactionId& txn_id);
    
    // 回滚阶段
    Result<bool> Rollback(const TransactionId& txn_id);
    
    // 状态查询
    TPCStatus GetStatus(const TransactionId& txn_id);
    
    // 恢复
    void Recover();
    
private:
    struct BranchInfo {
        NodeId participant_id;
        std::vector<std::string> keys;
        TPCStatus status;
        Timestamp start_ts;
        Timestamp commit_ts;
    };
    
    struct GlobalTransaction {
        TransactionId txn_id;
        Timestamp start_ts;
        Timestamp commit_ts;
        TPCStatus status;
        std::vector<BranchInfo> branches;
    };
    
    std::shared_ptr<StorageInterface> storage_;
    std::map<TransactionId, GlobalTransaction> transactions_;
    mutable std::mutex mutex_;
};

} // namespace percolator