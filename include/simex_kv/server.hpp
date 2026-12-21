#pragma once

#include <cstring>
#include <iostream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
inline void close_socket(socket_t s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
inline void close_socket(socket_t s) { close(s); }
constexpr socket_t INVALID_SOCKET = -1;
#endif

#include "store.hpp"

namespace simex_kv {

class TcpServer {
public:
    TcpServer(KVStore& store, int port) : store_(store), port_(port) {}

    bool start() {
#ifdef _WIN32
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            return false;
        }
#endif
        socket_t server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd == INVALID_SOCKET) {
            return false;
        }
        int opt = 1;
        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(static_cast<uint16_t>(port_));

        if (bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            close_socket(server_fd);
            return false;
        }
        if (listen(server_fd, 64) < 0) {
            close_socket(server_fd);
            return false;
        }

        std::cout << "SIMEX-KV multi-threaded server listening on port " << port_ << std::endl;
        while (true) {
            sockaddr_in client_addr{};
            socklen_t client_len = sizeof(client_addr);
            socket_t client_fd = accept(server_fd, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
            if (client_fd == INVALID_SOCKET) {
                continue;
            }
            std::thread([this, client_fd]() {
                handle_client(client_fd);
                close_socket(client_fd);
            }).detach();
        }
        close_socket(server_fd);
#ifdef _WIN32
        WSACleanup();
#endif
        return true;
    }

private:
    void handle_client(socket_t fd) {
        char buf[4096];
        std::string pending;
        while (true) {
            int n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) {
                break;
            }
            pending.append(buf, n);
            std::size_t pos = 0;
            while ((pos = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, pos);
                pending.erase(0, pos + 1);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                std::string resp = store_.execute(line) + "\n";
                send(fd, resp.data(), static_cast<int>(resp.size()), 0);
                if (resp == "BYE\n") {
                    return;
                }
            }
        }
    }

    KVStore& store_;
    int port_;
};

}
