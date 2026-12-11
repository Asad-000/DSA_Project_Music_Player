#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
using namespace std;

class Trie {
    struct Node {
        vector<pair<unsigned char, Node*>> kids;

        vector<int> ids;

        Node* child(unsigned char letter) const {
            for (const auto& kid : kids) {
                if (kid.first == letter) return kid.second;
            }
            return nullptr;
        }
    };

public:
    Trie() : root_(new Node) {}
    ~Trie() { destroy(root_); }
    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;

    void insert(const string& word, int id) {
        Node* node = root_;

        for (char ch : word) {
            unsigned char letter = lower(static_cast<unsigned char>(ch));

            Node* nextNode = node->child(letter);
            if (nextNode == nullptr) {
                nextNode = new Node;
                node->kids.emplace_back(letter, nextNode);
            }
            node = nextNode;
        }

        if (find(node->ids.begin(), node->ids.end(), id) == node->ids.end()) {
            node->ids.push_back(id);
        }
    }

    vector<int> withPrefix(const string& prefix) const {
        const Node* node = root_;
        for (char ch : prefix) {
            node = node->child(lower(static_cast<unsigned char>(ch)));
            if (node == nullptr) {
                return {};
            }
        }

        vector<int> result;
        vector<const Node*> pending{node};

        while (!pending.empty()) {
            const Node* current = pending.back();
            pending.pop_back();

            result.insert(result.end(), current->ids.begin(), current->ids.end());

            for (const auto& kid : current->kids) {
                pending.push_back(kid.second);
            }
        }

        sort(result.begin(), result.end());
        result.erase(unique(result.begin(), result.end()), result.end());
        return result;
    }

    void clear() {
        destroy(root_);
        root_ = new Node;
    }

private:
    static unsigned char lower(unsigned char letter) {
        if (letter >= 'A' && letter <= 'Z') {
            return static_cast<unsigned char>(letter + 32);
        }
        return letter;
    }

    static void destroy(Node* top) {
        vector<Node*> pending{top};

        while (!pending.empty()) {
            Node* node = pending.back();
            pending.pop_back();

            for (auto& kid : node->kids) {
                pending.push_back(kid.second);
            }
            delete node;
        }
    }

    Node* root_;
};