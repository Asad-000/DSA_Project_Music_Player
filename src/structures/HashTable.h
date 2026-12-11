#pragma once
#include <cstddef>
#include <functional>
#include <vector>
using namespace std;

template <typename K, typename V, typename Hash = hash<K>>
class HashTable {
    struct Node {
        K key;
        V value;
        Node* next;
        Node(const K& k, const V& v, Node* n) : key(k), value(v), next(n) {}
    };

public:
    explicit HashTable(size_t initialBuckets = 16)
        : buckets_(initialBuckets < 4 ? 4 : initialBuckets, nullptr) {}
    ~HashTable() { clear(); }
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    bool put(const K& key, const V& value) {
        size_t bucket = indexFor(key, buckets_.size());

        for (Node* node = buckets_[bucket]; node != nullptr; node = node->next) {
            if (node->key == key) {
                node->value = value;
                return false;
            }
        }

        if ((size_ + 1) * 4 > buckets_.size() * 3) {
            rehash(buckets_.size() * 2);
            bucket = indexFor(key, buckets_.size());
        }

        buckets_[bucket] = new Node(key, value, buckets_[bucket]);
        ++size_;
        return true;
    }

    V* find(const K& key) {
        for (Node* node = buckets_[indexFor(key, buckets_.size())]; node != nullptr; node = node->next) {
            if (node->key == key) return &node->value;
        }
        return nullptr;
    }

    const V* find(const K& key) const {
        for (const Node* node = buckets_[indexFor(key, buckets_.size())]; node != nullptr; node = node->next) {
            if (node->key == key) return &node->value;
        }
        return nullptr;
    }

    bool contains(const K& key) const { return find(key) != nullptr; }

    bool remove(const K& key) {
        size_t bucket = indexFor(key, buckets_.size());

        Node* before = nullptr;
        for (Node* node = buckets_[bucket]; node != nullptr; before = node, node = node->next) {
            if (node->key == key) {
                if (before != nullptr) {
                    before->next = node->next;
                } else {
                    buckets_[bucket] = node->next;
                }
                delete node;
                --size_;
                return true;
            }
        }
        return false;
    }

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        for (Node*& head : buckets_) {
            while (head != nullptr) {
                Node* following = head->next;
                delete head;
                head = following;
            }
        }
        size_ = 0;
    }

    template <typename F>
    void forEach(F f) const {
        for (const Node* head : buckets_) {
            for (const Node* node = head; node != nullptr; node = node->next) {
                f(node->key, node->value);
            }
        }
    }

private:
    size_t indexFor(const K& key, size_t bucketCount) const {
        return Hash()(key) % bucketCount;
    }

    void rehash(size_t newBucketCount) {
        vector<Node*> newBuckets(newBucketCount, nullptr);

        for (Node* node : buckets_) {
            while (node != nullptr) {
                Node* following = node->next;

                size_t bucket = indexFor(node->key, newBucketCount);
                node->next = newBuckets[bucket];
                newBuckets[bucket] = node;

                node = following;
            }
        }

        buckets_.swap(newBuckets);
    }

    vector<Node*> buckets_;
    size_t size_ = 0;
};