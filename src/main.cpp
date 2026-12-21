#include <iostream>
#include <string>

#include "simex_kv/server.hpp"
#include "simex_kv/store.hpp"

int main(int argc, char** argv) {
    int port = 6380;
    std::string wal_path = "simex_kv.wal";
    bool repl = false;
    bool demo = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "--wal" && i + 1 < argc) {
            wal_path = argv[++i];
        } else if (arg == "--repl") {
            repl = true;
        } else if (arg == "--demo") {
            demo = true;
        }
    }

    simex_kv::KVStore store(wal_path);

    if (demo) {
        std::cout << store.execute("SET project simex-kv") << "\n";
        std::cout << store.execute("SET session active 5000") << "\n";
        std::cout << "GET project -> " << store.execute("GET project") << "\n";
        std::cout << "TTL session -> " << store.execute("TTL session") << " ms\n";
        std::cout << store.execute("STATS") << "\n";
        return 0;
    }

    if (repl) {
        std::string line;
        std::cout << "simex-kv> " << std::flush;
        while (std::getline(std::cin, line)) {
            std::string resp = store.execute(line);
            std::cout << resp << "\n";
            if (resp == "BYE") {
                break;
            }
            std::cout << "simex-kv> " << std::flush;
        }
        return 0;
    }

    simex_kv::TcpServer server(store, port);
    if (!server.start()) {
        std::cerr << "Failed to start SIMEX-KV TCP server on port " << port << "\n";
        return 1;
    }
    return 0;
}
