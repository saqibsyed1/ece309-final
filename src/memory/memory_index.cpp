
// src/memory/memory_index.cpp — Spec §4.3

#include "memory/memory_index.h"

#include <utility>
#include <vector>

MemoryIndex::~MemoryIndex() {
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec) {
    // Go through the tree to find an empty spot for the new node
    // Smaller IDs go left and larger IDs go right
    // Return false if the ID already exists
    // Use a loop to avoid recursion with large trees
    Node** link = &root_;
    while (*link != nullptr) {
        if (rec.id == (*link)->rec.id) {
            return false;
        }
        link = (rec.id < (*link)->rec.id) ? &(*link)->left : &(*link)->right;
    }

    *link = new Node{std::move(rec), nullptr, nullptr};
    ++count_;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    // Search for the matching ID in the tree
    // Move left for smaller IDs and right for larger IDs
    // Return nullptr if the ID is not found
    const Node* currentNode = root_;
    while (currentNode != nullptr) {
        if (id == currentNode->rec.id) {
            return &currentNode->rec;
        }
        currentNode = (id < currentNode->rec.id) ? currentNode->left : currentNode->right;
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    // Find the node with the matching ID
    // Keep track of the link to handle root removal
    Node** link = &root_;
    while (*link != nullptr && (*link)->rec.id != id) {
        link = (id < (*link)->rec.id) ? &(*link)->left : &(*link)->right;
    }
    if (*link == nullptr) {
        return false;                       // ID not found
    }

    Node* targetNode = *link;
    if (targetNode->left == nullptr) {
        *link = targetNode->right;          // No left child
    } else if (targetNode->right == nullptr) {
        *link = targetNode->left;           // No right child
    } else {
        // For two children, find the smallest node in the right subtree
        // Move the successor into the removed node's position
        // Reconnect any remaining child nodes
        Node** successorLink = &targetNode->right;
        while ((*successorLink)->left != nullptr) {
            successorLink = &(*successorLink)->left;
        }
        Node* successor = *successorLink;
        *successorLink = successor->right;  // Remove successor from old position
        successor->left = targetNode->left;
        successor->right = targetNode->right;
        *link = successor;
    }

    delete targetNode;
    --count_;                               // Decrease count after removal
    return true;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    // Find the longest path from the root to a leaf
    // Return 0 for an empty tree
    // Use a stack to avoid recursion for large trees
    std::size_t maxDepth = 0;
    std::vector<std::pair<const Node*, std::size_t>> stack;
    if (root_ != nullptr) stack.emplace_back(root_, 1);
    while (!stack.empty()) {
        auto [node, depth] = stack.back();
        stack.pop_back();
        if (depth > maxDepth) maxDepth = depth;
        if (node->left)  stack.emplace_back(node->left, depth + 1);
        if (node->right) stack.emplace_back(node->right, depth + 1);
    }
    return maxDepth;
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    // Visit nodes in ascending ID order
    // Start with the left subtree, then the node, then the right subtree
    // Use a stack instead of recursion
    std::vector<const Node*> stack;
    const Node* currentNode = root_;
    while (currentNode != nullptr || !stack.empty()) {
        while (currentNode != nullptr) {
            stack.push_back(currentNode);
            currentNode = currentNode->left;
        }
        currentNode = stack.back();
        stack.pop_back();
        fn(currentNode->rec);
        currentNode = currentNode->right;
    }
}

void MemoryIndex::clear() {
    // Delete all nodes without using recursion
    // Move left children up until no left child remains
    // Delete each node and continue through the right side
    Node* currentNode = root_;
    while (currentNode != nullptr) {
        if (currentNode->left != nullptr) {
            Node* leftNode = currentNode->left;
            currentNode->left = leftNode->right;
            leftNode->right = currentNode;
            currentNode = leftNode;
        } else {
            Node* nextNode = currentNode->right;
            delete currentNode;
            currentNode = nextNode;
        }
    }
    root_ = nullptr;
    count_ = 0;
}
