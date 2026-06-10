// test/test_transaction.cpp
#include "../include/transaction/two_phase_commit.h"
#include "../include/storage/percolator_storage.h"
#include <iostream>
#include <cassert>

using namespace percolator;

int main() {
    std::cout << "\n========== Transaction Test ==========" << std::endl;
    
    auto storage = std::make_shared<PercolatorStorage>();
    TwoPhaseCommitCoordinator coordinator(storage);
    
    // 开始事务
    TransactionId txn_id = coordinator.BeginTransaction();
    std::cout << "✓ Began transaction: " << txn_id << std::endl;
    
    // 注册参与者
    coordinator.RegisterParticipant(txn_id, "node_1", {"key1", "key2"});
    coordinator.RegisterParticipant(txn_id, "node_2", {"key3"});
    
    // Prepare
    auto prepare_result = coordinator.Prepare(txn_id);
    assert(prepare_result.IsOk() && prepare_result.value);
    std::cout << "✓ Prepare phase completed" << std::endl;
    
    // Commit
    auto commit_result = coordinator.Commit(txn_id);
    assert(commit_result.IsOk() && commit_result.value);
    std::cout << "✓ Commit phase completed" << std::endl;
    
    auto status = coordinator.GetStatus(txn_id);
    assert(status == TPCStatus::COMMITTED);
    
    std::cout << "\n✅ All transaction tests passed!" << std::endl;
    
    return 0;
}