// test/test_integration.cpp
#include "../include/integration/transaction_manager.h"
#include "../include/storage/percolator_storage.h"
#include <iostream>
#include <cassert>
#include <thread>

using namespace percolator;

void print_separator(const std::string& title) {
    std::cout << "\n========================================" << std::endl;
    std::cout << title << std::endl;
    std::cout << "========================================" << std::endl;
}

// 测试：完整流程
void test_complete_flow() {
    print_separator("Test: Complete Flow");
    
    auto storage = std::make_shared<PercolatorStorage>();
    TransactionManager tm;
    
    std::vector<NodeId> participants = {"node_1", "node_2", "node_3"};
    auto init_result = tm.Initialize(participants, storage);
    assert(init_result.IsOk());
    std::cout << "✓ Initialized" << std::endl;
    
    // 测试互斥锁
    auto lock = tm.GetMutexLock("resource:test");
    auto lock_result = lock->Lock("client_1", 5000);
    assert(lock_result.IsOk() && lock_result.value);
    std::cout << "✓ Distributed lock acquired" << std::endl;
    
    // 测试 2PC 事务
    TransactionId txn_id = tm.Begin2PC();
    auto add_result = tm.Add2PCWrite(txn_id, "node_1", "test_key", "test_value");
    assert(add_result.IsOk());
    
    auto commit_result = tm.Commit2PC(txn_id);
    assert(commit_result.IsOk());
    std::cout << "✓ 2PC transaction committed" << std::endl;
    
    lock->Unlock("client_1");
    std::cout << "✓ Lock released" << std::endl;
    
    auto stats = tm.GetStats();
    std::cout << "\nStats: 2PC total=" << stats.tpc_total 
              << " committed=" << stats.tpc_committed << std::endl;
    
    storage->PrintStats();
}

// 测试：TCC 事务
void test_tcc_flow() {
    print_separator("Test: TCC Flow");
    
    auto storage = std::make_shared<PercolatorStorage>();
    TransactionManager tm;
    
    std::vector<NodeId> participants = {"node_1"};
    tm.Initialize(participants, storage);
    
    auto txn = tm.BeginTCC();
    
    bool try_executed = false;
    bool confirm_executed = false;
    
    txn->RegisterOperation(
        "test_op",
        "resource:test",
        [&try_executed]() -> TCCOperationResult {
            try_executed = true;
            return {true, "", 10, 0};
        },
        [&confirm_executed]() -> TCCOperationResult {
            confirm_executed = true;
            return {true, "", 10, 0};
        },
        []() -> TCCOperationResult {
            return {true, "", 10, 0};
        }
    );
    
    auto commit_result = tm.CommitTCC(txn);
    assert(commit_result.IsOk());
    assert(try_executed);
    assert(confirm_executed);
    
    std::cout << "✓ TCC transaction committed" << std::endl;
}

// 测试：读写锁
void test_read_write_lock() {
    print_separator("Test: Read-Write Lock");
    
    auto storage = std::make_shared<PercolatorStorage>();
    TransactionManager tm;
    
    std::vector<NodeId> participants = {"node_1"};
    tm.Initialize(participants, storage);
    
    // GetReadWriteLock 返回具体的 ReadWriteLock 类型
    auto rwlock = tm.GetReadWriteLock("resource:rw");
    
    // 读锁可以共享
    auto r1 = rwlock->LockRead("reader_1", 5000);
    auto r2 = rwlock->LockRead("reader_2", 5000);
    assert(r1.IsOk() && r1.value);
    assert(r2.IsOk() && r2.value);
    std::cout << "✓ Read locks acquired (shared)" << std::endl;
    
    // 写锁不能同时获取
    auto w = rwlock->LockWrite("writer", 5000);
    assert(w.IsOk() && !w.value);
    std::cout << "✓ Write lock blocked as expected" << std::endl;
    
    // 释放读锁
    rwlock->UnlockRead("reader_1");
    rwlock->UnlockRead("reader_2");
    
    // 写锁可以获取
    w = rwlock->LockWrite("writer", 5000);
    assert(w.IsOk() && w.value);
    std::cout << "✓ Write lock acquired after reads released" << std::endl;
    
    rwlock->UnlockWrite("writer");
    std::cout << "✓ Read-write lock test passed" << std::endl;
}

// 测试：可重入锁
void test_reentrant_lock() {
    print_separator("Test: Reentrant Lock");
    
    auto storage = std::make_shared<PercolatorStorage>();
    TransactionManager tm;
    
    std::vector<NodeId> participants = {"node_1"};
    tm.Initialize(participants, storage);
    
    auto lock = tm.GetReentrantLock("resource:reentrant");
    
    auto r1 = lock->Lock("client_1", 5000);
    auto r2 = lock->Lock("client_1", 5000);
    assert(r1.IsOk() && r1.value);
    assert(r2.IsOk() && r2.value);
    std::cout << "✓ Reentrant lock acquired twice" << std::endl;
    
    auto u1 = lock->Unlock("client_1");
    auto u2 = lock->Unlock("client_1");
    assert(u1.IsOk() && u1.value);
    assert(u2.IsOk() && u2.value);
    std::cout << "✓ Reentrant lock released" << std::endl;
}

int main() {
    std::cout << "\n========================================" << std::endl;
    std::cout << "     PERCOLATOR INTEGRATION TESTS" << std::endl;
    std::cout << "========================================" << std::endl;
    
    test_complete_flow();
    test_tcc_flow();
    test_read_write_lock();
    test_reentrant_lock();
    
    print_separator("ALL TESTS PASSED!");
    
    return 0;
}