# Changelog

## 0.2.0 - 2026-12-21
- Added FNV-1a 32-bit checksums to WAL records with automatic corruption detection and recovery on replay.
- Upgraded `TcpServer` to spawn concurrent worker threads per client connection.
- Added `INCR`, `DECR`, `MSET`, `MGET`, and ordered prefix `SCAN` commands.
- Expanded test suite to 6 suites including WAL corruption recovery.

## 0.1.0 - 2026-12-21
- Initial release with Skip List, WAL, TTL expiration, TCP server, tests, and benchmarks.
