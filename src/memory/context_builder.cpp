
// src/memory/context_builder.cpp — Spec §4.4

#include "memory/context_builder.h"
#include "util/min_heap.h"

#include <utility>
#include <vector>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    // Start with all items selected and calculate the total tokens
    // If the total is within the budget, keep everything
    // Otherwise remove lower priority items until the budget is met
    // Pinned items, system messages, and recent items cannot be removed

    std::vector<bool> keep(items.size(), true);
    std::size_t totalTokens = 0;
    for (const ContextItem& item : items) {
        totalTokens += item.tokens;
    }

    if (totalTokens > budget) {
        // Find where the protected recent items start
        // Handle cases where keep_recent is larger than the item count
        const std::size_t recentStart =
            (keep_recent >= items.size()) ? 0 : items.size() - keep_recent;

        MinHeap<std::pair<int, std::size_t>> heap;
        for (std::size_t index = 0; index < items.size(); ++index) {
            const bool isRecent = index >= recentStart;
            const bool isProtected = items[index].pinned || items[index].role == Role::System;
            if (isRecent || isProtected) continue;
            heap.push({drop_rank(items[index].role), index});
        }

        // Remove the lowest priority items until the total fits
        // The heap removes older items first when priorities match
        while (totalTokens > budget && !heap.empty()) {
            const std::pair<int, std::size_t> removedItem = heap.pop();
            keep[removedItem.second] = false;
            totalTokens -= items[removedItem.second].tokens;
        }
    }

    // Store the remaining item indices in their original order
    ContextPlan plan;
    for (std::size_t index = 0; index < items.size(); ++index) {
        if (keep[index]) plan.keep.push_back(index);
    }
    plan.total_tokens = totalTokens;        // Total tokens from kept items
    plan.over_budget = totalTokens > budget; // Check if the budget is still exceeded
    return plan;
}
