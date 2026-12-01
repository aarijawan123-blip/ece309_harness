// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/audit_log.h"
#include "tools/agent_tools.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <numeric>
#include <random>
#include <map>
#include <list>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================


TEST(heap_empty_throws) {
    MinHeap<int> h;
    CHECK(h.empty());
    CHECK_EQ(h.size(), std::size_t{0});
    CHECK_THROWS(h.top(), std::out_of_range);
    CHECK_THROWS(h.pop(), std::out_of_range);
}

TEST(heap_single_clear_and_reuse) {
    MinHeap<std::string> h;
    h.push("one");
    REQUIRE(h.size() == 1);
    CHECK_EQ(h.pop(), std::string("one"));
    CHECK(h.empty());
    h.push("b");
    h.push("a");
    h.clear();
    CHECK(h.empty());
    CHECK_THROWS(h.top(), std::out_of_range);
    h.push("again");
    REQUIRE(h.size() == 1);
    CHECK_EQ(h.top(), std::string("again"));
}

TEST(heap_interleaved_operations) {
    MinHeap<int> h;
    h.push(9); h.push(2); h.push(6); h.push(4);
    REQUIRE(h.size() == 4);
    CHECK_EQ(h.pop(), 2);
    h.push(1);
    CHECK_EQ(h.pop(), 1);
    CHECK_EQ(h.pop(), 4);
    h.push(3);
    CHECK_EQ(h.pop(), 3);
    CHECK_EQ(h.pop(), 6);
    CHECK_EQ(h.pop(), 9);
    CHECK(h.empty());
}

TEST(heap_greater_comparator) {
    MinHeap<int, std::greater<int>> h;
    for (int x : {1, 4, 2, 4, -3}) h.push(x);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{4, 4, 2, 1, -3}));
    CHECK_EQ(top_k(std::vector<int>{1, 4, 2, -3}, 2, std::greater<int>{}),
             (std::vector<int>{-3, 1}));
}

TEST(heap_top_k_edges) {
    const std::vector<int> values{5, 1, 9, 3, 7};
    CHECK(top_k(values, 0).empty());
    CHECK(top_k(std::vector<int>{}, 5).empty());
    CHECK_EQ(top_k(values, 1), (std::vector<int>{9}));
    CHECK_EQ(top_k(values, 2), (std::vector<int>{9, 7}));
    CHECK_EQ(top_k(values, 5), (std::vector<int>{9, 7, 5, 3, 1}));
    CHECK_EQ(top_k(values, 50), (std::vector<int>{9, 7, 5, 3, 1}));
    CHECK_EQ(top_k(std::vector<int>{2, 2, 2, -1}, 3), (std::vector<int>{2, 2, 2}));
    CHECK_EQ(values, (std::vector<int>{5, 1, 9, 3, 7}));
}

TEST(heap_custom_record_comparator) {
    struct Item { int score; int id; };
    int direction = 1;
    auto less = [direction](const Item& a, const Item& b) {
        if (a.score != b.score) return direction * a.score < direction * b.score;
        return a.id > b.id;
    };
    const std::vector<Item> values{{8, 2}, {3, 0}, {8, 1}, {9, 3}};
    MinHeap<Item, decltype(less)> h(less);
    for (auto item : values) h.push(item);
    REQUIRE(h.size() == 4);
    CHECK_EQ(h.pop().id, 0);
    const auto best = top_k(values, 3, less);
    REQUIRE(best.size() == 3);
    CHECK_EQ(best[0].id, 3);
    CHECK_EQ(best[1].id, 1);
    CHECK_EQ(best[2].id, 2);
}

TEST(heap_random_matches_sort) {
    std::mt19937 rng(309);
    std::uniform_int_distribution<int> value(-100, 100);
    for (std::size_t n : {0u, 1u, 2u, 3u, 16u, 101u, 1000u}) {
        std::vector<int> values(n);
        for (auto& x : values) x = value(rng);
        auto sorted = values;
        std::sort(sorted.begin(), sorted.end());
        MinHeap<int> h;
        for (int x : values) h.push(x);
        std::vector<int> popped;
        while (!h.empty()) popped.push_back(h.pop());
        CHECK_EQ(popped, sorted);
        std::reverse(sorted.begin(), sorted.end());
        for (std::size_t k : {std::size_t{0}, std::size_t{1}, std::size_t{10}, n, n + 1}) {
            auto expected = sorted;
            expected.resize(std::min(k, n));
            CHECK_EQ(top_k(values, k), expected);
        }
    }
}

TEST(heap_move_only_values) {
    auto less = [](const std::unique_ptr<int>& a, const std::unique_ptr<int>& b) {
        return *a < *b;
    };
    MinHeap<std::unique_ptr<int>, decltype(less)> h(less);
    h.push(std::make_unique<int>(8));
    h.push(std::make_unique<int>(2));
    REQUIRE(h.size() == 2);
    auto first = h.pop();
    CHECK_EQ(*first, 2);
    auto second = h.pop();
    CHECK_EQ(*second, 8);
}

TEST(heap_top_k_comparison_bound) {
    std::vector<int> values(100000);
    for (std::size_t i = 0; i < values.size(); ++i) values[i] = static_cast<int>(i);
    std::size_t comparisons = 0;
    auto less = [&comparisons](int a, int b) { ++comparisons; return a < b; };
    auto best = top_k(values, 1, less);
    CHECK_EQ(best, (std::vector<int>{99999}));
    CHECK(comparisons <= 2 * values.size());
}


TEST(lru_refresh_update_and_stats) {
    LruCache<int, std::string> c(3);
    CHECK(c.get(99) == nullptr);
    c.put(1, "one"); c.put(2, "two"); c.put(3, "three");
    REQUIRE(c.get(2) != nullptr);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{2, 3, 1}));
    CHECK(c.contains(1));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{2, 3, 1}));
    c.put(1, "updated");
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{1, 2, 3}));
    CHECK_EQ(c.stats().hits, std::size_t{1});
    CHECK_EQ(c.stats().misses, std::size_t{1});
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    REQUIRE(c.get(1) != nullptr);
    CHECK_EQ(*c.get(1), std::string("updated"));
    c.put(4, "four");
    CHECK(!c.contains(3));
    CHECK_EQ(c.size(), std::size_t{3});
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

TEST(lru_zero_and_one_capacity) {
    LruCache<int, int> zero(0);
    zero.put(1, 2);
    CHECK_EQ(zero.size(), std::size_t{0});
    CHECK(zero.get(1) == nullptr);
    CHECK(!zero.erase(1));
    CHECK_EQ(zero.stats().misses, std::size_t{1});
    CHECK_EQ(zero.stats().evictions, std::size_t{0});
    LruCache<int, int> one(1);
    one.put(1, 10); one.put(1, 11);
    CHECK_EQ(one.stats().evictions, std::size_t{0});
    one.put(2, 20);
    CHECK_EQ(one.keys_mru_to_lru(), (std::vector<int>{2}));
    CHECK(!one.contains(1));
    REQUIRE(one.get(2) != nullptr);
    CHECK_EQ(*one.get(2), 20);
    CHECK_EQ(one.stats().evictions, std::size_t{1});
    CHECK(one.erase(2));
    one.put(3, 30);
    CHECK_EQ(one.keys_mru_to_lru(), (std::vector<int>{3}));
}

TEST(lru_erase_head_middle_tail_and_clear) {
    LruCache<int, int> c(4);
    for (int i = 1; i <= 4; ++i) c.put(i, i);
    REQUIRE(c.erase(4));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{3, 2, 1}));
    REQUIRE(c.erase(2));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{3, 1}));
    REQUIRE(c.erase(1));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{3}));
    CHECK(!c.erase(99));
    REQUIRE(c.get(3) != nullptr);
    c.clear(); c.clear();
    CHECK_EQ(c.size(), std::size_t{0});
    CHECK(c.keys_mru_to_lru().empty());
    CHECK_EQ(c.stats().hits, std::size_t{1});
    CHECK_EQ(c.stats().evictions, std::size_t{0});
    c.put(8, 8);
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>{8}));
}

TEST(lru_random_reference_model) {
    LruCache<int, int> c(8);
    std::map<int, int> values;
    std::list<int> order;
    std::mt19937 rng(309);
    std::size_t hits = 0, misses = 0, evictions = 0;
    for (int i = 0; i < 20000; ++i) {
        int key = static_cast<int>(rng() % 20);
        int op = static_cast<int>(rng() % 5);
        auto found = values.find(key);
        if (op == 0) {
            const int* got = c.get(key);
            if (found == values.end()) { ++misses; CHECK(got == nullptr); }
            else {
                ++hits; REQUIRE(got != nullptr); CHECK_EQ(*got, found->second);
                order.remove(key); order.push_front(key);
            }
        } else if (op == 1) {
            c.put(key, i);
            if (found == values.end() && values.size() == 8) {
                values.erase(order.back()); order.pop_back(); ++evictions;
            }
            values[key] = i; order.remove(key); order.push_front(key);
        } else if (op == 2) {
            CHECK_EQ(c.erase(key), values.erase(key) != 0);
            order.remove(key);
        } else if (op == 3) {
            CHECK_EQ(c.contains(key), found != values.end());
        } else if (i % 97 == 0) {
            c.clear(); values.clear(); order.clear();
        }
        CHECK_EQ(c.size(), values.size());
        CHECK_EQ(c.keys_mru_to_lru(), (std::vector<int>(order.begin(), order.end())));
        CHECK_EQ(c.stats().hits, hits);
        CHECK_EQ(c.stats().misses, misses);
        CHECK_EQ(c.stats().evictions, evictions);
    }
}

TEST(lru_owns_move_only_values) {
    LruCache<int, std::unique_ptr<int>> c(2);
    c.put(1, std::make_unique<int>(10));
    c.put(2, std::make_unique<int>(20));
    REQUIRE(c.get(1) != nullptr);
    CHECK_EQ(**c.get(1), 10);
    c.put(3, std::make_unique<int>(30));
    CHECK(!c.contains(2));
    c.put(1, std::make_unique<int>(11));
    REQUIRE(c.get(1) != nullptr);
    CHECK_EQ(**c.get(1), 11);
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }

TEST(bst_empty_duplicate_and_shape) {
    MemoryIndex t;
    CHECK_EQ(t.size(), std::size_t{0});
    CHECK_EQ(t.height(), std::size_t{0});
    CHECK(t.find(0) == nullptr);
    CHECK(!t.remove(0));
    int visited = 0;
    t.for_each_in_order([&](const MemoryRecord&) { ++visited; });
    CHECK_EQ(visited, 0);
    //       50
    //    30    70
    //   20 40 60 80
    for (std::uint64_t id : {50, 30, 70, 20, 40, 60, 80})
        REQUIRE(t.insert({id, std::to_string(id)}));
    CHECK(!t.insert({50, "replacement"}));
    REQUIRE(t.find(50) != nullptr);
    CHECK_EQ(t.find(50)->text, std::string("50"));
    CHECK_EQ(t.size(), std::size_t{7});
    CHECK_EQ(t.height(), std::size_t{3});
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{20, 30, 40, 50, 60, 70, 80}));
    t.clear();
    t.clear();
    CHECK_EQ(t.height(), std::size_t{0});
    CHECK_EQ(t.size(), std::size_t{0});
    REQUIRE(t.insert({0, "reuse"}));
}

TEST(bst_remove_root_and_successor_child) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 80, 60, 65, 90})
        REQUIRE(t.insert({id, std::to_string(id)}));
    REQUIRE(t.remove(50)); // successor 60 has right child 65
    REQUIRE(t.find(65) != nullptr);
    CHECK_EQ(t.find(65)->text, std::string("65"));
    REQUIRE(t.remove(60)); // root with two children again
    REQUIRE(t.remove(65)); // immediate right-child successor
    REQUIRE(t.remove(80));
    REQUIRE(t.remove(90)); // root with only a left child
    REQUIRE(t.remove(30)); // only root
    CHECK_EQ(t.size(), std::size_t{0});
    CHECK_EQ(t.height(), std::size_t{0});
    CHECK(!t.remove(30));
    REQUIRE(t.insert({1, "one"}));
    REQUIRE(t.insert({2, "two"}));
    REQUIRE(t.insert({3, "three"}));
    REQUIRE(t.remove(2)); // non-root with only a right child
    REQUIRE(t.remove(1)); // root with only a right child
    REQUIRE(t.remove(3));
}

TEST(bst_remove_leaf_and_left_child) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 20, 40})
        REQUIRE(t.insert({id, "text"}));
    REQUIRE(t.remove(40)); // leaf
    REQUIRE(t.remove(30)); // non-root with only a left child
    REQUIRE(t.find(20) != nullptr);
    CHECK_EQ(t.size(), std::size_t{2});
    CHECK_EQ(t.height(), std::size_t{2});
    CHECK(t.find(30) == nullptr);
}

TEST(bst_random_reference_model) {
    MemoryIndex t;
    std::map<std::uint64_t, std::string> reference;
    std::mt19937 rng(309);
    for (int step = 0; step < 6000; ++step) {
        std::uint64_t id = rng() % 300;
        std::string value = std::to_string(step);
        switch (rng() % 3) {
        case 0:
            CHECK_EQ(t.insert({id, value}), reference.emplace(id, value).second);
            break;
        case 1:
            CHECK_EQ(t.remove(id), reference.erase(id) != 0);
            break;
        default: {
            const auto* got = t.find(id);
            auto expected = reference.find(id);
            REQUIRE((got != nullptr) == (expected != reference.end()));
            if (got) CHECK_EQ(got->text, expected->second);
            break;
        }
        }
        REQUIRE(t.size() == reference.size());
        if (step % 20 == 0) {
            std::vector<std::uint64_t> actual, expected;
            t.for_each_in_order([&](const MemoryRecord& r) {
                actual.push_back(r.id);
                CHECK_EQ(r.text, reference.at(r.id));
            });
            for (const auto& entry : reference) expected.push_back(entry.first);
            CHECK_EQ(actual, expected);
        }
    }
}

TEST(bst_sequential_5000) {
    MemoryIndex t;
    for (std::uint64_t id = 1; id <= 5000; ++id)
        REQUIRE(t.insert({id, "record"}));
    CHECK_EQ(t.height(), std::size_t{5000});
    REQUIRE(t.find(5000) != nullptr);
    std::uint64_t previous = 0;
    t.for_each_in_order([&](const MemoryRecord& r) {
        CHECK_EQ(r.id, previous + 1);
        previous = r.id;
    });
    CHECK_EQ(previous, std::uint64_t{5000});
    REQUIRE(t.remove(2500));
    CHECK_EQ(t.height(), std::size_t{4999});
    // Destructor frees the remaining long chain under ASan.
}

TEST(bst_memory_store_round_trip) {
    MemoryStore store;
    CHECK_EQ(store.remember("demo laptop"), std::uint64_t{1});
    CHECK_EQ(store.remember("demo Friday"), std::uint64_t{2});
    auto results = store.recall("demo", 2);
    REQUIRE(results.size() == 2);
    CHECK_EQ(results[0].id, std::uint64_t{2});
    CHECK_EQ(results[1].id, std::uint64_t{1});
    REQUIRE(store.forget(1));
    TempDir temp;
    std::string error;
    REQUIRE(store.save(temp.path() / "memories.txt", &error));
    MemoryStore restored;
    REQUIRE(restored.load(temp.path() / "memories.txt", &error));
    auto records = restored.list();
    REQUIRE(records.size() == 1);
    CHECK_EQ(records[0].text, std::string("demo Friday"));
    CHECK_EQ(restored.remember("next"), std::uint64_t{3});
}

TEST(ctx_edges_and_protected) {
    auto empty = select_context({}, 0, 100);
    CHECK(empty.keep.empty());
    CHECK_EQ(empty.total_tokens, std::size_t{0});
    CHECK(!empty.over_budget);
    std::vector<ContextItem> items{{Role::System, 5, false},
        {Role::Tool, 7, true}, {Role::User, 3, false},
        {Role::Assistant, 4, false}};
    auto fit = select_context(items, 19, 0);
    CHECK_EQ(fit.keep, (std::vector<std::size_t>{0, 1, 2, 3}));
    CHECK(!fit.over_budget);
    auto protected_only = select_context(items, 1, 1);
    CHECK_EQ(protected_only.keep, (std::vector<std::size_t>{0, 1, 3}));
    CHECK_EQ(protected_only.total_tokens, std::size_t{16});
    CHECK(protected_only.over_budget);
    auto all_recent = select_context(items, 0, 100);
    CHECK_EQ(all_recent.keep, fit.keep);
    CHECK(all_recent.over_budget);
    auto zero = select_context({{Role::Tool, 0, false},
                               {Role::User, 3, false}}, 0, 0);
    CHECK(zero.keep.empty());
    CHECK_EQ(zero.total_tokens, std::size_t{0});
    CHECK(!zero.over_budget);
}

TEST(ctx_random_matches_sorted_reference) {
    std::mt19937 rng(506);
    for (int trial = 0; trial < 500; ++trial) {
        std::vector<ContextItem> items;
        std::size_t n = rng() % 40, total = 0;
        std::size_t recent = rng() % 45, budget = rng() % 300;
        const Role roles[]{Role::System, Role::User, Role::Assistant, Role::Tool};
        for (std::size_t i = 0; i < n; ++i) {
            items.push_back({roles[rng() % 4], rng() % 30, rng() % 5 == 0});
            total += items.back().tokens;
        }
        std::vector<std::pair<int, std::size_t>> candidates;
        std::vector<bool> keep(n, true);
        for (std::size_t i = 0; i < n; ++i) {
            if (items[i].role != Role::System && !items[i].pinned &&
                n - i > recent)
                candidates.push_back({drop_rank(items[i].role), i});
        }
        std::sort(candidates.begin(), candidates.end());
        for (const auto& entry : candidates) {
            if (total <= budget) break;
            keep[entry.second] = false;
            total -= items[entry.second].tokens;
        }
        std::vector<std::size_t> expected;
        for (std::size_t i = 0; i < n; ++i)
            if (keep[i]) expected.push_back(i);
        auto actual = select_context(items, budget, recent);
        CHECK_EQ(actual.keep, expected);
        CHECK_EQ(actual.total_tokens, total);
        CHECK_EQ(actual.over_budget, total > budget);
    }
}

TEST(pol_allowlist_patterns_and_confirmation) {
    using Kind = Decision::Kind;
    AllowlistPolicy allow({"git", "echo"});
    CHECK(allow.evaluate({"git", {}, ""}).kind == Kind::Allow);
    for (const std::string program : {"Git", "/bin/git", "git status", ""}) {
        auto d = allow.evaluate({program, {}, ""});
        CHECK(d.kind == Kind::Deny);
        CHECK_EQ(d.policy, std::string("allowlist"));
        CHECK(!d.reason.empty());
    }
    AllowlistPolicy none({});
    CHECK(none.evaluate({"echo", {}, ""}).kind == Kind::Deny);
    ArgumentPatternPolicy patterns({"", ";", "rm -rf"});
    CHECK(patterns.evaluate({"echo", {"hello"}, ""}).kind == Kind::Allow);
    CHECK(patterns.evaluate({"rm", {"-rf", "/"}, ""}).kind == Kind::Deny);
    CHECK(patterns.evaluate({"echo", {"hello;world"}, ""}).kind == Kind::Deny);
    CHECK(patterns.evaluate({";echo", {}, ""}).kind == Kind::Deny);
    ArgumentPatternPolicy empty({""});
    CHECK(empty.evaluate({"echo", {}, ""}).kind == Kind::Allow);
    ConfirmPolicy confirm({"git"});
    auto ask = confirm.evaluate({"git", {"status"}, ""});
    CHECK(ask.kind == Kind::Ask);
    CHECK_EQ(ask.policy, std::string("confirm"));
    CHECK(!ask.reason.empty());
    CHECK(confirm.evaluate({"echo", {}, ""}).kind == Kind::Allow);
    CHECK(confirm.evaluate({"Git", {}, ""}).kind == Kind::Allow);
}

TEST(pol_rate_limit_denials_expiry_and_memory) {
    using Kind = Decision::Kind;
    ManualClock clock(100);
    CommandRequest req{"echo", {}, ""};
    RateLimitPolicy zero(0, 10, clock);
    CHECK(zero.evaluate(req).kind == Kind::Deny);
    CHECK_EQ(zero.tracked(), std::size_t{0});
    RateLimitPolicy rate(2, 10, clock);
    REQUIRE(rate.evaluate(req).kind == Kind::Allow);
    clock.advance(5);
    REQUIRE(rate.evaluate(req).kind == Kind::Allow);
    for (int i = 0; i < 1000; ++i)
        CHECK(rate.evaluate(req).kind == Kind::Deny);
    CHECK_EQ(rate.tracked(), std::size_t{2});
    clock.advance(5);
    CHECK(rate.evaluate(req).kind == Kind::Allow);
    CHECK_EQ(rate.tracked(), std::size_t{2});
    CHECK(rate.evaluate(req).kind == Kind::Deny);
    clock.advance(10);
    for (int i = 0; i < 1000; ++i) {
        CHECK(rate.evaluate(req).kind == Kind::Allow);
        CHECK(rate.tracked() <= 2);
        clock.advance(10);
    }
}

TEST(pol_chain_empty_null_and_all_combinations) {
    using Kind = Decision::Kind;
    CommandRequest req{"echo", {}, ""};
    PolicyChain empty;
    CHECK(!empty.add(nullptr));
    CHECK_EQ(empty.size(), std::size_t{0});
    auto denied = empty.evaluate(req);
    CHECK(denied.kind == Kind::Deny);
    CHECK_EQ(denied.policy, std::string("chain"));
    CHECK(!denied.reason.empty());
    for (int a = 0; a < 3; ++a)
    for (int b = 0; b < 3; ++b)
    for (int c = 0; c < 3; ++c) {
        const Kind kinds[]{static_cast<Kind>(a), static_cast<Kind>(b), static_cast<Kind>(c)};
        PolicyChain chain;
        std::vector<FixedPolicy*> children;
        int first_deny = -1, first_ask = -1;
        for (int i = 0; i < 3; ++i) {
            auto child = std::make_unique<FixedPolicy>(kinds[i], std::to_string(i));
            children.push_back(child.get());
            REQUIRE(chain.add(std::move(child)));
            if (kinds[i] == Kind::Deny && first_deny < 0) first_deny = i;
            if (kinds[i] == Kind::Ask && first_ask < 0) first_ask = i;
        }
        CHECK_EQ(chain.size(), std::size_t{3});
        auto d = chain.evaluate(req);
        int chosen = first_deny >= 0 ? first_deny : first_ask;
        Kind expected = first_deny >= 0 ? Kind::Deny :
                        first_ask >= 0 ? Kind::Ask : Kind::Allow;
        CHECK(d.kind == expected);
        CHECK_EQ(d.policy, chosen < 0 ? std::string("chain") : std::to_string(chosen));
        if (chosen >= 0)
            CHECK_EQ(d.reason, std::string("fixed ") + to_string(expected));
        else CHECK(!d.reason.empty());
        for (int i = 0; i < 3; ++i)
            CHECK_EQ(children[i]->calls, first_deny < 0 || i <= first_deny ? 1 : 0);
    }
}

TEST(pol_nested_chain_preserves_leaf_and_short_circuits) {
    using Kind = Decision::Kind;
    PolicyChain outer;
    auto inner = std::make_unique<PolicyChain>();
    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Kind::Ask, "inner-ask")));
    REQUIRE(outer.add(std::move(inner)));
    REQUIRE(outer.add(std::make_unique<FixedPolicy>(Kind::Ask, "outer-ask")));
    auto d = outer.evaluate({"git", {}, ""});
    CHECK(d.kind == Kind::Ask);
    CHECK_EQ(d.policy, std::string("inner-ask"));

    auto nested_deny = std::make_unique<PolicyChain>();
    REQUIRE(nested_deny->add(std::make_unique<FixedPolicy>(Kind::Deny, "leaf")));
    REQUIRE(outer.add(std::move(nested_deny)));
    auto last = std::make_unique<FixedPolicy>(Kind::Allow);
    auto* last_ptr = last.get();
    REQUIRE(outer.add(std::move(last)));
    d = outer.evaluate({"git", {}, ""});
    CHECK(d.kind == Kind::Deny);
    CHECK_EQ(d.policy, std::string("leaf"));
    CHECK_EQ(d.reason, std::string("fixed deny"));
    CHECK_EQ(last_ptr->calls, 0);
}

TEST(pol_chain_rate_counts_only_requests_that_reach_it) {
    using Kind = Decision::Kind;
    ManualClock clock;
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<AllowlistPolicy>(std::vector<std::string>{"git"})));
    REQUIRE(chain.add(std::make_unique<ConfirmPolicy>(std::vector<std::string>{"git"})));
    auto rate = std::make_unique<RateLimitPolicy>(1, 60, clock);
    auto* rate_ptr = rate.get();
    REQUIRE(chain.add(std::move(rate)));
    CHECK(chain.evaluate({"rm", {}, ""}).kind == Kind::Deny);
    CHECK_EQ(rate_ptr->tracked(), std::size_t{0});
    CHECK(chain.evaluate({"git", {}, ""}).kind == Kind::Ask);
    CHECK_EQ(rate_ptr->tracked(), std::size_t{1});
    CHECK(chain.evaluate({"git", {}, ""}).kind == Kind::Deny);
}

TEST(ctx_harness_trims_model_view_preserves_conversation) {
    class CheckingModel : public ModelClient {
    public:
        void generate(const Conversation& conv, TokenSink& sink) override {
            REQUIRE(conv.size() == 2);
            CHECK(conv.at(0).role() == Role::System);
            CHECK(conv.at(1).role() == Role::User);
            sink.on_chunk("reply");
            sink.on_complete();
        }
    };
    HarnessConfig cfg;
    cfg.system_message = "system";
    cfg.context_budget = 1;
    cfg.keep_recent = 1;
    Harness harness(std::make_unique<CheckingModel>(), cfg);
    LinesInput input({"first question", "second question"});
    StringOutput output;
    auto stop = harness.run(input, output);
    CHECK(stop.kind == StopReason::Kind::UserExit);
    CHECK_EQ(harness.conversation().size(), std::size_t{5});
    CHECK_EQ(harness.conversation().at(1).content(), std::string("first question"));
    CHECK(output.data.find("over budget") != std::string::npos);
}

TEST(pol_run_command_confirmation_and_audit) {
    TempDir temp;
    ToolContext ctx{Workspace(temp.path())};
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<AllowlistPolicy>(
        std::vector<std::string>{"git", "echo"})));
    REQUIRE(chain.add(std::make_unique<ConfirmPolicy>(
        std::vector<std::string>{"git"})));
    ScriptedConfirmer confirmer({true, false});
    AuditLog audit(temp.path() / "audit.jsonl");
    ctx.policy = &chain;
    ctx.confirmer = &confirmer;
    ctx.audit = &audit;
    RunCommandTool tool;
    auto git = parse_ok(R"({"program":"git","args":["status"]})");
    auto allowed = tool.invoke(git, ctx);
    CHECK(allowed.ok);
    CHECK(allowed.content.find("[simulated]") != std::string::npos);
    CHECK(!tool.invoke(git, ctx).ok);
    CHECK(!tool.invoke(parse_ok(R"({"program":"rm"})"), ctx).ok);
    CHECK(tool.invoke(parse_ok(R"({"program":"echo","args":["hi"]})"), ctx).ok);
    CHECK_EQ(confirmer.asked.size(), std::size_t{2});
    auto entries = AuditLog::read_file(temp.path() / "audit.jsonl");
    REQUIRE(entries.size() == 4);
    CHECK_EQ(entries[0].decision, std::string("allow"));
    CHECK_EQ(entries[1].decision, std::string("deny"));
    CHECK_EQ(entries[2].policy, std::string("allowlist"));
    CHECK_EQ(entries[3].command, std::string("echo hi"));
    ctx.confirmer = nullptr;
    CHECK(!tool.invoke(git, ctx).ok);
}

TEST(graph_nodes_edges_and_diamond) {
    DepGraph g;
    CHECK(!g.add_edge("absent", "a"));
    for (const std::string name : {"a", "b", "c", "d"}) REQUIRE(g.add_node(name));
    CHECK(!g.add_node("a"));
    CHECK_EQ(g.node_count(), std::size_t{4});
    CHECK(g.has_node("a"));
    CHECK(!g.has_node("missing"));
    CHECK(g.requirements("missing").empty());
    REQUIRE(g.add_edge("a", "b"));
    REQUIRE(g.add_edge("a", "c"));
    REQUIRE(g.add_edge("b", "d"));
    REQUIRE(g.add_edge("c", "d"));
    CHECK(!g.add_edge("a", "b"));
    CHECK_EQ(g.requirements("a"), (std::vector<std::string>{"b", "c"}));
    std::vector<std::string> order{"old"};
    std::string error = "unchanged";
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));
    CHECK_EQ(error, std::string("unchanged"));
    REQUIRE(g.order_from("d", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d"}));
}

TEST(graph_exact_errors_and_finished_path) {
    DepGraph g;
    std::vector<std::string> order;
    std::string error;
    CHECK(!g.order_from("unknown", &order, &error));
    CHECK_EQ(error, std::string("unknown: unknown"));
    for (const std::string name : {"a", "b", "c"}) REQUIRE(g.add_node(name));
    REQUIRE(g.add_edge("a", "b"));
    REQUIRE(g.add_edge("a", "c"));
    REQUIRE(g.add_edge("c", "a"));
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
    REQUIRE(g.add_edge("b", "gone"));
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("missing: gone (required by b)"));
    CHECK(!g.has_node("gone"));
    REQUIRE(g.add_node("gone"));
    REQUIRE(g.add_edge("gone", "b"));
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: b -> gone -> b"));
    DepGraph self;
    REQUIRE(self.add_node("x"));
    REQUIRE(self.add_edge("x", "x"));
    CHECK(!self.order_from("x", &order, &error));
    CHECK_EQ(error, std::string("cycle: x -> x"));
    DepGraph triangle;
    for (const std::string name : {"a", "b", "c"}) REQUIRE(triangle.add_node(name));
    REQUIRE(triangle.add_edge("a", "b"));
    REQUIRE(triangle.add_edge("b", "c"));
    REQUIRE(triangle.add_edge("c", "a"));
    CHECK(!triangle.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));
}

TEST(graph_dependents_distance_cycles_and_missing) {
    DepGraph g;
    for (const std::string name : {"root", "z", "b", "a", "other"})
        REQUIRE(g.add_node(name));
    REQUIRE(g.add_edge("z", "root"));
    REQUIRE(g.add_edge("b", "root"));
    REQUIRE(g.add_edge("a", "z"));
    REQUIRE(g.add_edge("a", "b"));
    REQUIRE(g.add_edge("root", "a"));
    CHECK_EQ(g.dependents("root"), (std::vector<std::string>{"b", "z", "a"}));
    REQUIRE(g.add_edge("root", "missing"));
    CHECK_EQ(g.dependents("missing"),
             (std::vector<std::string>{"root", "b", "z", "a"}));
    CHECK(g.dependents("other").empty());
    CHECK(g.dependents("unknown").empty());
}

TEST(graph_chain_5000) {
    DepGraph g;
    for (int i = 0; i < 5000; ++i) REQUIRE(g.add_node(std::to_string(i)));
    for (int i = 0; i < 4999; ++i)
        REQUIRE(g.add_edge(std::to_string(i), std::to_string(i + 1)));
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("0", &order, &error));
    REQUIRE(order.size() == 5000);
    for (int i = 0; i < 5000; ++i)
        CHECK_EQ(order[i], std::to_string(4999 - i));
    auto dependents = g.dependents("4999");
    REQUIRE(dependents.size() == 4999);
    for (int i = 0; i < 4999; ++i)
        CHECK_EQ(dependents[i], std::to_string(4998 - i));
}

TEST(graph_random_dags_dependencies_first) {
    std::mt19937 rng(708);
    for (int trial = 0; trial < 50; ++trial) {
        DepGraph g;
        constexpr int n = 30;
        for (int i = 0; i < n; ++i) REQUIRE(g.add_node(std::to_string(i)));
        std::vector<std::vector<int>> edges(n);
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                if (rng() % 5 == 0) {
                    REQUIRE(g.add_edge(std::to_string(i), std::to_string(j)));
                    edges[i].push_back(j);
                }
        std::vector<bool> reachable(n, false);
        reachable[0] = true;
        for (int i = 0; i < n; ++i)
            if (reachable[i])
                for (int j : edges[i]) reachable[j] = true;
        std::vector<std::string> order;
        std::string error;
        REQUIRE(g.order_from("0", &order, &error));
        std::vector<int> position(n, -1);
        for (std::size_t i = 0; i < order.size(); ++i) {
            int node = std::stoi(order[i]);
            REQUIRE(position[node] == -1);
            position[node] = static_cast<int>(i);
        }
        for (int i = 0; i < n; ++i) {
            CHECK_EQ(position[i] >= 0, reachable[i]);
            if (reachable[i])
                for (int j : edges[i]) CHECK(position[j] < position[i]);
        }
    }
}

TEST(index_unique_words_empty_and_sparse_ids) {
    SkillIndex ix;
    CHECK_EQ(ix.word_count(), std::size_t{0});
    CHECK(ix.postings("absent") == nullptr);
    CHECK(ix.search("anything", 10).empty());
    ix.add(4, "CSV csv, TABLE table!");
    ix.add(99, "table report");
    ix.add(1000, "");
    CHECK_EQ(ix.word_count(), std::size_t{3});
    REQUIRE(ix.postings("csv") != nullptr);
    CHECK_EQ(*ix.postings("csv"), (std::vector<std::size_t>{4}));
    REQUIRE(ix.postings("table") != nullptr);
    CHECK_EQ(*ix.postings("table"), (std::vector<std::size_t>{4, 99}));
    CHECK(ix.postings("unknown") == nullptr);
    CHECK_EQ(ix.word_count(), std::size_t{3});
    CHECK_EQ(ix.search("TABLE table", 10), (std::vector<std::size_t>{4, 99}));
    CHECK_EQ(ix.search("report TABLE", 1), (std::vector<std::size_t>{99}));
    CHECK(ix.search("table", 0).empty());
    CHECK(ix.search("", 5).empty());
    CHECK(ix.search("!!!", 5).empty());
    CHECK(ix.search("unknown", 5).empty());
}

TEST(index_random_matches_linear_3000_documents) {
    std::mt19937 rng(809);
    const std::vector<std::string> words{
        "csv", "table", "report", "code", "format", "memory", "graph", "text",
        "read", "write", "search", "number", "sort", "parse", "test", "file"};
    SkillIndex ix;
    std::vector<std::string> docs;
    for (std::size_t id = 0; id < 3000; ++id) {
        std::string text;
        for (unsigned int i = 0, count = rng() % 20; i < count; ++i)
            text += words[rng() % words.size()] + " ";
        docs.push_back(text);
        ix.add(id, text);
    }
    for (int trial = 0; trial < 50; ++trial) {
        std::string query = words[rng() % words.size()] + " " +
                            words[rng() % words.size()] + " unknown";
        std::size_t k = trial == 0 ? 4000 : rng() % 20;
        CHECK_EQ(ix.search(query, k), linear_search(docs, query, k));
    }
}

TEST(index_catalog_search_load_and_cache) {
    TempDir temp;
    write_skill(temp.path(), "base", "read csv", {}, "Original base body");
    write_skill(temp.path(), "report", "csv report", {"base"}, "Report body");
    SkillCatalog catalog(2);
    auto scan = catalog.scan(temp.path());
    CHECK_EQ(scan.loaded, std::size_t{2});
    CHECK(scan.errors.empty());
    CHECK_EQ(catalog.body_reads(), std::size_t{0});
    auto found = catalog.search("csv report", 2);
    REQUIRE(found.size() == 2);
    CHECK_EQ(found[0]->name, std::string("report"));
    CHECK_EQ(found[1]->name, std::string("base"));
    CHECK_EQ(catalog.dependents("base"), (std::vector<std::string>{"report"}));

    // The body is read on first load, not during scan.
    write_skill(temp.path(), "base", "read csv", {}, "Changed base body");
    std::string text, error;
    REQUIRE(catalog.load("report", &text, &error));
    CHECK(text.find("dependencies first): base, report") != std::string::npos);
    CHECK(text.find("Changed base body") != std::string::npos);
    CHECK_EQ(catalog.body_reads(), std::size_t{2});
    write_skill(temp.path(), "base", "read csv", {}, "Newer body");
    REQUIRE(catalog.load("report", &text, &error));
    CHECK(text.find("Changed base body") != std::string::npos);
    CHECK_EQ(catalog.body_reads(), std::size_t{2});
    CHECK_EQ(catalog.cache_stats().hits, std::size_t{2});

    SkillCatalog small(1);
    small.scan(temp.path());
    REQUIRE(small.load("base", &text, &error));
    REQUIRE(small.load("report", &text, &error));
    REQUIRE(small.load("base", &text, &error));
    CHECK_EQ(small.body_reads(), std::size_t{3});
    CHECK_EQ(small.cache_stats().evictions, std::size_t{2});
}

TEST(heap_measure_top_k_vs_sort) {
    using Clock = std::chrono::steady_clock;
    std::mt19937 rng(309);
    std::vector<unsigned int> values(100000);
    for (auto& value : values) value = rng();
    double heap_ms = 0, sort_ms = 0;
    constexpr int repeats = 5;
    for (int run = 0; run < repeats; ++run) {
        auto sorted = values; // Copy and correctness checks are outside timing.
        auto start = Clock::now();
        auto best = top_k(values, 10);
        auto middle = Clock::now();
        std::sort(sorted.begin(), sorted.end(), std::greater<unsigned int>());
        auto end = Clock::now();
        heap_ms += std::chrono::duration<double, std::milli>(middle - start).count();
        sort_ms += std::chrono::duration<double, std::milli>(end - middle).count();
        sorted.resize(10);
        CHECK_EQ(best, sorted);
    }
    std::cout << "heap benchmark: n=100000 k=10 repeats=" << repeats
              << " top_k_ms=" << heap_ms / repeats
              << " sort_ms=" << sort_ms / repeats << '\n';
}

TEST(bst_measure_ordered_and_shuffled_heights) {
    std::vector<std::uint64_t> ids(1000);
    std::iota(ids.begin(), ids.end(), std::uint64_t{1});
    MemoryIndex ordered, shuffled;
    for (auto id : ids) REQUIRE(ordered.insert({id, "record"}));
    std::mt19937 rng(309);
    std::shuffle(ids.begin(), ids.end(), rng);
    for (auto id : ids) REQUIRE(shuffled.insert({id, "record"}));
    CHECK_EQ(ordered.height(), std::size_t{1000});
    CHECK_EQ(shuffled.size(), ordered.size());
    for (auto id : ids) {
        REQUIRE(ordered.find(id) != nullptr);
        REQUIRE(shuffled.find(id) != nullptr);
    }
    std::cout << "bst heights: n=1000 ordered=" << ordered.height()
              << " shuffled=" << shuffled.height() << '\n';
}

TEST(index_measure_search_vs_linear) {
    using Clock = std::chrono::steady_clock;
    for (std::size_t count : {100, 1000, 5000}) {
        SkillIndex index;
        std::vector<std::string> docs;
        std::mt19937 rng(309);
        for (std::size_t id = 0; id < count; ++id) {
            std::string text = "skill" + std::to_string(id);
            for (int word = 0; word < 30; ++word)
                text += " term" + std::to_string(rng() % 200);
            docs.push_back(text);
            index.add(id, text);
        }
        std::vector<std::string> queries;
        for (int q = 0; q < 20; ++q)
            queries.push_back("term" + std::to_string(q) +
                              " term" + std::to_string(q + 50));
        // Warm up both paths before timing the same query set.
        CHECK_EQ(index.search(queries[0], 10), linear_search(docs, queries[0], 10));
        double index_ms = 0, linear_ms = 0;
        for (const auto& query : queries) {
            auto start = Clock::now();
            auto indexed = index.search(query, 10);
            auto middle = Clock::now();
            auto scanned = linear_search(docs, query, 10);
            auto end = Clock::now();
            index_ms += std::chrono::duration<double, std::milli>(middle - start).count();
            linear_ms += std::chrono::duration<double, std::milli>(end - middle).count();
            CHECK_EQ(indexed, scanned);
        }
        std::cout << "index benchmark: documents=" << count << " queries=20 k=10"
                  << " index_ms_per_query=" << index_ms / queries.size()
                  << " linear_ms_per_query=" << linear_ms / queries.size() << '\n';
    }
}
