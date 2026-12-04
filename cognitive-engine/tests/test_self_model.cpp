#include <limits>
#include <stdexcept>
#include <thread>
#include <vector>

#include "acr/audit_log.hpp"
#include "acr/self_model.hpp"
#include "test_support.hpp"

using acr::AuditLog;
using acr::SelfModel;
using acr::SelfModelState;

ACR_TEST(initial_state_is_version_zero) {
    SelfModel sm;
    auto s = sm.get_snapshot();
    ACR_CHECK_EQ(s.version, 0u);
    ACR_CHECK_EQ(s.runtime_status, std::string("INITIALIZED"));
    ACR_CHECK_NEAR(s.confidence_level, 1.0, 1e-12);
}

ACR_TEST(update_applies_change_increments_version_and_audits) {
    AuditLog audit;
    SelfModel sm;
    ACR_CHECK(sm.update([](SelfModelState& s) { s.current_focus = "task"; }, "set focus", audit));
    auto s = sm.get_snapshot();
    ACR_CHECK_EQ(s.current_focus, std::string("task"));
    ACR_CHECK_EQ(s.version, 1u);
    auto r = audit.get_recent(1);
    ACR_CHECK_EQ(r.size(), 1u);
    ACR_CHECK_EQ(r[0].action, std::string("StateUpdate"));
}

ACR_TEST(throwing_modifier_leaves_state_and_version_unchanged) {
    AuditLog audit;
    SelfModel sm;
    sm.update([](SelfModelState& s) { s.current_focus = "stable"; }, "init", audit);
    ACR_CHECK_THROWS(sm.update(
                         [](SelfModelState& s) {
                             s.current_focus = "HALF_WRITTEN";
                             s.active_goals.push_back("partial");
                             throw std::runtime_error("boom");
                         },
                         "failing update", audit),
                     std::runtime_error);
    auto s = sm.get_snapshot();
    ACR_CHECK_EQ(s.current_focus, std::string("stable"));
    ACR_CHECK(s.active_goals.empty());
    ACR_CHECK_EQ(s.version, 1u);
    ACR_CHECK_EQ(audit.get_recent(1)[0].action, std::string("StateUpdateFailed"));
}

ACR_TEST(invalid_confidence_is_rejected_atomically) {
    AuditLog audit;
    SelfModel sm;
    const double bad[] = {-0.01, 1.01, std::numeric_limits<double>::quiet_NaN(),
                          std::numeric_limits<double>::infinity()};
    for (double c : bad) {
        ACR_CHECK_THROWS(sm.update([c](SelfModelState& s) {
                             s.current_focus = "x";
                             s.confidence_level = c;
                         }, "bad confidence", audit),
                         std::invalid_argument);
    }
    auto s = sm.get_snapshot();
    ACR_CHECK_EQ(s.version, 0u);
    ACR_CHECK(s.current_focus.empty());
    ACR_CHECK_NEAR(s.confidence_level, 1.0, 1e-12);
}

ACR_TEST(version_is_controlled_by_the_model_not_the_modifier) {
    AuditLog audit;
    SelfModel sm;
    sm.update([](SelfModelState& s) { s.version = 999; }, "tamper", audit);
    ACR_CHECK_EQ(sm.get_snapshot().version, 1u);
}

ACR_TEST(concurrent_updates_are_serialized_and_versions_are_exact) {
    AuditLog audit(1000000);
    SelfModel sm;
    constexpr int kThreads = 8, kPerThread = 1000;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < kPerThread; ++i) {
                sm.update([](SelfModelState& s) { s.active_goals.assign(1, "g"); }, "r", audit);
                (void)sm.get_snapshot();
            }
        });
    }
    for (auto& th : threads) th.join();
    ACR_CHECK_EQ(sm.get_snapshot().version, static_cast<uint64_t>(kThreads * kPerThread));
}

ACR_TEST_MAIN()
