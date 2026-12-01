#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <numeric>
#include <random>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

TEST(heap_pops_in_order) {
    MinHeap<int> heap;
    for (int value : {5, 1, 4, 1, 3}) heap.push(value);
    CHECK_EQ(heap.size(), std::size_t{5});
    CHECK_EQ(heap.top(), 1);
    std::vector<int> values;
    while (!heap.empty()) values.push_back(heap.pop());
    CHECK_EQ(values, (std::vector<int>{1, 1, 3, 4, 5}));
}

TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    REQUIRE(cache.get("a") != nullptr);
    cache.put("c", 3);
    CHECK(cache.contains("a"));
    CHECK(!cache.contains("b"));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(cache.stats().evictions, std::size_t{1});
}

TEST(bst_remove_two_children) {
    MemoryIndex tree;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(tree.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(tree.remove(70));
    std::vector<std::uint64_t> ids;
    tree.for_each_in_order([&](const MemoryRecord& record) { ids.push_back(record.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(tree.find(70) == nullptr);
    REQUIRE(tree.find(80) != nullptr);
    CHECK_EQ(tree.find(80)->text, std::string("m80"));
    CHECK_EQ(tree.size(), std::size_t{4});
}

TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},
        {Role::User, 10, false},
        {Role::Assistant, 10, false},
        {Role::Tool, 10, false},
        {Role::Assistant, 10, false},
        {Role::Tool, 10, false},
        {Role::User, 10, false},
        {Role::Assistant, 10, false}};
    ContextPlan plan = select_context(items, 50, 2);
    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(plan.total_tokens, std::size_t{50});
    CHECK(!plan.over_budget);
}

TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy policy(2, 10.0, clock);
    CommandRequest req;
    req.program = "ls";
    CHECK(policy.evaluate(req).kind == Decision::Kind::Allow);
    clock.advance(1);
    CHECK(policy.evaluate(req).kind == Decision::Kind::Allow);
    clock.advance(1);
    CHECK(policy.evaluate(req).kind == Decision::Kind::Deny);
    clock.advance(8);
    CHECK(policy.evaluate(req).kind == Decision::Kind::Allow);
    CHECK(policy.tracked() <= 2u);
}

TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision decision = chain.evaluate(req);
    CHECK(decision.kind == Decision::Kind::Ask);
    CHECK_EQ(decision.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* afterPolicy = after.get();
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    decision = chain.evaluate(req);
    CHECK(decision.kind == Decision::Kind::Deny);
    CHECK_EQ(decision.policy, std::string("no"));
    CHECK_EQ(afterPolicy->calls, 0);
}

TEST(graph_order_and_cycle_message) {
    DepGraph graph;
    for (const char* nodeName : {"a", "b", "c", "d"}) graph.add_node(nodeName);
    graph.add_edge("a", "b");
    graph.add_edge("a", "c");
    graph.add_edge("b", "d");
    graph.add_edge("c", "d");
    std::vector<std::string> order;
    std::string error;
    REQUIRE(graph.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    graph.add_edge("c", "a");
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

TEST(index_ranking_and_ties) {
    SkillIndex index;
    index.add(0, "format numbers");
    index.add(1, "csv report with table and numbers");
    index.add(2, "table format");
    index.add(3, "unrelated");
    CHECK_EQ(index.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(index.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(index.postings("numbers") != nullptr);
    CHECK_EQ(*index.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

static std::vector<std::uint64_t> bst_ids(const MemoryIndex& tree) {
    std::vector<std::uint64_t> ids;
    tree.for_each_in_order([&](const MemoryRecord& record) { ids.push_back(record.id); });
    return ids;
}

TEST(heap_empty_throws) {
    MinHeap<int> heap;
    CHECK(heap.empty());
    CHECK_EQ(heap.size(), std::size_t{0});

    bool topFailed = false;
    try {
        (void)heap.top();
    } catch (const std::out_of_range&) {
        topFailed = true;
    }
    CHECK(topFailed);

    bool popFailed = false;
    try {
        (void)heap.pop();
    } catch (const std::out_of_range&) {
        popFailed = true;
    }
    CHECK(popFailed);
}

TEST(heap_top_k_edge_cases) {
    const std::vector<int> items{5, 1, 4, 1, 3};
    CHECK(top_k(items, 0).empty());
    CHECK_EQ(top_k(items, 2), (std::vector<int>{5, 4}));
    CHECK_EQ(top_k(items, 10), (std::vector<int>{5, 4, 3, 1, 1}));
    CHECK(top_k(std::vector<int>{}, 3).empty());
}

TEST(lru_capacity_zero) {
    LruCache<int, int> cache(0);
    cache.put(1, 10);
    CHECK_EQ(cache.size(), std::size_t{0});
    CHECK(!cache.contains(1));
    CHECK(cache.get(1) == nullptr);
    CHECK_EQ(cache.stats().misses, std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

TEST(lru_capacity_one) {
    LruCache<std::string, int> cache(1);
    cache.put("a", 1);
    cache.put("b", 2);
    CHECK(!cache.contains("a"));
    CHECK(cache.contains("b"));
    CHECK_EQ(cache.size(), std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{1});
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"b"}));
}

TEST(lru_update_existing_no_eviction) {
    LruCache<std::string, int> cache(2);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10);
    CHECK_EQ(cache.size(), std::size_t{2});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
    CHECK_EQ(cache.stats().hits, std::size_t{0});
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"a", "b"}));
    REQUIRE(cache.get("a") != nullptr);
    CHECK_EQ(*cache.get("a"), 10);
}

TEST(lru_erase_middle_and_missing) {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    CHECK(cache.erase("b"));
    CHECK(!cache.erase("b"));
    CHECK_EQ(cache.size(), std::size_t{2});
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

TEST(lru_erase_head_and_tail) {
    LruCache<std::string, int> cache(4);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.put("d", 4);

    CHECK(cache.erase("d"));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "b", "a"}));
    CHECK_EQ(cache.size(), std::size_t{3});

    CHECK(cache.erase("a"));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "b"}));
    CHECK_EQ(cache.size(), std::size_t{2});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

TEST(lru_get_counts_hits) {
    LruCache<std::string, int> cache(3);
    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);

    CHECK_EQ(cache.stats().hits, std::size_t{0});
    REQUIRE(cache.get("a") != nullptr);
    CHECK_EQ(cache.stats().hits, std::size_t{1});
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"a", "c", "b"}));

    REQUIRE(cache.get("b") != nullptr);
    CHECK_EQ(cache.stats().hits, std::size_t{2});
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"b", "a", "c"}));
    CHECK(cache.get("missing") == nullptr);
    CHECK_EQ(cache.stats().hits, std::size_t{2});
    CHECK_EQ(cache.stats().misses, std::size_t{1});
}

TEST(bst_remove_leaf_one_child_root_missing) {
    MemoryIndex tree;
    for (std::uint64_t id : {50, 30, 70, 20}) REQUIRE(tree.insert(MemoryRecord{id, "m"}));

    CHECK(!tree.remove(999));
    CHECK_EQ(tree.size(), std::size_t{4});

    REQUIRE(tree.remove(30));
    CHECK_EQ(bst_ids(tree), (std::vector<std::uint64_t>{20, 50, 70}));

    REQUIRE(tree.remove(50));
    CHECK_EQ(bst_ids(tree), (std::vector<std::uint64_t>{20, 70}));
    CHECK(tree.find(50) == nullptr);

    REQUIRE(tree.remove(20));
    CHECK_EQ(bst_ids(tree), (std::vector<std::uint64_t>{70}));
    CHECK_EQ(tree.size(), std::size_t{1});
}

TEST(bst_duplicate_height_clear) {
    MemoryIndex tree;
    CHECK_EQ(tree.height(), std::size_t{0});
    REQUIRE(tree.insert(MemoryRecord{1, "a"}));
    CHECK(!tree.insert(MemoryRecord{1, "other"}));
    CHECK_EQ(tree.size(), std::size_t{1});
    REQUIRE(tree.find(1) != nullptr);
    CHECK_EQ(tree.find(1)->text, std::string("a"));
    CHECK_EQ(tree.height(), std::size_t{1});

    for (std::uint64_t id = 2; id <= 5000; ++id) REQUIRE(tree.insert(MemoryRecord{id, "x"}));
    CHECK_EQ(tree.size(), std::size_t{5000});
    CHECK_EQ(tree.height(), std::size_t{5000});

    tree.clear();
    CHECK_EQ(tree.size(), std::size_t{0});
    CHECK_EQ(tree.height(), std::size_t{0});
    CHECK(tree.find(1) == nullptr);
    REQUIRE(tree.insert(MemoryRecord{7, "again"}));
    CHECK_EQ(tree.size(), std::size_t{1});
}

TEST(ctx_pinned_protected_and_over_budget) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},
        {Role::Tool, 10, true},
        {Role::User, 10, false},
        {Role::Assistant, 10, false}};
    ContextPlan plan = select_context(items, 0, 1);
    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 1, 3}));
    CHECK_EQ(plan.total_tokens, std::size_t{30});
    CHECK(plan.over_budget);
}

TEST(pol_allowlist_and_patterns) {
    std::vector<std::string> programs{"ls", "git"};
    AllowlistPolicy allowlist(programs);
    CommandRequest ls;
    ls.program = "ls";
    CommandRequest rm;
    rm.program = "rm";
    rm.args = {"-rf", "/"};
    CHECK(allowlist.evaluate(ls).kind == Decision::Kind::Allow);
    CHECK(allowlist.evaluate(rm).kind == Decision::Kind::Deny);

    std::vector<std::string> patterns{"rm -rf", ";", ""};
    ArgumentPatternPolicy patternPolicy(patterns);
    CHECK(patternPolicy.evaluate(rm).kind == Decision::Kind::Deny);
    CommandRequest safeRequest;
    safeRequest.program = "ls";
    safeRequest.args = {"-la"};
    CHECK(patternPolicy.evaluate(safeRequest).kind == Decision::Kind::Allow);
}

TEST(pol_confirm_listed_and_unlisted) {
    ConfirmPolicy policy(std::vector<std::string>{"rm", "sudo"});
    CommandRequest request;
    request.program = "rm";
    CHECK(policy.evaluate(request).kind == Decision::Kind::Ask);

    request.program = "ls";
    CHECK(policy.evaluate(request).kind == Decision::Kind::Allow);
}

TEST(pol_chain_empty_null_and_all_allow) {
    PolicyChain chain;
    CommandRequest req;
    req.program = "git";

    Decision decision = chain.evaluate(req);
    CHECK(decision.kind == Decision::Kind::Deny);
    CHECK_EQ(decision.policy, std::string("chain"));

    CHECK(!chain.add(nullptr));
    CHECK_EQ(chain.size(), std::size_t{0});

    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    decision = chain.evaluate(req);
    CHECK(decision.kind == Decision::Kind::Allow);
    CHECK_EQ(decision.policy, std::string("chain"));
    CHECK(!decision.reason.empty());
}

TEST(graph_errors_duplicates_and_dependents) {
    DepGraph graph;
    CHECK(graph.add_node("a"));
    CHECK(!graph.add_node("a"));
    graph.add_node("b");
    CHECK(graph.add_edge("a", "b"));
    CHECK(!graph.add_edge("a", "b"));
    CHECK(!graph.add_edge("nope", "b"));
    CHECK(graph.add_edge("b", "x"));

    std::vector<std::string> order;
    std::string error;
    CHECK(!graph.order_from("zzz", &order, &error));
    CHECK_EQ(error, std::string("unknown: zzz"));
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("missing: x (required by b)"));

    DepGraph otherGraph;
    for (const char* nodeName : {"b", "z", "m", "k"}) otherGraph.add_node(nodeName);
    otherGraph.add_edge("z", "b");
    otherGraph.add_edge("m", "b");
    otherGraph.add_edge("k", "m");
    CHECK_EQ(otherGraph.dependents("b"), (std::vector<std::string>{"m", "z", "k"}));
    CHECK(otherGraph.dependents("k").empty());
}

TEST(index_edge_cases) {
    SkillIndex index;
    index.add(0, "red red blue");
    REQUIRE(index.postings("red") != nullptr);
    CHECK_EQ(*index.postings("red"), (std::vector<std::size_t>{0}));
    CHECK(index.postings("nope") == nullptr);
    CHECK_EQ(index.word_count(), std::size_t{2});

    CHECK(index.search("", 5).empty());
    CHECK(index.search("red", 0).empty());
    CHECK(index.search("nope", 5).empty());
    CHECK_EQ(index.search("red red", 5), (std::vector<std::size_t>{0}));
}


TEST(pol_nested_chain) {
    auto inner = std::make_unique<PolicyChain>();
    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Deny, "blocked")));

    PolicyChain outer;
    REQUIRE(outer.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "first")));
    REQUIRE(outer.add(std::move(inner)));
    CommandRequest request;
    request.program = "git";
    Decision result = outer.evaluate(request);
    CHECK(result.kind == Decision::Kind::Deny);
    CHECK_EQ(result.policy, std::string("blocked"));
}

TEST(graph_chain_order) {
    DepGraph graph;
    for (const char* name : {"a", "b", "c", "d"}) REQUIRE(graph.add_node(name));
    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "c"));
    REQUIRE(graph.add_edge("c", "d"));
    std::vector<std::string> order;
    std::string error;
    REQUIRE(graph.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "c", "b", "a"}));
}

TEST(graph_self_loop) {
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_edge("a", "a"));
    std::vector<std::string> order;
    std::string error;
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> a"));
}

TEST(graph_three_node_cycle) {
    DepGraph graph;
    for (const char* name : {"a", "b", "c"}) REQUIRE(graph.add_node(name));
    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "c"));
    REQUIRE(graph.add_edge("c", "a"));
    std::vector<std::string> order;
    std::string error;
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));
}

TEST(heap_top_k_benchmark) {
    std::mt19937 rng(309);
    std::uniform_int_distribution<int> dist(0, 1000000);
    std::vector<int> numbers(100000);
    for (int& number : numbers) number = dist(rng);

    auto start = std::chrono::steady_clock::now();
    std::vector<int> heapResult = top_k(numbers, 10);
    auto heapEnd = std::chrono::steady_clock::now();

    std::vector<int> sorted = numbers;
    auto sortStart = std::chrono::steady_clock::now();
    std::sort(sorted.begin(), sorted.end(), std::greater<int>{});
    auto sortEnd = std::chrono::steady_clock::now();
    CHECK_EQ(heapResult, (std::vector<int>(sorted.begin(), sorted.begin() + 10)));

    auto heapTime = std::chrono::duration_cast<std::chrono::microseconds>(heapEnd - start).count();
    auto sortTime = std::chrono::duration_cast<std::chrono::microseconds>(sortEnd - sortStart).count();
    std::cout << "top_k 100000 values (us): heap=" << heapTime << " sort=" << sortTime << '\n';
}

TEST(bst_height_comparison) {
    std::vector<std::uint64_t> ids(1000);
    std::iota(ids.begin(), ids.end(), std::uint64_t{1});
    MemoryIndex sequential;
    for (auto id : ids) REQUIRE(sequential.insert(MemoryRecord{id, "x"}));

    std::mt19937 rng(309);
    std::shuffle(ids.begin(), ids.end(), rng);
    MemoryIndex shuffled;
    for (auto id : ids) REQUIRE(shuffled.insert(MemoryRecord{id, "x"}));

    CHECK_EQ(sequential.height(), std::size_t{1000});
    CHECK(shuffled.height() < sequential.height());
    std::cout << "BST height 1000 IDs: sequential=" << sequential.height()
              << " shuffled=" << shuffled.height() << '\n';
}

TEST(index_search_benchmark) {
    using Clock = std::chrono::steady_clock;
    volatile std::size_t resultCount = 0;
    const std::string query = "alpha";
    const int repetitions = 200;

    for (int count : {100, 1000, 5000}) {
        SkillIndex index;
        std::vector<std::string> docs;
        docs.reserve(count);
        for (int i = 0; i < count; ++i) {
            std::string content = i % 4 == 0 ? "alpha beta" : "gamma delta";
            docs.push_back(content);
            index.add(static_cast<std::size_t>(i), content);
        }

        const std::size_t k = static_cast<std::size_t>(count);
        CHECK_EQ(index.search(query, k), linear_search(docs, query, k));

        auto indexedStart = Clock::now();
        for (int j = 0; j < repetitions; ++j) {
            auto matches = index.search(query, k);
            resultCount = resultCount + matches.size();
        }
        auto indexedEnd = Clock::now();

        auto linearStart = Clock::now();
        for (int j = 0; j < repetitions; ++j) {
            auto matches = linear_search(docs, query, k);
            resultCount = resultCount + matches.size();
        }
        auto linearEnd = Clock::now();

        auto indexedUs = std::chrono::duration_cast<std::chrono::microseconds>(indexedEnd - indexedStart).count();
        auto linearUs = std::chrono::duration_cast<std::chrono::microseconds>(linearEnd - linearStart).count();
        std::cout << "index " << count << " docs, average us: indexed="
                  << static_cast<double>(indexedUs) / repetitions << " linear="
                  << static_cast<double>(linearUs) / repetitions << '\n';
        CHECK_EQ(index.search(query, k).size(), static_cast<std::size_t>((count + 3) / 4));
    }
    CHECK(resultCount > 0);
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
