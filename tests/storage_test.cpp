#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <cstdio>
#include <fstream>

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

    remove("build/test_snapshot.rdb");
    remove("build/corrupt_snapshot.rdb");

    cout << "\nAll storage tests passed!\n";
    return 0;
}
