// src/transaction/participant.cpp
#include "../../include/transaction/participant.h"
#include <iostream>

namespace percolator {

Participant::Participant(const NodeId& id, std::shared_ptr<StorageInterface> storage)
    : participant_id_(id), storage_(storage) {
    LoadBranchRecords();
    std::cout << "[Participant] " << participant_id_ << " initialized" << std::endl;
}

Participant::~Participant() {
    std::cout << "[Participant] " << participant_id_ << " shutdown" << std::endl;
}

PrepareResult Participant::Prepare(Timestamp start_ts,
                                    const std::vector<std::pair<std::string, std::string>>& writes,
                                    const std::string& primary_key) {
    PrepareResult result;
    result.success = false;
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::cout << "[Participant] " << participant_id_ 
              << " preparing branch for txn start_ts=" << start_ts << std::endl;
    
    // 检查是否已准备
    auto it = branches_.find(start_ts);
    if (it != branches_.end()) {
        if (it->second.status == TransactionStatus::PREPARED) {
            result.success = true;
            return result;
        }
    }
    
    // 检查写冲突
    for (const auto& [key, value] : writes) {
        auto conflict_result = storage_->HasWriteConflict(key, start_ts);
        if (conflict_result.IsOk() && conflict_result.value) {
            result.error_message = "Write conflict on key: " + key;
            return result;
        }
    }
    
    // 获取锁
    if (!AcquireLocks(start_ts, writes, primary_key)) {
        result.error_message = "Failed to acquire locks";
        return result;
    }
    
    // 记录分支事务
    BranchRecord record;
    record.start_timestamp = start_ts;
    record.status = TransactionStatus::PREPARED;
    record.primary_key = primary_key;
    record.prepared_at = std::chrono::steady_clock::now();
    
    for (const auto& [key, value] : writes) {
        record.keys.push_back(key);
    }
    
    branches_[start_ts] = record;
    PersistBranchRecord(record);
    
    result.success = true;
    std::cout << "[Participant] " << participant_id_ << " prepared successfully" << std::endl;
    
    return result;
}

CommitResult Participant::Commit(Timestamp start_ts, Timestamp commit_ts) {
    CommitResult result;
    result.success = false;
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::cout << "[Participant] " << participant_id_ 
              << " committing branch txn start_ts=" << start_ts << std::endl;
    
    auto it = branches_.find(start_ts);
    if (it == branches_.end()) {
        result.error_message = "Branch not found";
        return result;
    }
    
    if (it->second.status != TransactionStatus::PREPARED) {
        result.error_message = "Branch not in prepared state";
        return result;
    }
    
    it->second.status = TransactionStatus::COMMITTED;
    it->second.commit_timestamp = commit_ts;
    PersistBranchRecord(it->second);
    
    ReleaseLocks(start_ts);
    
    result.success = true;
    std::cout << "[Participant] " << participant_id_ << " committed successfully" << std::endl;
    
    return result;
}

bool Participant::Rollback(Timestamp start_ts) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::cout << "[Participant] " << participant_id_ 
              << " rolling back branch txn start_ts=" << start_ts << std::endl;
    
    auto it = branches_.find(start_ts);
    if (it == branches_.end()) {
        ReleaseLocks(start_ts);
        return true;
    }
    
    ReleaseLocks(start_ts);
    it->second.status = TransactionStatus::ABORTED;
    PersistBranchRecord(it->second);
    
    std::cout << "[Participant] " << participant_id_ << " rolled back successfully" << std::endl;
    
    return true;
}

TransactionStatus Participant::GetBranchStatus(Timestamp start_ts) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = branches_.find(start_ts);
    if (it == branches_.end()) {
        return TransactionStatus::ABORTED;
    }
    return it->second.status;
}

void Participant::Cleanup(Timestamp start_ts) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = branches_.find(start_ts);
    if (it != branches_.end() && 
        (it->second.status == TransactionStatus::COMMITTED ||
         it->second.status == TransactionStatus::ABORTED)) {
        branches_.erase(it);
    }
}

void Participant::Recover() {
    std::cout << "[Participant] " << participant_id_ << " starting recovery..." << std::endl;
    LoadBranchRecords();
    
    for (auto& [ts, record] : branches_) {
        if (record.status == TransactionStatus::PREPARED) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                now - record.prepared_at).count();
            
            if (elapsed > 30) {
                std::cout << "[Participant] Recovering expired prepared branch: " << ts << std::endl;
                Rollback(ts);
            }
        }
    }
}

bool Participant::AcquireLocks(Timestamp start_ts,
                                const std::vector<std::pair<std::string, std::string>>& writes,
                                const std::string& primary_key) {
    for (size_t i = 0; i < writes.size(); i++) {
        LockType type = (i == 0) ? LockType::PRIMARY : LockType::SECONDARY;
        LockInfo lock(writes[i].first, primary_key, start_ts, type, 30000);
        
        auto result = storage_->AddLock(lock);
        if (result.IsError() || !result.value) {
            for (size_t j = 0; j < i; j++) {
                storage_->RemoveLock(writes[j].first, start_ts);
            }
            return false;
        }
    }
    return true;
}

void Participant::ReleaseLocks(Timestamp start_ts) {
    storage_->RemoveLocksForTransaction(start_ts);
}

void Participant::PersistBranchRecord(const BranchRecord& record) {
    // 实际应该写入磁盘，这里简化
    std::cout << "[Participant] Persisted branch record for txn " 
              << record.start_timestamp << std::endl;
}

void Participant::LoadBranchRecords() {
    branches_.clear();
}

} // namespace percolator