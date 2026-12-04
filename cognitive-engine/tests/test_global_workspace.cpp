#include <chrono>
#include <limits>
#include <thread>
#include <vector>

#include "acr/global_workspace.hpp"
#include "test_support.hpp"

using namespace std::chrono;
using acr::AuditLog;
using acr::CognitiveItem;
using acr::GlobalWorkspace;
using acr::SubmitResult;

static CognitiveItem make(uint64_t id, double priority, milliseconds age = milliseconds(0)) {
    CognitiveItem i;
    i.id = id;
    i.priority_score = priority;
    i.timestamp = steady_clock::now() - age;
    return i;
}

static GlobalWorkspace::Config cfg(size_t capacity, milliseconds max_age = milliseconds(30000)) {
    GlobalWorkspace::Config c;
    c.max_capacity = capacity;
    c.max_item_age = max_age;
    return c;
}

ACR_TEST(default_constructed_workspace_compiles_and_works) {
    GlobalWorkspace ws;  // regression: nested Config used to break default arguments
    ACR_CHECK_EQ(ws.pending_count(), 0u);
    ACR_CHECK(!ws.select_top().has_value());
}

ACR_TEST(highest_priority_is_selected_first) {
    GlobalWorkspace ws;
    ws.submit(make(1, 0.2));
    ws.submit(make(2, 0.9));
    ws.submit(make(3, 0.5));
    ACR_CHECK_EQ(ws.select_top()->id, 2u);
    ACR_CHECK_EQ(ws.select_top()->id, 3u);
    ACR_CHECK_EQ(ws.select_top()->id, 1u);
    ACR_CHECK(!ws.select_top().has_value());
}

ACR_TEST(equal_priorities_are_served_in_submission_order) {
    GlobalWorkspace ws;
    for (uint64_t id = 1; id <= 5; ++id) ws.submit(make(id, 0.5));
    for (uint64_t id = 1; id <= 5; ++id) ACR_CHECK_EQ(ws.select_top()->id, id);
}

ACR_TEST(expired_items_are_evicted_even_when_not_on_top) {
    AuditLog audit;
    GlobalWorkspace ws(cfg(10, milliseconds(1000)), &audit);
    ws.submit(make(1, 0.95, milliseconds(0)));      // fresh, highest priority
    ws.submit(make(2, 0.30, milliseconds(60000)));  // stale, low priority
    ws.submit(make(3, 0.20, milliseconds(90000)));  // stale, lowest priority
    auto top = ws.select_top();
    ACR_CHECK_EQ(top->id, 1u);
    ACR_CHECK_EQ(ws.pending_count(), 0u);  // stale items 2 and 3 are gone
    size_t ttl_evictions = 0;
    for (auto& r : audit.get_recent(100))
        if (r.action == "Evict" && r.details.find("reason=ttl") != std::string::npos) ++ttl_evictions;
    ACR_CHECK_EQ(ttl_evictions, 2u);
}

ACR_TEST(evict_expired_reports_the_number_removed) {
    GlobalWorkspace ws(cfg(10, milliseconds(1000)));
    ws.submit(make(1, 0.5, milliseconds(0)));
    // An item already stale at submission time is swept on the next operation.
    ws.submit(make(2, 0.4, milliseconds(5000)));
    ACR_CHECK_EQ(ws.pending_count(), 2u);
    ACR_CHECK_EQ(ws.evict_expired(), 1u);
    ACR_CHECK_EQ(ws.pending_count(), 1u);
}

ACR_TEST(full_workspace_replaces_the_lowest_priority_item) {
    AuditLog audit;
    GlobalWorkspace ws(cfg(2), &audit);
    ACR_CHECK(ws.submit(make(1, 0.1)) == SubmitResult::ACCEPTED);
    ACR_CHECK(ws.submit(make(2, 0.5)) == SubmitResult::ACCEPTED);
    ACR_CHECK(ws.submit(make(3, 0.99)) == SubmitResult::ACCEPTED_EVICTED_LOWEST);
    ACR_CHECK_EQ(ws.pending_count(), 2u);
    ACR_CHECK_EQ(ws.select_top()->id, 3u);
    ACR_CHECK_EQ(ws.select_top()->id, 2u);  // item 1 (lowest) was evicted
    bool capacity_evict_seen = false;
    for (auto& r : audit.get_recent(100))
        if (r.action == "Evict" && r.details.find("item#1") != std::string::npos &&
            r.details.find("reason=capacity") != std::string::npos)
            capacity_evict_seen = true;
    ACR_CHECK(capacity_evict_seen);
}

ACR_TEST(full_workspace_rejects_items_not_better_than_the_lowest) {
    AuditLog audit;
    GlobalWorkspace ws(cfg(2), &audit);
    ws.submit(make(1, 0.4));
    ws.submit(make(2, 0.6));
    ACR_CHECK(ws.submit(make(3, 0.4)) == SubmitResult::REJECTED_FULL);  // equal is not better
    ACR_CHECK(ws.submit(make(4, 0.1)) == SubmitResult::REJECTED_FULL);
    ACR_CHECK_EQ(ws.pending_count(), 2u);
    ACR_CHECK_EQ(audit.get_recent(1)[0].action, std::string("Reject"));
}

ACR_TEST(submit_audit_names_the_submitted_item_not_the_queue_top) {
    AuditLog audit;
    GlobalWorkspace ws(cfg(10), &audit);
    ws.submit(make(1, 0.9));  // becomes and stays the top
    ws.submit(make(2, 0.1));  // submitted later, lower priority
    auto r = audit.get_recent(10);
    ACR_CHECK_EQ(r.size(), 2u);
    ACR_CHECK(r[0].details.find("item#1") != std::string::npos);
    ACR_CHECK(r[1].details.find("item#2") != std::string::npos);
    ACR_CHECK(r[1].details.find("item#1") == std::string::npos);
}

ACR_TEST(invalid_priority_is_rejected_and_nothing_is_stored) {
    GlobalWorkspace ws;
    ACR_CHECK_THROWS(ws.submit(make(1, -0.1)), std::invalid_argument);
    ACR_CHECK_THROWS(ws.submit(make(2, 1.1)), std::invalid_argument);
    ACR_CHECK_THROWS(ws.submit(make(3, std::numeric_limits<double>::quiet_NaN())), std::invalid_argument);
    ACR_CHECK_EQ(ws.pending_count(), 0u);
}

ACR_TEST(invalid_configuration_is_rejected) {
    ACR_CHECK_THROWS(GlobalWorkspace(cfg(0)), std::invalid_argument);
    ACR_CHECK_THROWS(GlobalWorkspace(cfg(10, milliseconds(0))), std::invalid_argument);
}

ACR_TEST(concurrent_submit_and_select_never_exceeds_capacity) {
    AuditLog audit(100000);
    GlobalWorkspace ws(cfg(64), &audit);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&, t] {
            for (int i = 0; i < 2000; ++i) {
                ws.submit(make(static_cast<uint64_t>(t) * 100000 + i, (i % 100) / 100.0));
                if (i % 3 == 0) ws.select_top();
                ACR_CHECK(ws.pending_count() <= 64u);
            }
        });
    for (auto& th : threads) th.join();
    ACR_CHECK(ws.pending_count() <= 64u);
}

ACR_TEST_MAIN()
