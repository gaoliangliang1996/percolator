// include/transaction/participant.h
#pragma once
#include "../common/types.h"
#include "../storage/storage_interface.h"
#include "../lock/lock_info.h"
#include <vector>
#include <map>
#include <memory>
#include <chrono>
#include <mutex>

namespace percolator {

// 事务状态
enum class TransactionStatus : uint8_t {
    INIT,
    PREPARING,
    PREPARED,
    COMMITTING,
    COMMITTED,
    ABORTING,
    ABORTED
};

// 准备结果
struct PrepareResult {
    bool success;
    std::string error_message;
};

// 提交结果
struct CommitResult {
    bool success;
    std::string error_message;
};

// 2PC 参与者
class Participant {
public:
    Participant(const NodeId& id, std::shared_ptr<StorageInterface> storage);
    ~Participant();
    
    // Prepare 阶段
    PrepareResult Prepare(Timestamp start_ts,
                          const std::vector<std::pair<std::string, std::string>>& writes,
                          const std::string& primary_key);
    
    // Commit 阶段
    CommitResult Commit(Timestamp start_ts, Timestamp commit_ts);
    
    // Rollback 阶段
    bool Rollback(Timestamp start_ts);
    
    // 状态查询
    TransactionStatus GetBranchStatus(Timestamp start_ts);
    
    // 清理
    void Cleanup(Timestamp start_ts);
    
    // 恢复
    void Recover();
    
    const NodeId& GetParticipantId() const { return participant_id_; }
    
private:
    struct BranchRecord {
        Timestamp start_timestamp;
        Timestamp commit_timestamp;
        TransactionStatus status;
        std::vector<std::string> keys;
        std::string primary_key;
        std::chrono::steady_clock::time_point prepared_at;
    };
    
    NodeId participant_id_;
    std::shared_ptr<StorageInterface> storage_;
    std::map<Timestamp, BranchRecord> branches_;
    mutable std::mutex mutex_;
    
    bool AcquireLocks(Timestamp start_ts,
                      const std::vector<std::pair<std::string, std::string>>& writes,
                      const std::string& primary_key);
    void ReleaseLocks(Timestamp start_ts);
    void PersistBranchRecord(const BranchRecord& record);
    void LoadBranchRecords();
};

} // namespace percolator