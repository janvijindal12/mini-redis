#include "Storage.h"

#include <cstdio>
#include <fstream>
#include <iomanip>
#include <utility>
#include <sstream>

using namespace std;
using namespace chrono;

Storage::Storage(size_t memoryLimit)
    : maxMemoryBytes(memoryLimit) {}

bool Storage::isExpired(const Entry& entry) const {
    return entry.hasExpiration &&
           system_clock::now() >= entry.expiresAt;
}

size_t Storage::entryMemory(const string& key, const string& value) const {
    return key.size() + value.size();
}

void Storage::removeEntry(unordered_map<string, Entry>::iterator it) {
    currentMemoryBytes -= entryMemory(it->first, it->second.value);
    lru.erase(it->second.lruPosition);
    data.erase(it);
}

void Storage::makeRecentlyUsed(unordered_map<string, Entry>::iterator it) {
    lru.splice(lru.begin(), lru, it->second.lruPosition);
    it->second.lruPosition = lru.begin();
}

void Storage::removeExpired() {
    for (auto it = data.begin(); it != data.end();) {
        if (isExpired(it->second)) {
            auto current = it++;
            removeEntry(current);
        } else {
            ++it;
        }
    }
}

void Storage::set(const string& key, const string& value) {
    lock_guard<mutex> lock(storageMutex);
    auto existing = data.find(key);
    size_t required = entryMemory(key, value);

    if (required > maxMemoryBytes) return;

    if (existing != data.end()) {
        removeEntry(existing);
    }

if (currentMemoryBytes > maxMemoryBytes - required) {
        removeExpired();
        while (currentMemoryBytes > maxMemoryBytes - required) {
            auto leastRecentlyUsed = data.find(lru.back());
            removeEntry(leastRecentlyUsed);
        }
    }

    lru.push_front(key);

    Entry entry;
    entry.value = value;
    entry.lruPosition = lru.begin();

    data.emplace(key, std::move(entry));
    currentMemoryBytes += required;
}

void Storage::set(const string& key, const string& value, int ttlSeconds) {
    lock_guard<mutex> lock(storageMutex);
    if (ttlSeconds <= 0) return;

    auto existing = data.find(key);
    size_t required = entryMemory(key, value);

    if (required > maxMemoryBytes) return;

    if (existing != data.end()) {
        removeEntry(existing);
    }

if (currentMemoryBytes > maxMemoryBytes - required) {
        removeExpired();
        while (currentMemoryBytes > maxMemoryBytes - required) {
            auto leastRecentlyUsed = data.find(lru.back());
            removeEntry(leastRecentlyUsed);
        }
    }

    lru.push_front(key);

    Entry entry;
    entry.value = value;
    entry.hasExpiration = true;
    entry.expiresAt = system_clock::now() + seconds(ttlSeconds);
    entry.lruPosition = lru.begin();

    data.emplace(key, std::move(entry));
    currentMemoryBytes += required;
}

bool Storage::get(const string& key, string& value) {
    lock_guard<mutex> lock(storageMutex);
    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        removeEntry(it);
        return false;
    }

    value = it->second.value;
    makeRecentlyUsed(it);
    return true;
}

bool Storage::exists(const string& key) {
    lock_guard<mutex> lock(storageMutex);

    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        removeEntry(it);
        return false;
    }

    makeRecentlyUsed(it);
    return true;
}

bool Storage::remove(const string& key) {
    lock_guard<mutex> lock(storageMutex);
    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        removeEntry(it);
        return false;
    }

    removeEntry(it);
    return true;
}

long long Storage::ttl(const string& key) {
    lock_guard<mutex> lock(storageMutex);
    auto it = data.find(key);

    if (it == data.end()) return -2;

    if (isExpired(it->second)) {
        removeEntry(it);
        return -2;
    }

    if (!it->second.hasExpiration) return -1;

    return duration_cast<seconds>(
        it->second.expiresAt - system_clock::now()
    ).count();
}

bool Storage::expire(const string& key, int secondsValue) {
    lock_guard<mutex> lock(storageMutex);
    auto it = data.find(key);

    if (it == data.end() || isExpired(it->second) || secondsValue <= 0) {
        if (it != data.end() && isExpired(it->second)) {
            removeEntry(it);
        }
        return false;
    }

    it->second.hasExpiration = true;
    it->second.expiresAt =
        system_clock::now() + seconds(secondsValue);

    return true;
}

bool Storage::persist(const string& key) {
    lock_guard<mutex> lock(storageMutex);
    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        removeEntry(it);
        return false;
    }

    if (!it->second.hasExpiration) return false;

    it->second.hasExpiration = false;
    return true;
}

size_t Storage::size() {
    lock_guard<mutex> lock(storageMutex);
    removeExpired();
    return data.size();
}

size_t Storage::memoryUsage() {
    lock_guard<mutex> lock(storageMutex);
    removeExpired();
    return currentMemoryBytes;
}

bool Storage::save(const string& filename) {
    lock_guard<mutex> lock(storageMutex);
    if (filename.empty()) return false;

    removeExpired();

    string temporary = filename + ".tmp";

    {
        ofstream file(temporary, ios::trunc);

        if (!file) return false;

        file << "MINIREDIS 1\n";

        for (const auto& item : data) {
            long long expiry = -1;

            if (item.second.hasExpiration) {
                expiry = duration_cast<milliseconds>(
                    item.second.expiresAt.time_since_epoch()
                ).count();
            }

            file << quoted(item.first) << ' '
                 << quoted(item.second.value) << ' '
                 << expiry << '\n';

            if (!file) {
                file.close();
                std::remove(temporary.c_str());
                return false;
            }
        }

        file.flush();

        if (!file.good()) {
            file.close();
            std::remove(temporary.c_str());
            return false;
        }
    }

    if (std::rename(temporary.c_str(), filename.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }

    return true;
}

bool Storage::load(const string& filename) {
    lock_guard<mutex> lock(storageMutex);
    if (filename.empty()) return false;

    ifstream file(filename);

    if (!file) return false;

    string header;

    if (!getline(file, header) || header != "MINIREDIS 1") {
        return false;
    }

    unordered_map<string, Entry> recovered;
    list<string> recoveredLru;
    string line;
    string key;
    string value;
    size_t recoveredMemory = 0;

    while (getline(file, line)) {
        istringstream record(line);
        long long expiry;

        if (!(record >> quoted(key) >> quoted(value) >> expiry)) {
            return false;
        }

        record >> ws;

        if (!record.eof() || expiry < -1) {
            return false;
        }

        auto existing = recovered.find(key);

        if (existing != recovered.end()) {
            recoveredMemory -= entryMemory(key, existing->second.value);
            recoveredLru.erase(existing->second.lruPosition);
            recovered.erase(existing);
        }

        Entry entry;
        entry.value = value;

        if (expiry >= 0) {
            entry.hasExpiration = true;
            entry.expiresAt =
                system_clock::time_point(milliseconds(expiry));

            if (isExpired(entry)) continue;
        }

        size_t required = entryMemory(key, value);

        if (required > maxMemoryBytes ||
            recoveredMemory > maxMemoryBytes - required) {
            return false;
        }

        recoveredLru.push_front(key);
        entry.lruPosition = recoveredLru.begin();
        recovered.emplace(key, std::move(entry));
        recoveredMemory += required;
    }

    if (file.bad()) return false;

    data = std::move(recovered);
    lru = std::move(recoveredLru);
    currentMemoryBytes = recoveredMemory;

    return true;
}
