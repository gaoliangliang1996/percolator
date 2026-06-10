// test/test_storage.cpp
#include "../include/storage/percolator_storage.h"
#include <iostream>
#include <cassert>

using namespace percolator;

int main() {
    std::cout << "\n========== Storage Test ==========" << std::endl;
    
    PercolatorStorage storage;
    
    // 测试 Put 和 Get
    storage.Put("key1", "value1", 100);
    storage.Put("key2", "value2", 101);
    
    std::string value;
    auto result = storage.Get("key1", value, 150);
    assert(result.IsOk() && result.value);
    assert(value == "value1");
    std::cout << "✓ Put/Get test passed" << std::endl;
    
    // 测试 Delete
    storage.Delete("key1", 200);
    result = storage.Get("key1", value, 250);
    assert(result.IsOk() && !result.value);
    std::cout << "✓ Delete test passed" << std::endl;
    
    // 测试 MVCC
    storage.Put("key3", "version1", 100);
    storage.Put("key3", "version2", 200);
    
    result = storage.Get("key3", value, 150);
    assert(value == "version1");
    
    result = storage.Get("key3", value, 250);
    assert(value == "version2");
    std::cout << "✓ MVCC test passed" << std::endl;
    
    storage.PrintStats();
    std::cout << "\n✅ All storage tests passed!" << std::endl;
    
    return 0;
}