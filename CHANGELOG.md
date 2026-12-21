# Changelog

## 0.1.0 - 2026-12-21
- Implemented probabilistic Skip List (`skiplist.hpp`).
- Implemented append-only Write-Ahead Log with replay and compaction (`wal.hpp`).
- Implemented thread-safe `KVStore` with millisecond TTL expiration (`store.hpp`).
- Implemented cross-platform POSIX/Winsock2 TCP line-protocol server (`server.hpp`).
- Added unit tests, benchmark suite, CMake/Makefile builds, and GitHub Actions CI.
