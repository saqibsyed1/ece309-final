#include "core/sentinel_scanner.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

SentinelScanner::SentinelScanner(std::string sentinel)
    : sentinel_(std::move(sentinel)) {
    if (sentinel_.empty()) throw std::invalid_argument("Sentinel must not be empty");
}

SentinelScanner::Out SentinelScanner::feed(std::string_view chunk) {
    if (stopped_) return {"", true};
    std::string text = pending_;
    if (!chunk.empty()) text.append(chunk.data(), chunk.size());
    const auto match = text.find(sentinel_);
    if (match != std::string::npos) {
        pending_.clear();
        stopped_ = true;
        return {text.substr(0, match), true};
    }
    // A future match can only begin in these last L-1 characters.
    const auto keep = std::min(text.size(), sentinel_.size() - 1);
    const auto safe = text.size() - keep;
    pending_ = text.substr(safe);
    return {text.substr(0, safe), false};
}

SentinelScanner::Out SentinelScanner::flush() {
    std::string remaining;
    remaining.swap(pending_);
    return {std::move(remaining), stopped_};
}
