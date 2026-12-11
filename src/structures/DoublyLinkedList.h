#pragma once
#include <cstddef>
#include <vector>
using namespace std;

template <typename T>
class DoublyLinkedList {
public:
    struct Node {
        T data;
        Node* prev = nullptr;
        Node* next = nullptr;
        explicit Node(const T& d) : data(d) {}
    };

    DoublyLinkedList() = default;
    ~DoublyLinkedList() { clear(); }
    DoublyLinkedList(const DoublyLinkedList&) = delete;
    DoublyLinkedList& operator=(const DoublyLinkedList&) = delete;

    Node* head() const { return head_; }
    Node* tail() const { return tail_; }
    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    Node* nextOf(Node* node) const { return node ? node->next : nullptr; }
    Node* prevOf(Node* node) const { return node ? node->prev : nullptr; }

    Node* pushBack(const T& value) { return insertBefore(nullptr, value); }
    Node* pushFront(const T& value) { return insertAfter(nullptr, value); }

    Node* insertAfter(Node* pos, const T& value) {
        Node* node = new Node(value);

        Node* before = pos ? pos : tail_;
        Node* after = pos ? pos->next : head_;
        linkBetween(node, before, after);

        if (pos == nullptr) head_ = node;
        else if (pos == tail_) tail_ = node;

        ++size_;
        return node;
    }

    Node* insertBefore(Node* pos, const T& value) {
        Node* node = new Node(value);

        Node* before = pos ? pos->prev : tail_;
        Node* after = pos ? pos : head_;
        linkBetween(node, before, after);

        if (pos == nullptr) tail_ = node;
        else if (pos == head_) head_ = node;

        ++size_;
        return node;
    }

    void remove(Node* node) {
        unlink(node);
        delete node;
        --size_;
    }

    void moveBefore(Node* node, Node* pos) {
        if (node == pos) return;

        unlink(node);

        Node* before = pos ? pos->prev : tail_;
        Node* after = pos ? pos : head_;
        linkBetween(node, before, after);

        if (pos == nullptr) tail_ = node;
        else if (pos == head_) head_ = node;
    }

    void moveAfter(Node* node, Node* pos) {
        if (node == pos) return;

        unlink(node);

        Node* before = pos ? pos : tail_;
        Node* after = pos ? pos->next : head_;
        linkBetween(node, before, after);

        if (pos == nullptr) head_ = node;
        else if (pos == tail_) tail_ = node;
    }

    Node* nodeAt(size_t index) const {
        if (index >= size_) return nullptr;

        Node* node;
        if (index < size_ / 2) {
            node = head_;
            for (size_t i = 0; i < index; ++i) {
                node = node->next;
            }
        } else {
            node = tail_;
            for (size_t i = size_ - 1; i > index; --i) {
                node = node->prev;
            }
        }
        return node;
    }

    Node* find(const T& value) const {
        Node* node = head_;
        for (size_t i = 0; i < size_; ++i) {
            if (node->data == value) return node;
            node = node->next;
        }
        return nullptr;
    }

    void clear() {
        Node* node = head_;
        for (size_t i = 0; i < size_; ++i) {
            Node* following = node->next;
            delete node;
            node = following;
        }
        head_ = nullptr;
        tail_ = nullptr;
        size_ = 0;
    }

    vector<T> toVector() const {
        vector<T> result;
        result.reserve(size_);

        Node* node = head_;
        for (size_t i = 0; i < size_; ++i) {
            result.push_back(node->data);
            node = node->next;
        }
        return result;
    }

private:
    void unlink(Node* node) {
        if (size_ == 1) {
            head_ = nullptr;
            tail_ = nullptr;
        } else {
            node->prev->next = node->next;
            node->next->prev = node->prev;

            if (node == head_) head_ = node->next;
            if (node == tail_) tail_ = node->prev;
        }

        node->prev = nullptr;
        node->next = nullptr;
    }

    void linkBetween(Node* node, Node* before, Node* after) {
        if (before == nullptr && after == nullptr) {
            node->prev = node;
            node->next = node;
            head_ = node;
            tail_ = node;
            return;
        }

        node->prev = before;
        node->next = after;
        before->next = node;
        after->prev = node;
    }

    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    size_t size_ = 0;
};