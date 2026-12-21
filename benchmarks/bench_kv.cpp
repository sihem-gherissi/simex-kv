#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <string>

#include "simex_kv/store.hpp"

template <typename Fn>
double measure_ms(Fn&& fn) {
    auto t0 = std::chrono::steady_clock::now();
    fn();
    auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

int main() {
    constexpr int N = 50000;
    simex_kv::KVStore mem_store;

    double set_ms = measure_ms([&]() {
        for (int i = 0; i < N; ++i) {
            mem_store.set("key:" + std::to_string(i), "val:" + std::to_string(i));
        }
    });

    double get_ms = measure_ms([&]() {
        for (int i = 0; i < N; ++i) {
            volatile bool ok = mem_store.get("key:" + std::to_string(i)).has_value();
            (void)ok;
        }
    });

    double del_ms = measure_ms([&]() {
        for (int i = 0; i < N; ++i) {
            mem_store.del("key:" + std::to_string(i));
        }
    });

    constexpr int W = 10000;
    std::string wal_path = "bench_simex_kv.wal";
    std::remove(wal_path.c_str());
    double wal_ms = measure_ms([&]() {
        simex_kv::KVStore wal_store(wal_path);
        for (int i = 0; i < W; ++i) {
            wal_store.set("w:" + std::to_string(i), "payload:" + std::to_string(i));
        }
    });
    std::remove(wal_path.c_str());

    auto row = [](const std::string& op, int count, double ms) {
        long long ops = static_cast<long long>(count / (ms / 1000.0));
        double us = (ms * 1000.0) / count;
        std::cout << "| `" << op << "` | " << count << " | " << std::fixed << std::setprecision(2)
                  << ms << " | " << ops << " ops/s | " << us << " us |\n";
    };

    std::cout << "| Operation | Count | Time (ms) | Throughput | Latency |\n";
    std::cout << "| --- | ---: | ---: | ---: | ---: |\n";
    row("SET (in-memory)", N, set_ms);
    row("GET (in-memory)", N, get_ms);
    row("DEL (in-memory)", N, del_ms);
    row("SET (with WAL)", W, wal_ms);
    return 0;
}
