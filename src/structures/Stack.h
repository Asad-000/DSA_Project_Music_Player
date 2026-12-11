#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>
using namespace std;

template <typename T>
class Stack {
    struct Node {
        T value;
        Node* next;
        Node(const T& v, Node* n) : value(v), next(n) {}
    };

public:
    Stack() = default;
    ~Stack() { clear(); }
    Stack(const Stack&) = delete;
    Stack& operator=(const Stack&) = delete;

    void push(const T& value) {
        top_ = new Node(value, top_);
        ++size_;
    }

    T pop() {
        if (top_ == nullptr) {
            throw out_of_range("Stack::pop on empty stack");
        }

        Node* node = top_;
        T value = node->value;

        top_ = node->next;
        delete node;
        --size_;
        return value;
    }

    const T& top() const {
        if (top_ == nullptr) {
            throw out_of_range("Stack::top on empty stack");
        }
        return top_->value;
    }

    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }

    void clear() {
        while (top_ != nullptr) {
            Node* node = top_;
            top_ = node->next;
            delete node;
        }
        size_ = 0;
    }

    vector<T> toVector() const {
        vector<T> result;
        result.reserve(size_);

        for (Node* node = top_; node != nullptr; node = node->next) {
            result.push_back(node->value);
        }
        return result;
    }

private:
    Node* top_ = nullptr;
    size_t size_ = 0;
};