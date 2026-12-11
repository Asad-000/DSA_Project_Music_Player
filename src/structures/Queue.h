#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>
using namespace std;

template <typename T>
class Queue {
    struct Node {
        T value;
        Node* next = nullptr;
        explicit Node(const T& v) : value(v) {}
    };

public:
    Queue() = default;
    ~Queue() { clear(); }
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    void enqueue(const T& value) {
        Node* node = new Node(value);

        if (tail_ != nullptr) {
            tail_->next = node;
        } else {
            head_ = node;
        }
        tail_ = node;
        ++size_;
    }

    T dequeue() {
        if (head_ == nullptr) {
            throw out_of_range("Queue::dequeue on empty queue");
        }

        Node* node = head_;
        T value = node->value;

        head_ = node->next;
        if (head_ == nullptr) {
            tail_ = nullptr;
        }

        delete node;
        --size_;
        return value;
    }

    const T& front() const {
        if (head_ == nullptr) {
            throw out_of_range("Queue::front on empty queue");
        }
        return head_->value;
    }

    bool removeAt(size_t index) {
        if (index >= size_) return false;

        Node* before = nullptr;
        Node* node = head_;
        for (size_t i = 0; i < index; ++i) {
            before = node;
            node = node->next;
        }

        if (before != nullptr) {
            before->next = node->next;
        } else {
            head_ = node->next;
        }

        if (node == tail_) {
            tail_ = before;
        }

        delete node;
        --size_;
        return true;
    }

    bool empty() const { return size_ == 0; }
    size_t size() const { return size_; }

    void clear() {
        while (head_ != nullptr) {
            Node* node = head_;
            head_ = node->next;
            delete node;
        }
        tail_ = nullptr;
        size_ = 0;
    }

    vector<T> toVector() const {
        vector<T> result;
        result.reserve(size_);

        for (Node* node = head_; node != nullptr; node = node->next) {
            result.push_back(node->value);
        }
        return result;
    }

private:
    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    size_t size_ = 0;
};