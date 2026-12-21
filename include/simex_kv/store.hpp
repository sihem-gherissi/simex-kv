#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "skiplist.hpp"
#include "wal.hpp"

namespace simex_kv {

struct Entry {
    std::string value;
    int64_t expire_at_ms = 0;
};

inline int64_t now_ms() {
    auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

class KVStore {
public:
    explicit KVStore(std::string wal_path = "") : wal_(std::move(wal_path)) {
        if (wal_.enabled()) {
            int64_t current = now_ms();
            corrupted_records_ = wal_.replay(
                [&](const std::string& k, const std::string& v, int64_t exp) {
                    if (exp == 0 || exp > current) {
                        data_.put(k, Entry{v, exp});
                    } else {
                        data_.erase(k);
                    }
                },
                [&](const std::string& k) {
                    data_.erase(k);
                });
        }
    }

    void set(const std::string& key, const std::string& value, int64_t ttl_ms = 0) {
        std::lock_guard<std::mutex> lock(mu_);
        int64_t exp = ttl_ms > 0 ? now_ms() + ttl_ms : 0;
        data_.put(key, Entry{value, exp});
        wal_.append_set(key, value, exp);
        ++ops_set_;
    }

    std::optional<std::string> get(const std::string& key) {
        std::lock_guard<std::mutex> lock(mu_);
        ++ops_get_;
        Entry* entry = data_.get(key);
        if (!entry) {
            return std::nullopt;
        }
        if (is_expired(*entry)) {
            data_.erase(key);
            wal_.append_del(key);
            ++expired_purged_;
            return std::nullopt;
        }
        return entry->value;
    }

    bool del(const std::string& key) {
        std::lock_guard<std::mutex> lock(mu_);
        ++ops_del_;
        bool removed = data_.erase(key);
        if (removed) {
            wal_.append_del(key);
        }
        return removed;
    }

    std::optional<int64_t> incr_by(const std::string& key, int64_t delta) {
        std::lock_guard<std::mutex> lock(mu_);
        Entry* entry = data_.get(key);
        int64_t current = 0;
        int64_t exp = 0;
        if (entry && !is_expired(*entry)) {
            try {
                std::size_t pos = 0;
                current = std::stoll(entry->value, &pos);
                if (pos != entry->value.size()) {
                    return std::nullopt;
                }
            } catch (const std::exception&) {
                return std::nullopt;
            }
            exp = entry->expire_at_ms;
        }
        int64_t next = current + delta;
        std::string next_str = std::to_string(next);
        data_.put(key, Entry{next_str, exp});
        wal_.append_set(key, next_str, exp);
        ++ops_set_;
        return next;
    }

    std::vector<std::string> scan_prefix(const std::string& prefix, std::size_t limit = 100) {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<std::string> out;
        int64_t current = now_ms();
        data_.for_each([&](const std::string& k, Entry& e) {
            if (out.size() >= limit) {
                return;
            }
            if (e.expire_at_ms > 0 && e.expire_at_ms <= current) {
                return;
            }
            if (k.compare(0, prefix.size(), prefix) == 0) {
                out.push_back(k);
            }
        });
        return out;
    }

    bool exists(const std::string& key) {
        return get(key).has_value();
    }

    int64_t ttl(const std::string& key) {
        std::lock_guard<std::mutex> lock(mu_);
        Entry* entry = data_.get(key);
        if (!entry) {
            return -2;
        }
        if (entry->expire_at_ms == 0) {
            return -1;
        }
        int64_t remain = entry->expire_at_ms - now_ms();
        if (remain <= 0) {
            data_.erase(key);
            wal_.append_del(key);
            ++expired_purged_;
            return -2;
        }
        return remain;
    }

    bool expire(const std::string& key, int64_t ttl_ms) {
        std::lock_guard<std::mutex> lock(mu_);
        Entry* entry = data_.get(key);
        if (!entry || is_expired(*entry)) {
            return false;
        }
        entry->expire_at_ms = ttl_ms > 0 ? now_ms() + ttl_ms : 0;
        wal_.append_set(key, entry->value, entry->expire_at_ms);
        return true;
    }

    std::size_t purge_expired() {
        std::lock_guard<std::mutex> lock(mu_);
        std::vector<std::string> stale;
        int64_t current = now_ms();
        data_.for_each([&](const std::string& k, Entry& e) {
            if (e.expire_at_ms > 0 && e.expire_at_ms <= current) {
                stale.push_back(k);
            }
        });
        for (const auto& k : stale) {
            data_.erase(k);
            wal_.append_del(k);
        }
        expired_purged_ += stale.size();
        return stale.size();
    }

    std::vector<std::string> keys() {
        return scan_prefix("", 100000);
    }

    void compact() {
        std::lock_guard<std::mutex> lock(mu_);
        int64_t current = now_ms();
        wal_.rewrite([&](auto emit) {
            data_.for_each([&](const std::string& k, Entry& e) {
                if (e.expire_at_ms == 0 || e.expire_at_ms > current) {
                    emit(k, e.value, e.expire_at_ms);
                }
            });
        });
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mu_);
        return data_.size();
    }

    std::size_t corrupted_records() const {
        return corrupted_records_;
    }

    std::string stats() const {
        std::lock_guard<std::mutex> lock(mu_);
        std::ostringstream oss;
        oss << "keys=" << data_.size()
            << " level=" << data_.level()
            << " set=" << ops_set_
            << " get=" << ops_get_
            << " del=" << ops_del_
            << " expired=" << expired_purged_
            << " corrupted=" << corrupted_records_
            << " wal=" << (wal_.enabled() ? wal_.path() : "disabled");
        return oss.str();
    }

    std::string execute(const std::string& line) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            return "ERR empty command";
        }
        for (char& ch : cmd) {
            if (ch >= 'a' && ch <= 'z') {
                ch = static_cast<char>(ch - 'a' + 'A');
            }
        }
        if (cmd == "PING") {
            return "PONG";
        }
        if (cmd == "SET") {
            std::string key;
            std::string value;
            int64_t ttl_ms = 0;
            if (!(iss >> key >> value)) {
                return "ERR usage: SET <key> <value> [ttl_ms]";
            }
            if (!(iss >> ttl_ms)) {
                ttl_ms = 0;
            }
            set(key, value, ttl_ms);
            return "OK";
        }
        if (cmd == "MSET") {
            std::string k;
            std::string v;
            int count = 0;
            while (iss >> k) {
                if (!(iss >> v)) {
                    return "ERR usage: MSET <k1> <v1> [k2 v2 ...]";
                }
                set(k, v, 0);
                ++count;
            }
            return count > 0 ? "OK" : "ERR usage: MSET <k1> <v1> [k2 v2 ...]";
        }
        if (cmd == "GET") {
            std::string key;
            if (!(iss >> key)) {
                return "ERR usage: GET <key>";
            }
            auto val = get(key);
            return val.has_value() ? *val : "(nil)";
        }
        if (cmd == "MGET") {
            std::string key;
            std::ostringstream oss;
            int idx = 0;
            while (iss >> key) {
                if (idx++ > 0) oss << ' ';
                auto val = get(key);
                oss << (val.has_value() ? *val : "(nil)");
            }
            return idx > 0 ? oss.str() : "ERR usage: MGET <k1> [k2 ...]";
        }
        if (cmd == "INCR") {
            std::string key;
            if (!(iss >> key)) {
                return "ERR usage: INCR <key>";
            }
            auto res = incr_by(key, 1);
            return res.has_value() ? std::to_string(*res) : "ERR value is not an integer";
        }
        if (cmd == "DECR") {
            std::string key;
            if (!(iss >> key)) {
                return "ERR usage: DECR <key>";
            }
            auto res = incr_by(key, -1);
            return res.has_value() ? std::to_string(*res) : "ERR value is not an integer";
        }
        if (cmd == "DEL") {
            std::string key;
            if (!(iss >> key)) {
                return "ERR usage: DEL <key>";
            }
            return del(key) ? "1" : "0";
        }
        if (cmd == "EXISTS") {
            std::string key;
            if (!(iss >> key)) {
                return "ERR usage: EXISTS <key>";
            }
            return exists(key) ? "1" : "0";
        }
        if (cmd == "TTL") {
            std::string key;
            if (!(iss >> key)) {
                return "ERR usage: TTL <key>";
            }
            return std::to_string(ttl(key));
        }
        if (cmd == "EXPIRE") {
            std::string key;
            int64_t ttl_ms = 0;
            if (!(iss >> key >> ttl_ms)) {
                return "ERR usage: EXPIRE <key> <ttl_ms>";
            }
            return expire(key, ttl_ms) ? "1" : "0";
        }
        if (cmd == "SCAN") {
            std::string prefix;
            std::size_t limit = 100;
            if (!(iss >> prefix)) {
                return "ERR usage: SCAN <prefix> [limit]";
            }
            if (!(iss >> limit)) {
                limit = 100;
            }
            auto matched = scan_prefix(prefix, limit);
            if (matched.empty()) {
                return "(empty)";
            }
            std::ostringstream oss;
            for (std::size_t i = 0; i < matched.size(); ++i) {
                if (i > 0) oss << ' ';
                oss << matched[i];
            }
            return oss.str();
        }
        if (cmd == "KEYS") {
            auto all = keys();
            if (all.empty()) {
                return "(empty)";
            }
            std::ostringstream oss;
            for (std::size_t i = 0; i < all.size(); ++i) {
                if (i > 0) oss << ' ';
                oss << all[i];
            }
            return oss.str();
        }
        if (cmd == "COMPACT") {
            compact();
            return "OK";
        }
        if (cmd == "STATS") {
            return stats();
        }
        if (cmd == "QUIT") {
            return "BYE";
        }
        return "ERR unknown command";
    }

private:
    static bool is_expired(const Entry& e) {
        return e.expire_at_ms > 0 && e.expire_at_ms <= now_ms();
    }

    mutable std::mutex mu_;
    SkipList<Entry> data_;
    WriteAheadLog wal_;
    std::size_t ops_set_ = 0;
    std::size_t ops_get_ = 0;
    std::size_t ops_del_ = 0;
    std::size_t expired_purged_ = 0;
    std::size_t corrupted_records_ = 0;
};

}
