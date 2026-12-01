
// src/skills/skill_index.cpp — Spec §6.3

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

#include <unordered_map>
#include <utility>
#include <vector>

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    // Add each unique word to its document list
    for (const std::string& word : unique_tokens(text)) {
        postings_[word].push_back(doc_id);
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    // Find the document list for the given word
    auto found = postings_.find(std::string(word));
    if (found == postings_.end()) return nullptr;
    return &found->second;
}

std::size_t SkillIndex::word_count() const noexcept {
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    // Count matching words for each document
    // Repeated query words only count once
    std::unordered_map<std::size_t, std::size_t> scores;
    for (const std::string& word : unique_tokens(query)) {
        auto found = postings_.find(word);
        if (found == postings_.end()) continue;
        for (std::size_t documentId : found->second) {
            ++scores[documentId];
        }
    }

    // Store each document with its matching score
    std::vector<std::pair<std::size_t, std::size_t>> candidates;
    candidates.reserve(scores.size());
    for (const auto& entry : scores) {
        candidates.emplace_back(entry.second, entry.first);
    }

    // Rank higher scores first and use smaller IDs for ties
    auto lowerPriority = [](const std::pair<std::size_t, std::size_t>& first,
                            const std::pair<std::size_t, std::size_t>& second) {
        if (first.first != second.first) return first.first < second.first;
        return first.second > second.second;
    };
    const auto bestMatches = top_k(candidates, k, lowerPriority);

    // Return the document IDs in ranked order
    std::vector<std::size_t> result;
    result.reserve(bestMatches.size());
    for (const auto& match : bestMatches) {
        result.push_back(match.second);
    }
    return result;
}
