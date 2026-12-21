# SIMEX-KV

![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)
![CI](https://github.com/sihem-gherissi/simex-kv/actions/workflows/ci.yml/badge.svg)

Multi-threaded C++17 key-value storage engine featuring a probabilistic Skip List, FNV-1a checksummed Write-Ahead Log (WAL) with corruption recovery and compaction, millisecond TTL expiration, prefix `SCAN`, atomic counters, and a cross-platform TCP server.

## Architecture

```mermaid
flowchart LR
  C["Concurrent TCP Clients / REPL"] --> S["Multi-Threaded TcpServer (POSIX / Winsock2)"]
  S --> K["KVStore (Mutex + Protocol)"]
  K --> SL["SkipList In-Memory Index"]
  K --> TTL["TTL Expiration Manager"]
  K --> W["WAL (FNV-1a Checksums)"]
  W --> R["Corruption-Safe Replay & Compaction"]
  R --> SL
```

## Benchmarks (v0.2.0)

Measured with `make bench` (`g++ 12.2.0 -std=c++17 -O2 -pthread`):

| Operation | Count | Time (ms) | Throughput | Latency |
| --- | ---: | ---: | ---: | ---: |
| `SET (in-memory)` | 50000 | 15.68 | 3,189,640 ops/s | 0.31 us |
| `GET (in-memory)` | 50000 | 9.29 | 5,381,082 ops/s | 0.19 us |
| `DEL (in-memory)` | 50000 | 7.37 | 6,785,571 ops/s | 0.15 us |
| `SET (with WAL + FNV-1a)` | 10000 | 10.91 | 916,599 ops/s | 1.09 us |

## Commands
- `PING`, `QUIT`, `STATS`, `COMPACT`
- `SET <key> <value> [ttl_ms]`, `GET <key>`, `DEL <key>`, `EXISTS <key>`
- `MSET <k1> <v1> [...]`, `MGET <k1> [...]`
- `INCR <key>`, `DECR <key>`
- `TTL <key>`, `EXPIRE <key> <ttl_ms>`
- `SCAN <prefix> [limit]`, `KEYS`

## Build & Verify
```bash
make test
make bench
make simex_kv
./simex_kv --port 6380 --wal simex_kv.wal
```

## License
MIT License. See [LICENSE](LICENSE).
