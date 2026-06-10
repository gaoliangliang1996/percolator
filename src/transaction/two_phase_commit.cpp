// src/transaction/two_phase_commit.cpp
#include "../../include/common/timestamp.h"
#include "../../include/transaction/two_phase_commit.h"
#include <iostream>

namespace percolator {

TwoPhaseCommitCoordinator::TwoPhaseCommitCoordinator(std::shared_ptr<StorageInterface> storage)
    : storage_(storage) {
    std::cout << "[2PC Coordinator] Initialized" << std::endl;
}

TwoPhaseCommitCoordinator::~TwoPhaseCommitCoordinator() {
    std::cout << "[2PC Coordinator] Shutdown" << std::endl;
}

TransactionId TwoPhaseCommitCoordinator::BeginTransaction() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    TransactionId txn_id = "txn_" + std::to_string(transactions_.size() + 1);
    GlobalTransaction txn;
    txn.txn_id = txn_id;
    txn.start_ts = TimestampOracle::GetInstance().GetNewTimestamp();
    txn.status = TPCStatus::INIT;
    
    transactions_[txn_id] = txn;
    
    std::cout << "[2PC] Began transaction: " << txn_id 
              << " start_ts=" << txn.start_ts << std::endl;
    
    return txn_id;
}

void TwoPhaseCommitCoordinator::RegisterParticipant(const TransactionId& txn_id,
                                                     const NodeId& participant_id,
                                                     const std::vector<std::string>& keys) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = transactions_.find(txn_id);
    if (it == transactions_.end()) {
        std::cerr << "[2PC] Transaction not found: " << txn_id << std::endl;
        return;
    }
    
    BranchInfo branch;
    branch.participant_id = participant_id;
    branch.keys = keys;
    branch.status = TPCStatus::INIT;
    branch.start_ts = it->second.start_ts;
    
    it->second.branches.push_back(branch);
}

Result<bool> TwoPhaseCommitCoordinator::Prepare(const TransactionId& txn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = transactions_.find(txn_id);
    if (it == transactions_.end()) {
        return Result<bool>(ErrorCode::TRANSACTION_NOT_FOUND, "Transaction not found");
    }
    
    it->second.status = TPCStatus::PREPARING;
    
    // 向所有参与者发送 Prepare
    for (auto& branch : it->second.branches) {
        branch.status = TPCStatus::PREPARED;
    }
    
    it->second.status = TPCStatus::PREPARED;
    return Result<bool>(true);
}

Result<bool> TwoPhaseCommitCoordinator::Commit(const TransactionId& txn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = transactions_.find(txn_id);
    if (it == transactions_.end()) {
        return Result<bool>(ErrorCode::TRANSACTION_NOT_FOUND, "Transaction not found");
    }
    
    if (it->second.status != TPCStatus::PREPARED) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Not in prepared state");
    }
    
    it->second.status = TPCStatus::COMMITTING;
    it->second.commit_ts = TimestampOracle::GetInstance().GetNewTimestamp();
    
    for (auto& branch : it->second.branches) {
        branch.status = TPCStatus::COMMITTED;
    }
    
    it->second.status = TPCStatus::COMMITTED;
    return Result<bool>(true);
}

Result<bool> TwoPhaseCommitCoordinator::Rollback(const TransactionId& txn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = transactions_.find(txn_id);
    if (it == transactions_.end()) {
        return Result<bool>(ErrorCode::TRANSACTION_NOT_FOUND, "Transaction not found");
    }
    
    it->second.status = TPCStatus::ABORTING;
    
    for (auto& branch : it->second.branches) {
        branch.status = TPCStatus::ABORTED;
    }
    
    it->second.status = TPCStatus::ABORTED;
    return Result<bool>(true);
}

TPCStatus TwoPhaseCommitCoordinator::GetStatus(const TransactionId& txn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = transactions_.find(txn_id);
    if (it == transactions_.end()) {
        return TPCStatus::ABORTED;
    }
    return it->second.status;
}

void TwoPhaseCommitCoordinator::Recover() {
    std::cout << "[2PC] Starting recovery..." << std::endl;
    
    for (auto& [txn_id, txn] : transactions_) {
        if (txn.status == TPCStatus::PREPARING || txn.status == TPCStatus::PREPARED) {
            std::cout << "[2PC] Recovering transaction: " << txn_id << std::endl;
            Rollback(txn_id);
        } else if (txn.status == TPCStatus::COMMITTING) {
            std::cout << "[2PC] Recovering transaction: " << txn_id << std::endl;
            Commit(txn_id);
        }
    }
}

} // namespace percolator