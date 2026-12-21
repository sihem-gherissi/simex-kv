#pragma once

#include <cstddef>
#include <functional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace simex_kv {

template <typename V>
class SkipList {
public:
    static constexpr int kMaxLevel = 16;

    explicit SkipList(double p = 0.5)
        : p_(p), level_(1), size_(0), rng_(0x514E5C), dist_(0.0, 1.0) {
        head_ = new Node("", V{}, kMaxLevel);
    }

    ~SkipList() {
        clear();
        delete head_;
    }

    SkipList(const SkipList&) = delete;
    SkipList& operator=(const SkipList&) = delete;

    void put(const std::string& key, const V& value) {
        std::vector<Node*> update(kMaxLevel, nullptr);
        Node* curr = head_;
        for (int i = level_ - 1; i >= 0; --i) {
            while (curr->forward[i] && curr->forward[i]->key < key) {
                curr = curr->forward[i];
            }
            update[i] = curr;
        }
        curr = curr->forward[0];
        if (curr && curr->key == key) {
            curr->value = value;
            return;
        }
        int new_level = random_level();
        if (new_level > level_) {
            for (int i = level_; i < new_level; ++i) {
                update[i] = head_;
            }
            level_ = new_level;
        }
        Node* node = new Node(key, value, new_level);
        for (int i = 0; i < new_level; ++i) {
            node->forward[i] = update[i]->forward[i];
            update[i]->forward[i] = node;
        }
        ++size_;
    }

    V* get(const std::string& key) const {
        Node* curr = head_;
        for (int i = level_ - 1; i >= 0; --i) {
            while (curr->forward[i] && curr->forward[i]->key < key) {
                curr = curr->forward[i];
            }
        }
        curr = curr->forward[0];
        if (curr && curr->key == key) {
            return &curr->value;
        }
        return nullptr;
    }

    bool erase(const std::string& key) {
        std::vector<Node*> update(kMaxLevel, nullptr);
        Node* curr = head_;
        for (int i = level_ - 1; i >= 0; --i) {
            while (curr->forward[i] && curr->forward[i]->key < key) {
                curr = curr->forward[i];
            }
            update[i] = curr;
        }
        curr = curr->forward[0];
        if (!curr || curr->key != key) {
            return false;
        }
        for (int i = 0; i < level_; ++i) {
            if (update[i]->forward[i] != curr) {
                break;
            }
            update[i]->forward[i] = curr->forward[i];
        }
        delete curr;
        while (level_ > 1 && head_->forward[level_ - 1] == nullptr) {
            --level_;
        }
        --size_;
        return true;
    }

    void for_each(const std::function<void(const std::string&, V&)>& fn) const {
        Node* curr = head_->forward[0];
        while (curr) {
            fn(curr->key, curr->value);
            curr = curr->forward[0];
        }
    }

    void clear() {
        Node* curr = head_->forward[0];
        while (curr) {
            Node* next = curr->forward[0];
            delete curr;
            curr = next;
        }
        for (int i = 0; i < kMaxLevel; ++i) {
            head_->forward[i] = nullptr;
        }
        level_ = 1;
        size_ = 0;
    }

    std::size_t size() const {
        return size_;
    }

    int level() const {
        return level_;
    }

private:
    struct Node {
        std::string key;
        V value;
        std::vector<Node*> forward;

        Node(std::string k, V v, int lvl)
            : key(std::move(k)), value(std::move(v)), forward(lvl, nullptr) {}
    };

    int random_level() {
        int lvl = 1;
        while (dist_(rng_) < p_ && lvl < kMaxLevel) {
            ++lvl;
        }
        return lvl;
    }

    double p_;
    int level_;
    std::size_t size_;
    Node* head_;
    std::mt19937 rng_;
    std::uniform_real_distribution<double> dist_;
};

}
