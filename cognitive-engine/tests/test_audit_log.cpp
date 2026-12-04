#include <thread>
#include <vector>

#include "acr/audit_log.hpp"
#include "test_support.hpp"

using acr::AuditLog;

ACR_TEST(records_are_ordered_with_increasing_sequence_ids) {
    AuditLog log(10);
    log.record("m", "a1");
    log.record("m", "a2", "details", "cycle-7");
    auto r = log.get_recent(10);
    ACR_CHECK_EQ(r.size(), 2u);
    ACR_CHECK_EQ(r[0].action, std::string("a1"));
    ACR_CHECK_EQ(r[1].action, std::string("a2"));
    ACR_CHECK_EQ(r[1].details, std::string("details"));
    ACR_CHECK_EQ(r[1].correlation_id, std::string("cycle-7"));
    ACR_CHECK(r[0].sequence_id < r[1].sequence_id);
}

ACR_TEST(buffer_is_bounded_and_counts_dropped_records) {
    AuditLog log(3);
    for (int i = 0; i < 10; ++i) log.record("m", "a" + std::to_string(i));
    ACR_CHECK_EQ(log.size(), 3u);
    ACR_CHECK_EQ(log.dropped(), 7u);
    ACR_CHECK_EQ(log.total_recorded(), 10u);
    auto r = log.get_recent(100);
    ACR_CHECK_EQ(r.size(), 3u);
    // Oldest retained record is #8; sequence ids are never reused.
    ACR_CHECK_EQ(r.front().sequence_id, 8u);
    ACR_CHECK_EQ(r.back().sequence_id, 10u);
}

ACR_TEST(get_recent_returns_only_the_requested_tail) {
    AuditLog log(100);
    for (int i = 0; i < 5; ++i) log.record("m", "a" + std::to_string(i));
    auto r = log.get_recent(2);
    ACR_CHECK_EQ(r.size(), 2u);
    ACR_CHECK_EQ(r[0].action, std::string("a3"));
    ACR_CHECK_EQ(r[1].action, std::string("a4"));
    ACR_CHECK_EQ(log.get_recent(0).size(), 0u);
}

ACR_TEST(zero_capacity_is_clamped_to_one) {
    AuditLog log(0);
    log.record("m", "a");
    log.record("m", "b");
    ACR_CHECK_EQ(log.capacity(), 1u);
    ACR_CHECK_EQ(log.size(), 1u);
}

ACR_TEST(concurrent_recording_keeps_unique_sequence_ids) {
    AuditLog log(100000);
    constexpr int kThreads = 8, kPerThread = 2000;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < kPerThread; ++i) log.record("m", "a");
        });
    }
    for (auto& th : threads) th.join();
    ACR_CHECK_EQ(log.total_recorded(), static_cast<uint64_t>(kThreads * kPerThread));
    auto r = log.get_recent(kThreads * kPerThread);
    bool strictly_increasing = true;
    for (size_t i = 1; i < r.size(); ++i)
        if (r[i].sequence_id != r[i - 1].sequence_id + 1) strictly_increasing = false;
    ACR_CHECK(strictly_increasing);
}

ACR_TEST_MAIN()
