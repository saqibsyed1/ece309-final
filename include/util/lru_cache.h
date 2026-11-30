// include/util/lru_cache.h
#pragma once
#include <cstddef>
#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

template <typename Key, typename Value, typename Hash = std::hash<Key>>
class LruCache {
public:
    struct Stats {
        std::size_t hits = 0;        // Number of successful lookups
        std::size_t misses = 0;      // Number of failed lookups
        std::size_t evictions = 0;   // Number of entries removed when full
    };

    // Set the maximum number of entries the cache can hold
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // Clear all nodes when the cache is destroyed
    ~LruCache() { clear(); }

    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    // Look for a key in the cache
    // If found, update its position and count a hit
    // If not found, count a miss and return nullptr
    const Value* get(const Key& key) {
        auto found = map_.find(key);
        if (found == map_.end()) {
            ++stats_.misses;
            return nullptr;
        }
        ++stats_.hits;
        Node* currentNode = found->second;
        move_to_front(currentNode);
        return &currentNode->value;
    }

    // Add a new entry or update an existing one
    // Remove the least recently used entry if the cache is full
    // A cache with zero capacity does not store anything
    void put(const Key& key, Value value) {
        if (capacity_ == 0) return;

        auto found = map_.find(key);
        if (found != map_.end()) {
            Node* currentNode = found->second;
            currentNode->value = std::move(value);
            move_to_front(currentNode);
            return;
        }

        const bool isFull = map_.size() >= capacity_;

        // Create the new node before removing any old entries
        // Keep ownership until the map insertion is successful
        std::unique_ptr<Node> newNode(new Node{key, std::move(value), nullptr, nullptr});

        // Add the node to the map before changing the linked list
        // If insertion fails, the new node is automatically deleted
        map_.emplace(newNode->key, newNode.get());

        // Release ownership and place the new node at the front
        Node* nodePtr = newNode.release();
        push_front(nodePtr);

        // Remove the least recently used entry if the cache was full
        // Delete the map entry before freeing the node
        if (isFull) {
            Node* oldNode = tail_;
            unlink(oldNode);
            map_.erase(oldNode->key);
            delete oldNode;
            ++stats_.evictions;
        }
    }

    // Check if a key exists without changing its position or stats
    bool contains(const Key& key) const {
        return map_.find(key) != map_.end();
    }

    // Remove a key if found and return true
    // Return false if the key does not exist
    bool erase(const Key& key) {
        auto found = map_.find(key);
        if (found == map_.end()) return false;
        Node* currentNode = found->second;
        map_.erase(found);
        unlink(currentNode);
        delete currentNode;
        return true;
    }

    // Remove all entries but keep the current stats
    void clear() {
        Node* currentNode = head_;
        while (currentNode != nullptr) {
            Node* nextNode = currentNode->next;   // Save the next node before deleting
            delete currentNode;
            currentNode = nextNode;
        }
        map_.clear();
        head_ = nullptr;
        tail_ = nullptr;
    }

    std::size_t size() const noexcept { return map_.size(); }
    std::size_t capacity() const noexcept { return capacity_; }
    Stats       stats() const noexcept { return stats_; }

    // Return keys starting with the most recently used
    std::vector<Key> keys_mru_to_lru() const {
        std::vector<Key> keys;
        for (Node* currentNode = head_; currentNode != nullptr; currentNode = currentNode->next) keys.push_back(currentNode->key);
        return keys;
    }

private:
    struct Node {
        Key   key;
        Value value;
        Node* prev;
        Node* next;
    };

    // Remove a node from the linked list
    // Update the head or tail if needed
    void unlink(Node* currentNode) {
        if (currentNode->prev) currentNode->prev->next = currentNode->next;
        else         head_ = currentNode->next;

        if (currentNode->next) currentNode->next->prev = currentNode->prev;
        else         tail_ = currentNode->prev;

        currentNode->prev = nullptr;
        currentNode->next = nullptr;
    }

    // Add a node to the front of the linked list
    void push_front(Node* currentNode) {
        currentNode->prev = nullptr;
        currentNode->next = head_;
        if (head_) head_->prev = currentNode;
        head_ = currentNode;
        if (!tail_) tail_ = currentNode;
    }

    void move_to_front(Node* currentNode) {
        if (currentNode == head_) return;
        unlink(currentNode);
        push_front(currentNode);
    }

    std::unordered_map<Key, Node*, Hash> map_;
    Node*       head_ = nullptr;
    Node*       tail_ = nullptr;
    std::size_t capacity_;
    Stats       stats_;
};
