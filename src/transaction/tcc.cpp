// src/transaction/tcc.cpp
#include "../../include/transaction/tcc.h"
#include <iostream>
#include <thread>

namespace percolator {

// ============== TCCTransaction 实现 ==============

TCCTransaction::TCCTransaction(const std::string& txn_id, int timeout_seconds)
    : txn_id_(txn_id), status_(Status::INIT), 
      created_at_(std::chrono::steady_clock::now()), default_timeout_(timeout_seconds) {
    std::cout << "[TCC] Transaction " << txn_id_ << " created" << std::endl;
}

TCCTransaction::~TCCTransaction() {
    std::cout << "[TCC] Transaction " << txn_id_ << " destroyed" << std::endl;
}

void TCCTransaction::RegisterOperation(const std::string& operation_id,
                                        const std::string& resource_id,
                                        std::function<TCCOperationResult()> try_func,
                                        std::function<TCCOperationResult()> confirm_func,
                                        std::function<TCCOperationResult()> cancel_func,
                                        int timeout_seconds,
                                        int max_retries) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    Operation op;
    op.operation_id = operation_id;
    op.resource_id = resource_id;
    op.try_func = try_func;
    op.confirm_func = confirm_func;
    op.cancel_func = cancel_func;
    op.timeout_seconds = timeout_seconds;
    op.max_retries = max_retries;
    op.created_at = std::chrono::steady_clock::now();
    
    operations_[operation_id] = op;
    
    std::cout << "[TCC] Registered operation " << operation_id 
              << " for transaction " << txn_id_ << std::endl;
}

bool TCCTransaction::Try() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (status_ != Status::INIT) {
        return false;
    }
    
    status_ = Status::TRYING;
    std::cout << "[TCC] Transaction " << txn_id_ << " starting Try phase" << std::endl;
    
    try_success_ops_.clear();
    
    for (auto& [op_id, op] : operations_) {
        if (ExecuteTry(op)) {
            try_success_ops_.push_back(op_id);
            std::cout << "[TCC] Try succeeded for " << op_id << std::endl;
        } else {
            std::cerr << "[TCC] Try failed for " << op_id << std::endl;
            status_ = Status::TRY_FAILED;
            Cancel();
            return false;
        }
    }
    
    status_ = Status::TRY_SUCCESS;
    std::cout << "[TCC] Try phase completed for transaction " << txn_id_ << std::endl;
    return true;
}

bool TCCTransaction::Confirm() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (status_ != Status::TRY_SUCCESS) {
        return false;
    }
    
    status_ = Status::CONFIRMING;
    std::cout << "[TCC] Transaction " << txn_id_ << " starting Confirm phase" << std::endl;
    
    confirm_success_ops_.clear();
    bool all_success = true;
    
    for (const auto& op_id : try_success_ops_) {
        auto it = operations_.find(op_id);
        if (it == operations_.end()) continue;
        
        if (ExecuteConfirm(it->second)) {
            confirm_success_ops_.push_back(op_id);
            std::cout << "[TCC] Confirm succeeded for " << op_id << std::endl;
        } else {
            std::cerr << "[TCC] Confirm failed for " << op_id << std::endl;
            all_success = false;
        }
    }
    
    if (all_success) {
        status_ = Status::CONFIRMED;
        std::cout << "[TCC] Confirm phase completed for transaction " << txn_id_ << std::endl;
        return true;
    } else {
        status_ = Status::CONFIRM_FAILED;
        return false;
    }
}

bool TCCTransaction::Cancel() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (status_ != Status::TRY_FAILED && status_ != Status::CONFIRM_FAILED) {
        return false;
    }
    
    status_ = Status::CANCELLING;
    std::cout << "[TCC] Transaction " << txn_id_ << " starting Cancel phase" << std::endl;
    
    bool all_success = true;
    for (auto it = try_success_ops_.rbegin(); it != try_success_ops_.rend(); ++it) {
        auto op_it = operations_.find(*it);
        if (op_it == operations_.end()) continue;
        
        if (ExecuteCancel(op_it->second)) {
            std::cout << "[TCC] Cancel succeeded for " << *it << std::endl;
        } else {
            std::cerr << "[TCC] Cancel failed for " << *it << std::endl;
            all_success = false;
        }
    }
    
    if (all_success) {
        status_ = Status::CANCELLED;
        std::cout << "[TCC] Cancel phase completed for transaction " << txn_id_ << std::endl;
        return true;
    } else {
        status_ = Status::CANCEL_FAILED;
        return false;
    }
}

void TCCTransaction::RetryFailedOperations() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (status_ == Status::CONFIRM_FAILED) {
        for (auto& [op_id, op] : operations_) {
            bool already_confirmed = false;
            for (const auto& confirmed : confirm_success_ops_) {
                if (confirmed == op_id) {
                    already_confirmed = true;
                    break;
                }
            }
            
            if (!already_confirmed && ExecuteConfirm(op)) {
                confirm_success_ops_.push_back(op_id);
            }
        }
        
        if (confirm_success_ops_.size() == try_success_ops_.size()) {
            status_ = Status::CONFIRMED;
        }
    }
}

bool TCCTransaction::IsExpired() const {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
        now - created_at_).count();
    return elapsed > default_timeout_;
}

bool TCCTransaction::ExecuteTry(Operation& op) {
    int retry = 0;
    while (retry <= op.max_retries) {
        auto result = op.try_func();
        if (result.success) {
            return true;
        }
        retry++;
        if (retry <= op.max_retries) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100 * retry));
        }
    }
    return false;
}

bool TCCTransaction::ExecuteConfirm(Operation& op) {
    int retry = 0;
    while (retry <= op.max_retries) {
        auto result = op.confirm_func();
        if (result.success) {
            return true;
        }
        retry++;
        if (retry <= op.max_retries) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100 * retry));
        }
    }
    return false;
}

bool TCCTransaction::ExecuteCancel(Operation& op) {
    int retry = 0;
    while (retry <= op.max_retries) {
        auto result = op.cancel_func();
        if (result.success) {
            return true;
        }
        retry++;
        if (retry <= op.max_retries) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100 * retry));
        }
    }
    return false;
}

// ============== TCCManager 实现 ==============

TCCManager::TCCManager() {
    std::cout << "[TCCManager] Initialized" << std::endl;
}

TCCManager::~TCCManager() {
    std::cout << "[TCCManager] Shutdown" << std::endl;
}

std::shared_ptr<TCCTransaction> TCCManager::Begin(int timeout_seconds) {
    std::string txn_id = "tcc_" + std::to_string(++txn_counter_);
    auto txn = std::make_shared<TCCTransaction>(txn_id, timeout_seconds);
    
    std::lock_guard<std::mutex> lock(mutex_);
    transactions_[txn_id] = txn;
    
    return txn;
}

bool TCCManager::Commit(std::shared_ptr<TCCTransaction> txn) {
    if (!txn) return false;
    
    if (!txn->Try()) {
        return false;
    }
    
    return txn->Confirm();
}

bool TCCManager::Rollback(std::shared_ptr<TCCTransaction> txn) {
    if (!txn) return false;
    return txn->Cancel();
}

void TCCManager::Recover() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    for (auto& [id, weak_txn] : transactions_) {
        auto txn = weak_txn.lock();
        if (txn) {
            txn->RetryFailedOperations();
        }
    }
}

} // namespace percolator