#include "Storage.h"

#include <cstdio>
#include <fstream>
#include <iomanip>
#include <utility>

using namespace std;
using namespace chrono;

bool Storage::isExpired(const Entry& entry) const {
    return entry.hasExpiration &&
           system_clock::now() >= entry.expiresAt;
}

void Storage::set(const string& key, const string& value) {
    Entry entry;
    entry.value = value;
    data[key] = entry;
}

void Storage::set(const string& key, const string& value, int ttlSeconds) {
    if (ttlSeconds <= 0) return;

    Entry entry;
    entry.value = value;
    entry.hasExpiration = true;
    entry.expiresAt = system_clock::now() + seconds(ttlSeconds);
    data[key] = entry;
}

bool Storage::get(const string& key, string& value) {
    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        data.erase(it);
        return false;
    }

    value = it->second.value;
    return true;
}

bool Storage::exists(const string& key) {
    string value;
    return get(key, value);
}

bool Storage::remove(const string& key) {
    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        data.erase(it);
        return false;
    }

    data.erase(it);
    return true;
}

long long Storage::ttl(const string& key) {
    auto it = data.find(key);

    if (it == data.end()) return -2;

    if (isExpired(it->second)) {
        data.erase(it);
        return -2;
    }

    if (!it->second.hasExpiration) return -1;

    return duration_cast<seconds>(
        it->second.expiresAt - system_clock::now()
    ).count();
}

bool Storage::expire(const string& key, int secondsValue) {
    auto it = data.find(key);

    if (it == data.end() || isExpired(it->second) || secondsValue <= 0) {
        if (it != data.end() && isExpired(it->second)) {
            data.erase(it);
        }
        return false;
    }

    it->second.hasExpiration = true;
    it->second.expiresAt =
        system_clock::now() + seconds(secondsValue);

    return true;
}

bool Storage::persist(const string& key) {
    auto it = data.find(key);

    if (it == data.end()) return false;

    if (isExpired(it->second)) {
        data.erase(it);
        return false;
    }

    if (!it->second.hasExpiration) return false;

    it->second.hasExpiration = false;
    return true;
}

size_t Storage::size() {
    for (auto it = data.begin(); it != data.end();) {
        if (isExpired(it->second)) {
            it = data.erase(it);
        } else {
            ++it;
        }
    }

    return data.size();
}

size_t Storage::memoryUsage() {
    size_t total = 0;

    for (auto it = data.begin(); it != data.end();) {
        if (isExpired(it->second)) {
            it = data.erase(it);
        } else {
            total += it->first.capacity();
            total += it->second.value.capacity();
            total += sizeof(Entry);
            ++it;
        }
    }

    return total;
}

bool Storage::save(const string& filename) {
    if (filename.empty()) return false;

    string temporary = filename + ".tmp";

    {
        ofstream file(temporary, ios::trunc);

        if (!file) return false;

        file << "MINIREDIS 1\n";

        for (auto it = data.begin(); it != data.end();) {
            if (isExpired(it->second)) {
                it = data.erase(it);
                continue;
            }

            long long expiry = -1;

            if (it->second.hasExpiration) {
                expiry = duration_cast<milliseconds>(
                    it->second.expiresAt.time_since_epoch()
                ).count();
            }

            file << quoted(it->first) << ' '
                 << quoted(it->second.value) << ' '
                 << expiry << '\n';

            if (!file) {
                file.close();
                std::remove(temporary.c_str());
                return false;
            }

            ++it;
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
    if (filename.empty()) return false;

    ifstream file(filename);

    if (!file) return false;

    string header;

    if (!getline(file, header) || header != "MINIREDIS 1") {
        return false;
    }

    unordered_map<string, Entry> recovered;
    string key;
    string value;
    long long expiry;

    while (file >> quoted(key) >> quoted(value) >> expiry) {
        Entry entry;
        entry.value = value;

        if (expiry >= 0) {
            entry.hasExpiration = true;
            entry.expiresAt =
                system_clock::time_point(milliseconds(expiry));

            if (isExpired(entry)) continue;
        }

        recovered[key] = entry;
    }

    if (!file.eof() || file.bad()) return false;

    data = std::move(recovered);
    return true;
}
