# SIMEX-KV

![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)
![CI](https://github.com/sihem-gherissi/simex-kv/actions/workflows/ci.yml/badge.svg)

Embedded and networked C++17 key-value storage engine featuring a probabilistic Skip List, append-only Write-Ahead Log (WAL) with crash recovery and compaction, millisecond TTL expiration, and a cross-platform TCP line-protocol server.

## Architecture

```mermaid
flowchart LR
  C["TCP Client / REPL"] --> S["TcpServer (POSIX / Winsock2)"]
  S --> K["KVStore (Mutex + Protocol)"]
  K --> SL["SkipList In-Memory Index"]
  K --> TTL["TTL Expiration Manager"]
  K --> W["Write-Ahead Log (WAL)"]
  W --> R["Startup Replay & Compaction"]
  R --> SL
```

## Features
- Probabilistic `SkipList` (`O(log n)` insert, lookup, delete, and sorted key iteration).
- Append-only `WriteAheadLog` (`SET`/`DEL` length-prefixed framing) with replay on restart and snapshot `COMPACT`.
- Millisecond `TTL` expiration (lazy eviction on `GET`/`TTL` plus explicit `purge_expired()`).
- Cross-platform `TcpServer` supporting Linux/macOS POSIX sockets and Windows Winsock2.
- Zero external dependencies beyond the C++17 standard library.

## Benchmarks

Measured with `make bench` (`g++ 12.2.0 -std=c++17 -O2`):

| Operation | Count | Time (ms) | Throughput | Latency |
| --- | ---: | ---: | ---: | ---: |
| `SET (in-memory)` | 50000 | 15.60 | 3,204,110 ops/s | 0.31 us |
| `GET (in-memory)` | 50000 | 9.64 | 5,188,043 ops/s | 0.19 us |
| `DEL (in-memory)` | 50000 | 6.58 | 7,598,537 ops/s | 0.13 us |
| `SET (with WAL)` | 10000 | 8.63 | 1,158,942 ops/s | 0.86 us |

## Build & Run

Linux / macOS / MSYS2:
```bash
make test
make bench
make simex_kv
./simex_kv --demo --wal demo.wal
./simex_kv --repl --wal simex_kv.wal
./simex_kv --port 6380 --wal simex_kv.wal
```

Windows (CMake / MinGW / MSVC):
```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## Protocol Commands
- `PING`
- `SET <key> <value> [ttl_ms]`
- `GET <key>`
- `DEL <key>`
- `EXISTS <key>`
- `TTL <key>`
- `EXPIRE <key> <ttl_ms>`
- `KEYS`
- `COMPACT`
- `STATS`
- `QUIT`

## License
MIT License. See [LICENSE](LICENSE).
