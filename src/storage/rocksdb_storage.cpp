// src/storage/rocksdb_storage.cpp
#include "../../include/storage/rocksdb_storage.h"
#include <iostream>
#include <sstream>
#include <vector>

namespace percolator {

// 编码/解码辅助函数
static std::string EncodeUint64(uint64_t v) {
    std::string buf(8, '\0');
    for (int i = 0; i < 8; i++) {
        buf[i] = static_cast<char>(v >> (i * 8));
    }
    return buf;
}

static uint64_t DecodeUint64(const std::string& s) {
    uint64_t v = 0;
    for (size_t i = 0; i < 8 && i < s.size(); i++) {
        v |= static_cast<uint64_t>(static_cast<uint8_t>(s[i])) << (i * 8);
    }
    return v;
}

RocksDBStorage::RocksDBStorage(const std::string& db_path) 
    : db_path_(db_path), data_cf_(nullptr), lock_cf_(nullptr), write_cf_(nullptr) {
    InitDB();
    LoadLockCache();
    std::cout << "[RocksDBStorage] Initialized at " << db_path << std::endl;
}

RocksDBStorage::~RocksDBStorage() {
    if (db_) {
        if (data_cf_) db_->DestroyColumnFamilyHandle(data_cf_);
        if (lock_cf_) db_->DestroyColumnFamilyHandle(lock_cf_);
        if (write_cf_) db_->DestroyColumnFamilyHandle(write_cf_);
        db_->Close();
    }
}

void RocksDBStorage::InitDB() {
    // 配置 RocksDB 选项
    options_.create_if_missing = true;
    options_.IncreaseParallelism(4);
    options_.OptimizeLevelStyleCompaction();
    
    // 列族名称
    std::vector<std::string> cf_names = {"default", "data", "locks", "writes"};
    std::vector<rocksdb::ColumnFamilyDescriptor> cf_descs;
    
    for (const auto& name : cf_names) {
        cf_descs.emplace_back(name, rocksdb::ColumnFamilyOptions());
    }
    
    // 打开数据库
    std::vector<rocksdb::ColumnFamilyHandle*> handles;
    rocksdb::Status status = rocksdb::DB::Open(options_, db_path_, cf_descs, &handles, &db_);
    
    if (!status.ok()) {
        std::cerr << "[RocksDBStorage] Failed to open DB: " << status.ToString() << std::endl;
        return;
    }
    
    // 获取列族句柄
    for (size_t i = 0; i < handles.size(); i++) {
        if (cf_names[i] == "data") data_cf_ = handles[i];
        else if (cf_names[i] == "locks") lock_cf_ = handles[i];
        else if (cf_names[i] == "writes") write_cf_ = handles[i];
    }
}

std::string RocksDBStorage::EncodeDataKey(const std::string& key, Timestamp ts) {
    return key + "\x00" + EncodeUint64(ts);
}

std::string RocksDBStorage::EncodeLockKey(const std::string& key) {
    return key;
}

std::string RocksDBStorage::EncodeWriteKey(const std::string& key, Timestamp start_ts) {
    return key + "\x00" + EncodeUint64(start_ts);
}

// ============== 数据操作 ==============

Result<bool> RocksDBStorage::Get(const std::string& key, std::string& value, Timestamp snapshot_ts) {
    std::string prefix = key + "\x00";
    std::string upper_bound = key + "\x00\xff\xff\xff\xff\xff\xff\xff\xff";
    
    rocksdb::ReadOptions read_opts;
    read_opts.snapshot = nullptr;
    
    rocksdb::Iterator* it = db_->NewIterator(read_opts, data_cf_);
    it->Seek(prefix);
    
    std::string best_value;
    Timestamp best_ts = 0;
    
    while (it->Valid() && it->key().starts_with(prefix)) {
        std::string key_str = it->key().ToString();
        Timestamp ts = DecodeUint64(key_str.substr(key.size() + 1));
        
        if (ts <= snapshot_ts && ts > best_ts) {
            best_ts = ts;
            best_value = it->value().ToString();
        }
        it->Next();
    }
    
    delete it;
    
    if (best_ts > 0) {
        value = best_value;
        return Result<bool>(true);
    }
    
    return Result<bool>(false);
}

Result<bool> RocksDBStorage::Put(const std::string& key, const std::string& value, Timestamp timestamp) {
    std::string data_key = EncodeDataKey(key, timestamp);
    rocksdb::Status status = db_->Put(rocksdb::WriteOptions(), data_cf_, data_key, value);
    
    if (status.ok()) {
        return Result<bool>(true);
    }
    return Result<bool>(ErrorCode::IO_ERROR, status.ToString());
}

Result<bool> RocksDBStorage::Delete(const std::string& key, Timestamp timestamp) {
    std::string data_key = EncodeDataKey(key, timestamp);
    rocksdb::Status status = db_->Put(rocksdb::WriteOptions(), data_cf_, data_key, "");
    
    if (status.ok()) {
        return Result<bool>(true);
    }
    return Result<bool>(ErrorCode::IO_ERROR, status.ToString());
}

// ============== 锁操作 ==============

Result<bool> RocksDBStorage::AddLock(const LockInfo& lock) {
    std::string lock_key = EncodeLockKey(lock.key);
    
    // 检查是否存在
    std::string existing;
    rocksdb::Status status = db_->Get(rocksdb::ReadOptions(), lock_cf_, lock_key, &existing);
    
    if (status.ok()) {
        // 解析现有锁
        LockInfo existing_lock;
        // 简单解析（实际应该完整解析）
        return Result<bool>(ErrorCode::LOCK_FAILED, "Lock already exists");
    }
    
    // 序列化锁信息
    std::string lock_value;
    // 简化：只存储 owner 和 timestamp
    lock_value = lock.owner_id + "\x00" + std::to_string(lock.start_timestamp);
    
    status = db_->Put(rocksdb::WriteOptions(), lock_cf_, lock_key, lock_value);
    
    if (status.ok()) {
        UpdateLockCache(lock);
        return Result<bool>(true);
    }
    
    return Result<bool>(ErrorCode::IO_ERROR, status.ToString());
}

Result<bool> RocksDBStorage::RemoveLock(const std::string& key, Timestamp start_ts) {
    std::string lock_key = EncodeLockKey(key);
    rocksdb::Status status = db_->Delete(rocksdb::WriteOptions(), lock_cf_, lock_key);
    
    if (status.ok()) {
        RemoveFromLockCache(key);
        return Result<bool>(true);
    }
    
    return Result<bool>(false);
}

Result<LockInfo> RocksDBStorage::GetLock(const std::string& key) {
    // 先从缓存读取
    {
        std::shared_lock<std::shared_mutex> lock(lock_cache_mutex_);
        auto it = lock_cache_.find(key);
        if (it != lock_cache_.end()) {
            return Result<LockInfo>(it->second);
        }
    }
    
    // 从 DB 读取
    std::string lock_key = EncodeLockKey(key);
    std::string value;
    rocksdb::Status status = db_->Get(rocksdb::ReadOptions(), lock_cf_, lock_key, &value);
    
    if (!status.ok()) {
        return Result<LockInfo>(ErrorCode::NOT_FOUND, "Lock not found");
    }
    
    // 解析锁信息（简化）
    LockInfo lock;
    lock.key = key;
    // 解析 value...
    
    return Result<LockInfo>(lock);
}

Result<int> RocksDBStorage::RemoveLocksForTransaction(Timestamp start_ts) {
    int removed = 0;
    
    // 遍历所有锁
    rocksdb::ReadOptions read_opts;
    rocksdb::Iterator* it = db_->NewIterator(read_opts, lock_cf_);
    
    for (it->SeekToFirst(); it->Valid(); it->Next()) {
        std::string key = it->key().ToString();
        // 检查是否属于该事务（简化）
        // 实际应该解析锁信息
        RemoveFromLockCache(key);
        db_->Delete(rocksdb::WriteOptions(), lock_cf_, key);
        removed++;
    }
    
    delete it;
    return Result<int>(removed);
}

// ============== 写记录操作 ==============

Result<bool> RocksDBStorage::AddWriteRecord(const std::string& key, const WriteRecord& record) {
    std::string write_key = EncodeWriteKey(key, record.start_timestamp);
    std::string write_value = std::to_string(record.commit_timestamp) + "\x00" + record.value;
    
    rocksdb::Status status = db_->Put(rocksdb::WriteOptions(), write_cf_, write_key, write_value);
    
    if (status.ok()) {
        return Result<bool>(true);
    }
    return Result<bool>(ErrorCode::IO_ERROR, status.ToString());
}

Result<WriteRecord> RocksDBStorage::GetWriteRecord(const std::string& key) {
    std::string prefix = key + "\x00";
    rocksdb::ReadOptions read_opts;
    rocksdb::Iterator* it = db_->NewIterator(read_opts, write_cf_);
    
    it->SeekToLast();  // 获取最新
    WriteRecord record;
    bool found = false;
    
    while (it->Valid()) {
        std::string key_str = it->key().ToString();
        if (key_str.rfind(prefix, 0) == 0) {
            // 解析
            found = true;
            break;
        }
        it->Prev();
    }
    
    delete it;
    
    if (found) {
        return Result<WriteRecord>(record);
    }
    return Result<WriteRecord>(ErrorCode::NOT_FOUND, "No write record");
}

Result<bool> RocksDBStorage::HasWriteConflict(const std::string& key, Timestamp start_ts) {
    std::string prefix = key + "\x00";
    rocksdb::ReadOptions read_opts;
    rocksdb::Iterator* it = db_->NewIterator(read_opts, write_cf_);
    
    it->Seek(prefix);
    
    while (it->Valid() && it->key().starts_with(prefix)) {
        std::string key_str = it->key().ToString();
        size_t pos = key_str.find('\x00', key.size() + 1);
        if (pos != std::string::npos) {
            Timestamp ts = DecodeUint64(key_str.substr(key.size() + 1));
            if (ts >= start_ts) {
                delete it;
                return Result<bool>(true);
            }
        }
        it->Next();
    }
    
    delete it;
    return Result<bool>(false);
}

// ============== 统计和缓存 ==============

size_t RocksDBStorage::GetKeyCount() const {
    // 简化：返回缓存大小
    return lock_cache_.size();
}

size_t RocksDBStorage::GetLockCount() const {
    std::shared_lock<std::shared_mutex> lock(lock_cache_mutex_);
    return lock_cache_.size();
}

void RocksDBStorage::LoadLockCache() {
    std::unique_lock<std::shared_mutex> lock(lock_cache_mutex_);
    lock_cache_.clear();
    
    rocksdb::ReadOptions read_opts;
    rocksdb::Iterator* it = db_->NewIterator(read_opts, lock_cf_);
    
    for (it->SeekToFirst(); it->Valid(); it->Next()) {
        std::string key = it->key().ToString();
        LockInfo info;
        info.key = key;
        lock_cache_[key] = info;
    }
    
    delete it;
}

void RocksDBStorage::UpdateLockCache(const LockInfo& lock) {
    std::unique_lock<std::shared_mutex> lock_guard(lock_cache_mutex_);
    lock_cache_[lock.key] = lock;
}

void RocksDBStorage::RemoveFromLockCache(const std::string& key) {
    std::unique_lock<std::shared_mutex> lock_guard(lock_cache_mutex_);
    lock_cache_.erase(key);
}

} // namespace percolator