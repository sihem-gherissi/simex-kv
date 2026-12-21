CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pthread -Iinclude
HEADERS := $(wildcard include/simex_kv/*.hpp)

.PHONY: all test bench clean

all: simex_kv test_kv bench_kv

simex_kv: src/main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) src/main.cpp -o simex_kv

test_kv: tests/test_kv.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_kv.cpp -o test_kv

bench_kv: benchmarks/bench_kv.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) benchmarks/bench_kv.cpp -o bench_kv

test: test_kv
	./test_kv

bench: bench_kv
	./bench_kv

clean:
	rm -f simex_kv test_kv bench_kv *.wal *.wal.tmp
