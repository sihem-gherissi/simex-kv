#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "simex_kv/skiplist.hpp"
#include "simex_kv/store.hpp"

void test_skiplist_ordering_and_erase() {
    simex_kv::SkipList<int> list;
    list.put("charlie", 3);
    list.put("alpha", 1);
    list.put("bravo", 2);
    list.put("alpha", 10);

    assert(list.size() == 3);
    assert(*list.get("alpha") == 10);
    assert(*list.get("bravo") == 2);

    std::vector<std::string> order;
    list.for_each([&](const std::string& k, int&) { order.push_back(k); });
    assert((order == std::vector<std::string>{"alpha", "bravo", "charlie"}));

    assert(list.erase("bravo"));
    assert(!list.erase("missing"));
    assert(list.get("bravo") == nullptr);
    assert(list.size() == 2);
}

void test_kv_crud_and_ttl() {
    simex_kv::KVStore store;
    store.set("name", "sihem");
    assert(store.get("name").value() == "sihem");
    assert(store.exists("name"));
    assert(store.ttl("name") == -1);

    store.set("temp", "value", 80);
    assert(store.get("temp").value() == "value");
    assert(store.ttl("temp") > 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(110));
    assert(!store.get("temp").has_value());
    assert(store.ttl("temp") == -2);

    assert(store.del("name"));
    assert(!store.get("name").has_value());
}

void test_wal_replay_and_compaction() {
    std::string path = "test_simex_kv.wal";
    std::remove(path.c_str());

    {
        simex_kv::KVStore s1(path);
        s1.set("k1", "v1");
        s1.set("k2", "v2");
        s1.set("k3", "v3");
        s1.del("k2");
        s1.compact();
    }

    {
        simex_kv::KVStore s2(path);
        assert(s2.get("k1").value() == "v1");
        assert(!s2.get("k2").has_value());
        assert(s2.get("k3").value() == "v3");
        assert(s2.size() == 2);
        assert(s2.corrupted_records() == 0);
    }

    std::remove(path.c_str());
}

void test_wal_corruption_recovery() {
    std::string path = "test_corrupt_simex_kv.wal";
    std::remove(path.c_str());
    {
        simex_kv::KVStore s1(path);
        s1.set("good", "ok");
    }
    {
        std::ofstream bad(path, std::ios::app | std::ios::binary);
        bad << "S 12345 3 3 0 bad val\n";
        bad << "TRUNCATED";
    }
    {
        simex_kv::KVStore s2(path);
        assert(s2.get("good").value() == "ok");
        assert(!s2.get("bad").has_value());
        assert(s2.corrupted_records() >= 1);
    }
    std::remove(path.c_str());
}

void test_incr_decr_mset_and_scan() {
    simex_kv::KVStore store;
    assert(store.execute("INCR hits") == "1");
    assert(store.execute("INCR hits") == "2");
    assert(store.execute("DECR hits") == "1");
    assert(store.execute("MSET user:1 a user:2 b other:1 c") == "OK");
    assert(store.execute("MGET user:1 user:2 missing") == "a b (nil)");
    assert(store.execute("SCAN user:") == "user:1 user:2");
    assert(store.execute("SCAN user: 1") == "user:1");
}

void test_protocol_commands() {
    simex_kv::KVStore store;
    assert(store.execute("PING") == "PONG");
    assert(store.execute("SET user sihem") == "OK");
    assert(store.execute("GET user") == "sihem");
    assert(store.execute("EXISTS user") == "1");
    assert(store.execute("KEYS") == "user");
    assert(store.execute("DEL user") == "1");
    assert(store.execute("GET user") == "(nil)");
    assert(store.execute("UNKNOWN") == "ERR unknown command");
}

int main() {
    test_skiplist_ordering_and_erase();
    test_kv_crud_and_ttl();
    test_wal_replay_and_compaction();
    test_wal_corruption_recovery();
    test_incr_decr_mset_and_scan();
    test_protocol_commands();
    std::cout << "All 6 SIMEX-KV test suites passed.\n";
    return 0;
}
