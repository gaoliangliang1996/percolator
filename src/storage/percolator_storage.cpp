// src/storage/percolator_storage.cpp
#include "../../include/storage/percolator_storage.h"
#include <iostream>

namespace percolator {

PercolatorStorage::PercolatorStorage() {
    std::cout << "[PercolatorStorage] Initialized" << std::endl;
}

PercolatorStorage::~PercolatorStorage() {
    std::cout << "[PercolatorStorage] Shutdown" << std::endl;
}

Result<bool> PercolatorStorage::Get(const std::string& key, std::string& value, Timestamp snapshot_ts) {
    std::shared_lock<std::shared_mutex> lock(data_mutex_);
    
    auto it = data_.find(key);
    if (it == data_.end()) {
        return Result<bool>(false);
    }
    
    // 找到小于等于 snapshot_ts 的最新版本
    const auto& versions = it->second;
    for (auto rit = versions.rbegin(); rit != versions.rend(); ++rit) {
        if (rit->first <= snapshot_ts && !rit->second.is_deleted) {
            value = rit->second.value;
            return Result<bool>(true);
        }
    }
    
    return Result<bool>(false);
}

Result<bool> PercolatorStorage::Put(const std::string& key, const std::string& value, Timestamp timestamp) {
    std::unique_lock<std::shared_mutex> lock(data_mutex_);
    
    data_[key][timestamp] = DataVersion(value, timestamp, false);
    CleanupOldVersions(key);
    
    return Result<bool>(true);
}

Result<bool> PercolatorStorage::Delete(const std::string& key, Timestamp timestamp) {
    std::unique_lock<std::shared_mutex> lock(data_mutex_);
    
    data_[key][timestamp] = DataVersion("", timestamp, true);
    return Result<bool>(true);
}

Result<bool> PercolatorStorage::AddLock(const LockInfo& lock) {
    return lock_manager_.AddLock(lock);
}

Result<bool> PercolatorStorage::RemoveLock(const std::string& key, Timestamp start_ts) {
    return lock_manager_.RemoveLock(key, start_ts);
}

Result<LockInfo> PercolatorStorage::GetLock(const std::string& key) {
    return lock_manager_.GetLock(key);
}

Result<int> PercolatorStorage::RemoveLocksForTransaction(Timestamp start_ts) {
    return lock_manager_.RemoveLocksForTransaction(start_ts);
}

Result<bool> PercolatorStorage::AddWriteRecord(const std::string& key, const WriteRecord& record) {
    std::unique_lock<std::shared_mutex> lock(write_mutex_);
    
    writes_[key][record.commit_timestamp] = record;
    
    // 同时写入数据
    if (!record.is_delete) {
        Put(key, record.value, record.commit_timestamp);
    } else {
        Delete(key, record.commit_timestamp);
    }
    
    return Result<bool>(true);
}

Result<WriteRecord> PercolatorStorage::GetWriteRecord(const std::string& key) {
    std::shared_lock<std::shared_mutex> lock(write_mutex_);
    
    auto it = writes_.find(key);
    if (it == writes_.end()) {
        return Result<WriteRecord>(ErrorCode::NOT_FOUND, "No write record");
    }
    
    if (it->second.empty()) {
        return Result<WriteRecord>(ErrorCode::NOT_FOUND, "No write record");
    }
    
    auto last = it->second.rbegin();
    return Result<WriteRecord>(last->second);
}

Result<bool> PercolatorStorage::HasWriteConflict(const std::string& key, Timestamp start_ts) {
    std::shared_lock<std::shared_mutex> lock(write_mutex_);
    
    auto it = writes_.find(key);
    if (it == writes_.end()) {
        return Result<bool>(false);
    }
    
    for (const auto& [ts, record] : it->second) {
        if (record.commit_timestamp >= start_ts) {
            return Result<bool>(true);
        }
    }
    
    return Result<bool>(false);
}

size_t PercolatorStorage::GetKeyCount() const {
    std::shared_lock<std::shared_mutex> lock(data_mutex_);
    return data_.size();
}

size_t PercolatorStorage::GetLockCount() const {
    return lock_manager_.GetLockCount();
}

void PercolatorStorage::Clear() {
    std::unique_lock<std::shared_mutex> data_lock(data_mutex_);
    std::unique_lock<std::shared_mutex> write_lock(write_mutex_);
    
    data_.clear();
    writes_.clear();
    // lock_manager_ 需要单独清理
}

void PercolatorStorage::PrintStats() const {
    std::shared_lock<std::shared_mutex> data_lock(data_mutex_);
    std::shared_lock<std::shared_mutex> write_lock(write_mutex_);
    
    std::cout << "\n=== PercolatorStorage Stats ===" << std::endl;
    std::cout << "Data keys: " << data_.size() << std::endl;
    std::cout << "Write records: " << writes_.size() << std::endl;
    std::cout << "Locks: " << lock_manager_.GetLockCount() << std::endl;
    
    size_t total_versions = 0;
    for (const auto& [key, versions] : data_) {
        total_versions += versions.size();
    }
    std::cout << "Total versions: " << total_versions << std::endl;
}

void PercolatorStorage::CleanupOldVersions(const std::string& key, size_t max_versions) {
    auto it = data_.find(key);
    if (it == data_.end()) return;
    
    auto& versions = it->second;
    while (versions.size() > max_versions) {
        auto first = versions.begin();
        versions.erase(first);
    }
}

} // namespace percolator