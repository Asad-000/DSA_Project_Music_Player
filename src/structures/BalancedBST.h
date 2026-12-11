#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>
using namespace std;

template <typename T, typename Less = less<T>>
class BalancedBST {
    struct Node {
        T value;
        Node* left = nullptr;
        Node* right = nullptr;
        int height = 1;
        explicit Node(const T& v) : value(v) {}
    };

public:
    BalancedBST() = default;
    ~BalancedBST() { destroy(root_); }
    BalancedBST(const BalancedBST&) = delete;
    BalancedBST& operator=(const BalancedBST&) = delete;

    void insert(const T& v) { root_ = insert(root_, v); }

    size_t size() const { return size_; }

    int height() const { return heightOf(root_); }

    void clear() {
        destroy(root_);
        root_ = nullptr;
        size_ = 0;
    }

    vector<T> toVector() const {
        vector<T> result;
        result.reserve(size_);

        vector<const Node*> pending;
        const Node* current = root_;

        while (current != nullptr || !pending.empty()) {
            while (current != nullptr) {
                pending.push_back(current);
                current = current->left;
            }

            current = pending.back();
            pending.pop_back();
            result.push_back(current->value);

            current = current->right;
        }
        return result;
    }

private:
    static int heightOf(const Node* node) {
        if (node == nullptr) return 0;
        return node->height;
    }

    static void updateHeight(Node* node) {
        node->height = 1 + max(heightOf(node->left), heightOf(node->right));
    }

    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    static Node* rebalance(Node* node) {
        updateHeight(node);
        int balance = heightOf(node->left) - heightOf(node->right);

        if (balance > 1) {
            if (heightOf(node->left->left) < heightOf(node->left->right)) {
                node->left = rotateLeft(node->left);
            }
            return rotateRight(node);
        }

        if (balance < -1) {
            if (heightOf(node->right->right) < heightOf(node->right->left)) {
                node->right = rotateRight(node->right);
            }
            return rotateLeft(node);
        }

        return node;
    }

    Node* insert(Node* node, const T& v) {
        if (node == nullptr) {
            ++size_;
            return new Node(v);
        }

        if (less_(v, node->value)) {
            node->left = insert(node->left, v);
        } else {
            node->right = insert(node->right, v);
        }

        return rebalance(node);
    }

    static void destroy(Node* node) {
        if (node == nullptr) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    Node* root_ = nullptr;
    size_t size_ = 0;
    Less less_;
};