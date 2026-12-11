#pragma once
#include <string>
#include <vector>

#include "MergeSort.h"
#include "TextSearch.h"
using namespace std;

class GeneralTree {
public:
    struct Node {
        string label;
        int songId = -1;
        vector<Node*> children;
    };

    GeneralTree() : root_(new Node) {}
    ~GeneralTree() { destroy(root_); }
    GeneralTree(const GeneralTree&) = delete;
    GeneralTree& operator=(const GeneralTree&) = delete;

    Node* root() { return root_; }
    const Node* root() const { return root_; }

    Node* findOrAddChild(Node* parent, const string& label) {
        for (Node* child : parent->children) {
            bool isGroupNode = (child->songId < 0);
            if (isGroupNode && child->label == label) {
                return child;
            }
        }

        Node* node = new Node;
        node->label = label;
        parent->children.push_back(node);
        return node;
    }

    Node* addLeaf(Node* parent, const string& label, int songId) {
        Node* node = new Node;
        node->label = label;
        node->songId = songId;
        parent->children.push_back(node);
        return node;
    }

    void sortChildren() { sortRec(root_); }

    void clear() {
        destroy(root_);
        root_ = new Node;
    }

private:
    static void sortRec(Node* node) {
        mergeSort(node->children, [](const Node* a, const Node* b) {
            return textsearch::toLowerAscii(a->label) < textsearch::toLowerAscii(b->label);
        });

        for (Node* child : node->children) {
            sortRec(child);
        }
    }

    static void destroy(Node* node) {
        for (Node* child : node->children) {
            destroy(child);
        }
        delete node;
    }

    Node* root_;
};