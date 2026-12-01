#include "tools/tool_registry.h"
#include <cstdint>
#include <stdexcept>
#include <utility>

ToolRegistry::ToolRegistry() : buckets_(16) {}
ToolRegistry::~ToolRegistry() = default;
std::size_t ToolRegistry::hash(std::string_view key) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char ch : key) { h ^= ch; h *= 1099511628211ULL; }
    return static_cast<std::size_t>(h);
}
void ToolRegistry::rehash() {
    if (buckets_.size() > buckets_.max_size() / 2)
        throw std::length_error("registry too large");
    std::vector<std::list<Entry>> next(buckets_.size() * 2);
    // Allocate first; then transfer nodes without allocating or moving tools.
    for (auto& chain : buckets_) {
        while (!chain.empty()) {
            const auto index = hash(chain.front().key) % next.size();
            next[index].splice(next[index].end(), chain, chain.begin());
        }
    }
    buckets_.swap(next);
}
bool ToolRegistry::add(std::unique_ptr<Tool> tool) {
    if (!tool) return false;
    std::string key = tool->name();
    if (find(key)) return false;
    if (size_ + 1 > buckets_.size() - buckets_.size() / 4) rehash();
    const auto index = hash(key) % buckets_.size();
    buckets_[index].push_back(Entry{std::move(key), std::move(tool)});
    ++size_;
    return true;
}
Tool* ToolRegistry::find(std::string_view name) const {
    for (const auto& entry : buckets_[hash(name) % buckets_.size()])
        if (entry.key == name) return entry.tool.get();
    return nullptr;
}
std::size_t ToolRegistry::size() const noexcept { return size_; }
std::size_t ToolRegistry::bucket_count() const noexcept { return buckets_.size(); }
double ToolRegistry::load_factor() const noexcept {
    return static_cast<double>(size_) / static_cast<double>(buckets_.size());
}
void ToolRegistry::for_each(const std::function<void(const Tool&)>& fn) const {
    for (const auto& chain : buckets_)
        for (const auto& entry : chain) fn(*entry.tool);
}
std::size_t ToolRegistry::max_probe_length() const {
    std::size_t longest = 0;
    for (const auto& chain : buckets_)
        if (chain.size() > longest) longest = chain.size();
    return longest;
}
