#pragma once

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <string>

namespace simex_kv {

inline uint32_t fnv1a_32(const std::string& data) {
    uint32_t hash = 2166136261u;
    for (unsigned char c : data) {
        hash ^= c;
        hash *= 16777619u;
    }
    return hash;
}

class WriteAheadLog {
public:
    explicit WriteAheadLog(std::string path = "") : path_(std::move(path)) {
        if (!path_.empty()) {
            out_.open(path_, std::ios::app | std::ios::binary);
        }
    }

    bool enabled() const {
        return !path_.empty();
    }

    const std::string& path() const {
        return path_;
    }

    void append_set(const std::string& key, const std::string& value, int64_t expire_at_ms) {
        if (!enabled()) {
            return;
        }
        std::string payload = key + '\x1f' + value + '\x1f' + std::to_string(expire_at_ms);
        uint32_t crc = fnv1a_32(payload);
        out_ << "S " << crc << ' ' << key.size() << ' ' << value.size() << ' ' << expire_at_ms << ' '
             << key << ' ' << value << '\n';
        out_.flush();
    }

    void append_del(const std::string& key) {
        if (!enabled()) {
            return;
        }
        uint32_t crc = fnv1a_32(key);
        out_ << "D " << crc << ' ' << key.size() << ' ' << key << '\n';
        out_.flush();
    }

    std::size_t replay(const std::function<void(const std::string&, const std::string&, int64_t)>& on_set,
                       const std::function<void(const std::string&)>& on_del) const {
        if (!enabled()) {
            return 0;
        }
        std::ifstream in(path_, std::ios::binary);
        if (!in.is_open()) {
            return 0;
        }
        std::size_t corrupted = 0;
        while (in.good()) {
            char op = 0;
            if (!(in >> op)) {
                break;
            }
            if (op == 'S') {
                uint32_t stored_crc = 0;
                std::size_t klen = 0;
                std::size_t vlen = 0;
                int64_t exp = 0;
                if (!(in >> stored_crc >> klen >> vlen >> exp)) {
                    ++corrupted;
                    break;
                }
                in.get();
                std::string key(klen, '\0');
                in.read(&key[0], static_cast<std::streamsize>(klen));
                in.get();
                std::string val(vlen, '\0');
                in.read(&val[0], static_cast<std::streamsize>(vlen));
                in.get();
                if (in.fail()) {
                    ++corrupted;
                    break;
                }
                std::string payload = key + '\x1f' + val + '\x1f' + std::to_string(exp);
                if (fnv1a_32(payload) != stored_crc) {
                    ++corrupted;
                    continue;
                }
                on_set(key, val, exp);
            } else if (op == 'D') {
                uint32_t stored_crc = 0;
                std::size_t klen = 0;
                if (!(in >> stored_crc >> klen)) {
                    ++corrupted;
                    break;
                }
                in.get();
                std::string key(klen, '\0');
                in.read(&key[0], static_cast<std::streamsize>(klen));
                in.get();
                if (in.fail()) {
                    ++corrupted;
                    break;
                }
                if (fnv1a_32(key) != stored_crc) {
                    ++corrupted;
                    continue;
                }
                on_del(key);
            } else {
                std::string skip;
                std::getline(in, skip);
                ++corrupted;
            }
        }
        return corrupted;
    }

    void rewrite(const std::function<void(std::function<void(const std::string&, const std::string&, int64_t)>)>& dump) {
        if (!enabled()) {
            return;
        }
        if (out_.is_open()) {
            out_.close();
        }
        std::string tmp = path_ + ".tmp";
        {
            std::ofstream tmp_out(tmp, std::ios::trunc | std::ios::binary);
            dump([&](const std::string& key, const std::string& value, int64_t expire_at_ms) {
                std::string payload = key + '\x1f' + value + '\x1f' + std::to_string(expire_at_ms);
                uint32_t crc = fnv1a_32(payload);
                tmp_out << "S " << crc << ' ' << key.size() << ' ' << value.size() << ' ' << expire_at_ms << ' '
                        << key << ' ' << value << '\n';
            });
            tmp_out.flush();
        }
        std::remove(path_.c_str());
        std::rename(tmp.c_str(), path_.c_str());
        out_.open(path_, std::ios::app | std::ios::binary);
    }

private:
    std::string path_;
    std::ofstream out_;
};

}
