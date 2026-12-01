#ifndef STORAGE_H
#define STORAGE_H

#include <string>
#include <unordered_map>
#include <chrono>
#include <cstddef>

class Storage {
private:
    struct Entry {
        std::string value;
        bool hasExpiration = false;
        std::chrono::system_clock::time_point expiresAt;
    };

    std::unordered_map<std::string, Entry> data;

    bool isExpired(const Entry& entry) const;

public:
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
