// src/integration/transaction_manager.cpp
#include "../../include/integration/transaction_manager.h"
#include "../../include/distributed_lock/lock_factory.h"
#include <iostream>
#include <chrono>

namespace percolator {

// ============== TransactionManager 实现 ==============

TransactionManager::TransactionManager() {
    std::cout << "[TransactionManager] Initialized" << std::endl;
}

TransactionManager::~TransactionManager() {
    std::cout << "[TransactionManager] Shutdown" << std::endl;
}

Result<bool> TransactionManager::Initialize(const std::vector<NodeId>& participants,
                                             std::shared_ptr<StorageInterface> storage) {
    storage_ = storage;
    
    // 初始化 2PC 协调器
    coordinator_ = std::make_unique<TwoPhaseCommitCoordinator>(storage_);
    
    // 初始化参与者
    for (const auto& id : participants) {
        participants_[id] = std::make_shared<Participant>(id, storage_);
        std::cout << "[TransactionManager] Registered participant: " << id << std::endl;
    }
    
    // 初始化 TCC 管理器
    tcc_manager_ = std::make_unique<TCCManager>();
    
    // 初始化分布式锁工厂
    lock_factory_ = std::make_unique<DistributedLockFactory>(storage_);
    
    std::cout << "[TransactionManager] Initialized with " << participants.size() 
              << " participants" << std::endl;
    
    return Result<bool>(true);
}

// ============== 2PC 事务实现 ==============

TransactionId TransactionManager::Begin2PC() {
    std::lock_guard<std::mutex> lock(mutex_);
    stats_.tpc_total++;
    return coordinator_->BeginTransaction();
}

Result<bool> TransactionManager::Add2PCWrite(const TransactionId& txn_id,
                                              const NodeId& participant_id,
                                              const std::string& key,
                                              const std::string& value) {
    coordinator_->RegisterParticipant(txn_id, participant_id, {key});
    return Result<bool>(true);
}

Result<bool> TransactionManager::Commit2PC(const TransactionId& txn_id) {
    auto prepare_result = coordinator_->Prepare(txn_id);
    if (prepare_result.IsError() || !prepare_result.value) {
        stats_.tpc_aborted++;
        return Result<bool>(ErrorCode::TRANSACTION_ABORTED, "Prepare failed");
    }
    
    auto commit_result = coordinator_->Commit(txn_id);
    if (commit_result.IsError() || !commit_result.value) {
        stats_.tpc_aborted++;
        return Result<bool>(ErrorCode::TRANSACTION_ABORTED, "Commit failed");
    }
    
    stats_.tpc_committed++;
    return Result<bool>(true);
}

Result<bool> TransactionManager::Rollback2PC(const TransactionId& txn_id) {
    auto result = coordinator_->Rollback(txn_id);
    if (result.IsOk() && result.value) {
        stats_.tpc_aborted++;
        return Result<bool>(true);
    }
    return Result<bool>(ErrorCode::TRANSACTION_ABORTED, "Rollback failed");
}

// ============== TCC 事务实现 ==============

std::shared_ptr<TCCTransaction> TransactionManager::BeginTCC(int timeout_seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    stats_.tcc_total++;
    return tcc_manager_->Begin(timeout_seconds);
}

Result<bool> TransactionManager::CommitTCC(std::shared_ptr<TCCTransaction> txn) {
    if (!txn) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Transaction is null");
    }
    
    if (tcc_manager_->Commit(txn)) {
        stats_.tcc_committed++;
        return Result<bool>(true);
    }
    
    stats_.tcc_aborted++;
    return Result<bool>(ErrorCode::TRANSACTION_ABORTED, "TCC commit failed");
}

Result<bool> TransactionManager::RollbackTCC(std::shared_ptr<TCCTransaction> txn) {
    if (!txn) {
        return Result<bool>(ErrorCode::INVALID_STATE, "Transaction is null");
    }
    
    if (tcc_manager_->Rollback(txn)) {
        stats_.tcc_aborted++;
        return Result<bool>(true);
    }
    
    return Result<bool>(ErrorCode::TRANSACTION_ABORTED, "TCC rollback failed");
}

// ============== 分布式锁实现 ==============

std::unique_ptr<IDistributedLock> TransactionManager::GetMutexLock(const ResourceId& resource_id) {
    if (!lock_factory_) {
        return nullptr;
    }
    return lock_factory_->CreateMutexLock(resource_id);
}

std::unique_ptr<IDistributedLock> TransactionManager::GetReentrantLock(const ResourceId& resource_id) {
    if (!lock_factory_) {
        return nullptr;
    }
    return lock_factory_->CreateReentrantLock(resource_id);
}

std::unique_ptr<ReadWriteLock> TransactionManager::GetReadWriteLock(const ResourceId& resource_id) {
    if (!lock_factory_) {
        return nullptr;
    }
    return lock_factory_->CreateReadWriteLock(resource_id);
}

// ============== 恢复与统计 ==============

void TransactionManager::Recover() {
    std::cout << "[TransactionManager] Starting recovery..." << std::endl;
    
    if (coordinator_) {
        coordinator_->Recover();
    }
    
    for (auto& [id, participant] : participants_) {
        if (participant) {
            participant->Recover();
        }
    }
    
    if (tcc_manager_) {
        tcc_manager_->Recover();
    }
    
    std::cout << "[TransactionManager] Recovery completed" << std::endl;
}

TransactionManager::Stats TransactionManager::GetStats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stats_;
}

} // namespace percolator