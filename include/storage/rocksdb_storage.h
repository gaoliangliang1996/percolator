// include/storage/rocksdb_storage.h
#pragma once
#include "storage_interface.h"
#include <rocksdb/db.h>
#include <rocksdb/options.h>
#include <rocksdb/write_batch.h>
#include <rocksdb/slice.h>
#include <memory>
#include <string>
#include <mutex>
#include <shared_mutex>
#include <map>

namespace percolator {

// RocksDB 存储实现
class RocksDBStorage : public StorageInterface {
public:
    explicit RocksDBStorage(const std::string& db_path);
    ~RocksDBStorage() override;
    
    // StorageInterface 实现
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
    
private:
    std::string db_path_;
    std::unique_ptr<rocksdb::DB> db_;
    rocksdb::Options options_;
    
    // 列族句柄
    rocksdb::ColumnFamilyHandle* data_cf_;      // 数据列族
    rocksdb::ColumnFamilyHandle* lock_cf_;      // 锁列族
    rocksdb::ColumnFamilyHandle* write_cf_;     // 写记录列族
    
    // 锁缓存（用于快速查找）
    mutable std::shared_mutex lock_cache_mutex_;
    std::map<std::string, LockInfo> lock_cache_;
    
    // 辅助方法
    std::string EncodeDataKey(const std::string& key, Timestamp ts);
    std::string EncodeLockKey(const std::string& key);
    std::string EncodeWriteKey(const std::string& key, Timestamp start_ts);
    
    bool ParseDataKey(const std::string& encoded, std::string& key, Timestamp& ts);
    bool ParseWriteKey(const std::string& encoded, std::string& key, Timestamp& start_ts);
    
    void InitDB();
    void LoadLockCache();
    void UpdateLockCache(const LockInfo& lock);
    void RemoveFromLockCache(const std::string& key);
};

} // namespace percolator