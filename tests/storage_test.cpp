#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <atomic>
#include <vector>

#include "Storage.h"

using namespace std;
using namespace chrono;

int main() {
    Storage store;
    string value;

    auto check = [](bool condition, const string& name) {
        if (!condition) {
            cerr << "FAIL: " << name << '\n';
            exit(1);
        }
        cout << "PASS: " << name << '\n';
    };

    store.set("name", "Janvi");
    check(store.get("name", value) && value == "Janvi", "Store and retrieve");

    store.set("name", "Alex");
    check(store.get("name", value) && value == "Alex", "Update existing key");

    check(!store.get("missing", value), "Missing key");

    store.set("city", "Bengaluru");
    store.set("language", "C++");
    check(store.get("city", value) && value == "Bengaluru" &&
          store.get("language", value) && value == "C++", "Independent keys");

    store.set("session", "active", 2);
    check(store.get("session", value) && value == "active", "TTL before expiration");
    check(store.ttl("session") >= 0, "TTL remaining time");

    this_thread::sleep_for(seconds(3));
    check(!store.get("session", value), "TTL after expiration");
    check(store.ttl("session") == -2, "TTL for missing key");

    check(store.exists("name"), "Existing key check");
    check(!store.exists("missing"), "Missing key check");

    check(store.remove("name"), "Delete existing key");
    check(!store.remove("name"), "Delete missing key");
    check(!store.exists("name"), "Deleted key no longer exists");

    store.set("temporary", "value");
    check(store.expire("temporary", 10), "Set expiration");
    check(store.ttl("temporary") >= 0, "Expiration is active");
    check(store.persist("temporary"), "Remove expiration");
    check(store.ttl("temporary") == -1, "Persistent key TTL");
    check(!store.persist("temporary"), "Persist already persistent key");

    store.set("invalid_ttl", "original");
    store.set("invalid_ttl", "replacement", 0);
    check(store.get("invalid_ttl", value) && value == "original",
          "Reject zero TTL without overwriting");
    store.set("invalid_ttl", "replacement", -1);
    check(store.get("invalid_ttl", value) && value == "original",
          "Reject negative TTL without overwriting");

    check(store.size() > 0, "Storage size");
    check(store.memoryUsage() > 0, "Memory usage");

    store.set("persist_key", "value with spaces");
    store.set("persist_ttl", "expires later", 30);

    check(store.save("build/test_snapshot.rdb"), "Save snapshot");

    Storage recovered;
    check(recovered.load("build/test_snapshot.rdb"), "Load snapshot");
    check(recovered.get("persist_key", value) &&
          value == "value with spaces", "Recover value with spaces");
    check(recovered.get("persist_ttl", value) &&
          value == "expires later", "Recover TTL value");
    check(recovered.ttl("persist_ttl") >= 0, "Recover expiration metadata");

    check(!recovered.load("build/missing_snapshot.rdb"),
          "Reject missing snapshot");

    {
        ofstream corrupt("build/corrupt_snapshot.rdb");
        corrupt << "MINIREDIS 1\n";
        corrupt << "\"broken entry\" invalid data\n";
    }

    check(!recovered.load("build/corrupt_snapshot.rdb"),
          "Reject corrupted snapshot");
    check(recovered.get("persist_key", value) &&
          value == "value with spaces",
          "Preserve data after failed recovery");

    Storage lruStore(8);

    lruStore.set("a", "111");
    lruStore.set("b", "222");

    check(lruStore.memoryUsage() == 8, "Memory limit accounting");

    check(lruStore.get("a", value) && value == "111",
          "GET updates LRU recency");

    lruStore.set("c", "333");

    check(lruStore.get("a", value) && value == "111",
          "LRU preserves recently accessed key");
    check(!lruStore.get("b", value),
          "LRU evicts least recently used key");
    check(lruStore.get("c", value) && value == "333",
          "LRU stores newly inserted key");
    check(lruStore.memoryUsage() == 8,
          "Memory usage remains within limit after eviction");

    lruStore.set("a", "x");
    check(lruStore.memoryUsage() == 6,
          "Updating key adjusts memory accounting");

    check(lruStore.remove("c"), "LRU store deletes key");
    check(lruStore.memoryUsage() == 2,
          "Deleting key adjusts memory accounting");

    lruStore.set("oversized", "123456");
    check(lruStore.memoryUsage() == 2 &&
          lruStore.get("a", value) && value == "x",
          "Reject oversized value without losing existing data");

    check(lruStore.save("build/lru_snapshot.rdb"),
          "Save LRU snapshot");

    Storage tinyStore(1);
    tinyStore.set("x", "");

    check(!tinyStore.load("build/lru_snapshot.rdb"),
          "Reject snapshot exceeding memory limit");
    check(tinyStore.get("x", value) && value.empty(),
          "Preserve data after oversized snapshot rejection");

    Storage ttlStore(8);
    ttlStore.set("t", "123", 1);
    this_thread::sleep_for(seconds(2));
    check(ttlStore.memoryUsage() == 0,
          "Expired key releases memory");


    {
        ofstream malformed("build/malformed_snapshot.rdb");
        malformed << "MINIREDIS 1\n";
        malformed << "\"valid\" \"value\" -1\n";
        malformed << "\"broken\" \"record\" invalid\n";
    }

    Storage malformedStore;
    malformedStore.set("keep", "original");

    check(!malformedStore.load("build/malformed_snapshot.rdb"),
          "Reject malformed snapshot record");
    check(malformedStore.get("keep", value) && value == "original",
          "Preserve data after malformed snapshot");

    {
        ofstream duplicate("build/duplicate_snapshot.rdb");
        duplicate << "MINIREDIS 1\n";
        duplicate << "\"duplicate\" \"old\" -1\n";
        duplicate << "\"duplicate\" \"expired\" 0\n";
    }

    Storage duplicateStore;
    check(duplicateStore.load("build/duplicate_snapshot.rdb"),
          "Load snapshot with expired duplicate key");
    check(!duplicateStore.exists("duplicate"),
          "Expired duplicate supersedes earlier snapshot value");

    Storage concurrentStore(100000);
    atomic<bool> concurrentPassed{true};
    vector<thread> workers;

    const int threadCount = 8;
    const int keysPerThread = 100;

    for (int i = 0; i < threadCount; ++i) {
        workers.emplace_back([&, i]() {
            for (int j = 0; j < keysPerThread; ++j) {
                string key = "thread_" + to_string(i) + "_key_" + to_string(j);
                string expected = "value_" + to_string(j);
                string actual;

                concurrentStore.set(key, expected);

                if (!concurrentStore.get(key, actual) ||
                    actual != expected ||
                    !concurrentStore.exists(key) ||
                    concurrentStore.ttl(key) != -1) {
                    concurrentPassed.store(false);
                }
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }

    size_t expectedMemory = 0;

    for (int i = 0; i < threadCount; ++i) {
        for (int j = 0; j < keysPerThread; ++j) {
            string key = "thread_" + to_string(i) + "_key_" + to_string(j);
            string expected = "value_" + to_string(j);
            expectedMemory += key.size() + expected.size();
        }
    }

    check(concurrentPassed.load(),
          "Concurrent SET GET EXISTS and TTL");
    check(concurrentStore.size() == threadCount * keysPerThread,
          "Concurrent storage size consistency");
    check(concurrentStore.memoryUsage() == expectedMemory,
          "Concurrent memory accounting consistency");

    remove("build/malformed_snapshot.rdb");
    remove("build/duplicate_snapshot.rdb");

    remove("build/lru_snapshot.rdb");
    remove("build/test_snapshot.rdb");
    remove("build/corrupt_snapshot.rdb");

    cout << "\nAll storage tests passed!\n";
    return 0;
}
