
// include/util/min_heap.h
#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

template <typename T, typename Less = std::less<T>>
class MinHeap {
public:
    explicit MinHeap(Less less = Less()) : less_(std::move(less)) {}

    // Add a new value to the heap
    void push(T value) {
        data_.push_back(std::move(value));
        sift_up(data_.size() - 1);
    }

    // Get the smallest value without removing it
    // Throw an error if the heap is empty
    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap::top: heap is empty");
        }
        return data_[0];
    }

    // Remove and return the smallest value
    // Throw an error if the heap is empty
    T pop() {
        if (data_.empty()) {
            throw std::out_of_range("MinHeap::pop: heap is empty");
        }
        T result = std::move(data_[0]);
        if (data_.size() == 1) {
            data_.pop_back();
            return result;
        }
        data_[0] = std::move(data_.back());
        data_.pop_back();
        sift_down(0);
        return result;
    }

    std::size_t size() const noexcept { return data_.size(); }
    bool        empty() const noexcept { return data_.empty(); }
    void        clear() noexcept { data_.clear(); }

private:
    // Find the parent index and move smaller values upward
    void sift_up(std::size_t index) {
        while (index > 0) {
            std::size_t parent = (index - 1) / 2;
            if (less_(data_[index], data_[parent])) {
                std::swap(data_[index], data_[parent]);
                index = parent;
            } else {
                break;
            }
        }
    }

    void sift_down(std::size_t index) {
        const std::size_t heapSize = data_.size();
        while (true) {
            std::size_t leftChild = 2 * index + 1;
            if (leftChild >= heapSize) break;  // No children left to check

            // Compare the children and find the smaller one
            std::size_t smallerChild = leftChild;
            std::size_t rightChild = leftChild + 1;
            if (rightChild < heapSize && less_(data_[rightChild], data_[leftChild])) {
                smallerChild = rightChild;
            }

            if (less_(data_[smallerChild], data_[index])) {
                std::swap(data_[index], data_[smallerChild]);
                index = smallerChild;
            } else {
                break;
            }
        }
    }

    std::vector<T> data_;
    Less           less_;
};

// Find the k largest values and sort them from largest to smallest
// Return an empty vector if k is 0 or the input is empty
// Return all values in descending order if k exceeds the input size
// Time complexity: O(n log k), space complexity: O(k)
template <typename T, typename Less = std::less<T>>
std::vector<T> top_k(const std::vector<T>& items, std::size_t k, Less less = Less()) {
    if (k == 0 || items.empty()) return {};

    MinHeap<T, Less> heap(less);
    for (const T& item : items) {
        if (heap.size() < k) {
            heap.push(item);
        } else if (less(heap.top(), item)) {
            heap.pop();
            heap.push(item);
        }
    }

    // Reverse the result since the heap removes smaller values first
    std::vector<T> result;
    result.reserve(heap.size());
    while (!heap.empty()) {
        result.push_back(heap.pop());
    }
    std::reverse(result.begin(), result.end());
    return result;
}
