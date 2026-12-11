#pragma once
#include <cstddef>
#include <utility>
#include <vector>

#include "HashTable.h"
using namespace std;

class PlayCountHeap {
    struct Entry {
        int id;
        int count;
    };

public:
    void setCount(int id, int newCount) {
        size_t* position = pos_.find(id);

        if (position == nullptr) {
            items_.push_back({id, newCount});
            pos_.put(id, items_.size() - 1);
            siftUp(items_, items_.size() - 1, &pos_);
            return;
        }

        size_t i = *position;
        items_[i].count = newCount;
        siftUp(items_, i, &pos_);
        siftDown(items_, *pos_.find(id), &pos_);
    }

    void increment(int id) {
        size_t* position = pos_.find(id);
        if (position == nullptr) {
            setCount(id, 1);
        } else {
            setCount(id, items_[*position].count + 1);
        }
    }

    int count(int id) const {
        const size_t* position = pos_.find(id);
        if (position == nullptr) return 0;
        return items_[*position].count;
    }

    vector<pair<int, int>> top(size_t n) const {
        vector<Entry> copy = items_;
        vector<pair<int, int>> result;

        while (result.size() < n && !copy.empty()) {
            result.emplace_back(copy[0].id, copy[0].count);

            copy[0] = copy.back();
            copy.pop_back();

            if (!copy.empty()) siftDown(copy, 0, nullptr);
        }
        return result;
    }

    size_t size() const { return items_.size(); }

    void clear() {
        items_.clear();
        pos_.clear();
    }

private:
    static bool better(const Entry& x, const Entry& y) {
        if (x.count != y.count) return x.count > y.count;
        return x.id < y.id;
    }

    static void swapAt(vector<Entry>& v, size_t i, size_t j, HashTable<int, size_t>* pos) {
        swap(v[i], v[j]);
        if (pos != nullptr) {
            pos->put(v[i].id, i);
            pos->put(v[j].id, j);
        }
    }

    static void siftUp(vector<Entry>& v, size_t i, HashTable<int, size_t>* pos) {
        while (i > 0) {
            size_t parent = (i - 1) / 2;

            if (!better(v[i], v[parent])) break;

            swapAt(v, i, parent, pos);
            i = parent;
        }
    }

    static void siftDown(vector<Entry>& v, size_t i, HashTable<int, size_t>* pos) {
        while (true) {
            size_t leftChild = 2 * i + 1;
            size_t rightChild = leftChild + 1;
            size_t best = i;

            if (leftChild < v.size() && better(v[leftChild], v[best])) best = leftChild;
            if (rightChild < v.size() && better(v[rightChild], v[best])) best = rightChild;

            if (best == i) break;

            swapAt(v, i, best, pos);
            i = best;
        }
    }

    vector<Entry> items_;
    HashTable<int, size_t> pos_;
};