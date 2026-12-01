#include "core/conversation.h"
#include <limits>
#include <stdexcept>
#include <utility>

Conversation::~Conversation() { delete[] data_; }

Conversation::Conversation(const Conversation& other) {
    if (other.size_ == 0) return;
    Message* fresh = new Message[other.capacity_];
    try {
        for (std::size_t i = 0; i < other.size_; ++i) fresh[i] = other.data_[i];
    } catch (...) {
        delete[] fresh;
        throw;
    }
    data_ = fresh;
    size_ = other.size_;
    capacity_ = other.capacity_;
}

void Conversation::swap(Conversation& other) noexcept {
    using std::swap;
    swap(data_, other.data_);
    swap(size_, other.size_);
    swap(capacity_, other.capacity_);
}

Conversation& Conversation::operator=(const Conversation& other) {
    if (this != &other) {
        Conversation copy(other); // Finish the potentially throwing copy first.
        swap(copy);              // copy now owns our old storage.
    }
    return *this;
}

Conversation::Conversation(Conversation&& other) noexcept { swap(other); }

Conversation& Conversation::operator=(Conversation&& other) noexcept {
    if (this != &other) {
        Conversation moved(std::move(other));
        swap(moved);
    }
    return *this;
}

void Conversation::append(Message m) {
    if (size_ == capacity_) {
        const auto limit = std::numeric_limits<std::size_t>::max() / sizeof(Message);
        if (capacity_ > limit / 2) throw std::length_error("Conversation too large");
        const auto next = capacity_ == 0 ? std::size_t{1} : capacity_ * 2;
        Message* fresh = new Message[next];
        // Message's implicit move assignment is noexcept (enum + std::string).
        for (std::size_t i = 0; i < size_; ++i) fresh[i] = std::move(data_[i]);
        delete[] data_;
        data_ = fresh;
        capacity_ = next;
    }
    data_[size_] = std::move(m);
    ++size_;
}

const Message& Conversation::at(std::size_t i) const {
    if (i >= size_) throw std::out_of_range("Conversation index out of range");
    return data_[i];
}
