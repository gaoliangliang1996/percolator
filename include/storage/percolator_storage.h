// percolator/include/storage/percolator_storage.h
#pragma once
#include "storage_interface.h"
#include "../lock/lock_manager.h"
#include <map>
#include <shared_mutex>

namespace percolator {

// Percolator 存储实现 (底层)
class PercolatorStorage : public StorageInterface {
public:
    PercolatorStorage();
    ~PercolatorStorage() override;
    
    // 存储接口实现
    Result<bool> Get(const std::string& key, std::string& value, Timestamp snapshot_ts) override;
    Result<bool> Put(const std::string& key, const std::string& value, Timestamp timestamp) override;
    Result<bool> Delete(const std::string& key, Timestamp timestamp) override;
    
    Result<bool> AddLock(const LockInfo& lock) override;
    Result<bool> RemoveLock(const std::string& key, Timestamp start_ts) override;
    Result<LockInfo> GetLock(const std::string& key) override;
    Result<int> RemoveLocksForTransaction(Timestamp start_ts) override;
    
    Result<bool> AddWriteRecord(const std::string& key, const WriteRecord& record) override;
    Result<WriteRecord> GetWriteRecord(const std::string& key) override;
    Result<bool> HasWriteConflict(const std::string& key, Timestamp start_ts) override;
    
    size_t GetKeyCount() const override;
    size_t GetLockCount() const override;
    
    // 调试
    void Clear();
    void PrintStats() const;
    
private:
    // 数据存储: key -> (timestamp -> DataVersion)
    std::map<std::string, std::map<Timestamp, DataVersion>> data_;
    
    // 锁管理器
    LockManager lock_manager_;
    
    // 写记录存储: key -> WriteRecord (按 commit_ts 排序)
    std::map<std::string, std::map<Timestamp, WriteRecord>> writes_;
    
    mutable std::shared_mutex data_mutex_;
    mutable std::shared_mutex write_mutex_;
    
    void CleanupOldVersions(const std::string& key, size_t max_versions = 10);
};

} // namespace percolator