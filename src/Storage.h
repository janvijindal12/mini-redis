#ifndef STORAGE_H
#define STORAGE_H

#include <string>
#include <unordered_map>
#include <chrono>
#include <cstddef>
#include <list>
#include <limits>
#include <mutex>

class Storage {
private:
    struct Entry {
        std::string value;
        bool hasExpiration = false;
        std::chrono::system_clock::time_point expiresAt;
        std::list<std::string>::iterator lruPosition;
    };

    std::unordered_map<std::string, Entry> data;
    std::list<std::string> lru;
    std::size_t maxMemoryBytes;
    std::size_t currentMemoryBytes = 0;
    mutable std::mutex storageMutex;

    bool isExpired(const Entry& entry) const;
    void removeEntry(std::unordered_map<std::string, Entry>::iterator it);
    void makeRecentlyUsed(std::unordered_map<std::string, Entry>::iterator it);
    void removeExpired();
    std::size_t entryMemory(const std::string& key, const std::string& value) const;

public:
    explicit Storage(std::size_t memoryLimit = std::numeric_limits<std::size_t>::max());

    void set(const std::string& key, const std::string& value);
    void set(const std::string& key, const std::string& value, int ttlSeconds);

    bool get(const std::string& key, std::string& value);
    bool exists(const std::string& key);
    bool remove(const std::string& key);

    long long ttl(const std::string& key);
    bool expire(const std::string& key, int seconds);
    bool persist(const std::string& key);

    std::size_t size();
    std::size_t memoryUsage();

    bool save(const std::string& filename);
    bool load(const std::string& filename);
};

#endif
