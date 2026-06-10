// include/transaction/tcc.h
#pragma once
#include "../common/types.h"
#include <functional>
#include <map>
#include <memory>
#include <chrono>
#include <mutex>
#include <atomic>

namespace percolator {

// TCC 操作结果
struct TCCOperationResult {
    bool success;
    std::string error_message;
    int64_t elapsed_ms;
    int retry_count;
};

// TCC 事务
class TCCTransaction {
public:
    TCCTransaction(const std::string& txn_id, int timeout_seconds = 30);
    ~TCCTransaction();
    
    // 注册业务操作
    void RegisterOperation(const std::string& operation_id,
                           const std::string& resource_id,
                           std::function<TCCOperationResult()> try_func,
                           std::function<TCCOperationResult()> confirm_func,
                           std::function<TCCOperationResult()> cancel_func,
                           int timeout_seconds = 30,
                           int max_retries = 3);
    
    // 执行 Try 阶段
    bool Try();
    
    // 执行 Confirm 阶段
    bool Confirm();
    
    // 执行 Cancel 阶段
    bool Cancel();
    
    // 状态查询
    enum class Status {
        INIT, TRYING, TRY_SUCCESS, TRY_FAILED,
        CONFIRMING, CONFIRMED, CONFIRM_FAILED,
        CANCELLING, CANCELLED, CANCEL_FAILED
    };
    Status GetStatus() const { return status_; }
    std::string GetTxnId() const { return txn_id_; }
    
    // 重试
    void RetryFailedOperations();
    bool IsExpired() const;
    
private:
    struct Operation {
        std::string operation_id;
        std::string resource_id;
        std::function<TCCOperationResult()> try_func;
        std::function<TCCOperationResult()> confirm_func;
        std::function<TCCOperationResult()> cancel_func;
        int timeout_seconds;
        int max_retries;
        std::chrono::steady_clock::time_point created_at;
    };
    
    std::string txn_id_;
    Status status_;
    std::map<std::string, Operation> operations_;
    std::vector<std::string> try_success_ops_;
    std::vector<std::string> confirm_success_ops_;
    std::chrono::steady_clock::time_point created_at_;
    int default_timeout_;
    mutable std::mutex mutex_;
    
    bool ExecuteTry(Operation& op);
    bool ExecuteConfirm(Operation& op);
    bool ExecuteCancel(Operation& op);
};

// TCC 管理器
class TCCManager {
public:
    TCCManager();
    ~TCCManager();
    
    std::shared_ptr<TCCTransaction> Begin(int timeout_seconds = 30);
    bool Commit(std::shared_ptr<TCCTransaction> txn);
    bool Rollback(std::shared_ptr<TCCTransaction> txn);
    void Recover();
    
private:
    std::map<std::string, std::weak_ptr<TCCTransaction>> transactions_;
    mutable std::mutex mutex_;
    std::atomic<uint64_t> txn_counter_{0};
};

} // namespace percolator