#include <thread>
#include <vector>

#include "acr/cognitive_engine.hpp"
#include "test_support.hpp"

using acr::CognitiveEngine;
using acr::EngineConfig;
using acr::MotivationSignal;
using acr::SignalType;

ACR_TEST(basic_flow_submit_select_inspect) {
    CognitiveEngine e;
    e.initialize("0.1.0");
    ACR_CHECK(e.submit_to_workspace(1, "low", "t", {{SignalType::NOVELTY, 0.1, "t"}}));
    ACR_CHECK(e.submit_to_workspace(2, "high", "t", {{SignalType::PREDICTION_ERROR, 0.9, "t"}}));
    ACR_CHECK_EQ(e.workspace_pending(), 2u);
    auto top = e.process_next();
    ACR_CHECK(top.has_value());
    ACR_CHECK_EQ(top->id, 2u);
    ACR_CHECK_NEAR(top->priority_score, 0.9 * 0.30, 1e-12);
    ACR_CHECK_EQ(e.get_self_model().runtime_status, std::string("RUNNING v0.1.0"));
    ACR_CHECK_EQ(e.get_self_model().version, 1u);
}

ACR_TEST(invalid_signal_is_rejected_without_side_effects) {
    CognitiveEngine e;
    ACR_CHECK_THROWS(e.submit_to_workspace(1, "x", "t", {{SignalType::NOVELTY, 2.0, "t"}}),
                     std::invalid_argument);
    ACR_CHECK_EQ(e.workspace_pending(), 0u);
}

ACR_TEST(update_self_model_validates_and_stays_atomic) {
    CognitiveEngine e;
    ACR_CHECK(e.update_self_model("focus", 0.5, "ok"));
    ACR_CHECK_THROWS(e.update_self_model("other", 1.5, "bad"), std::invalid_argument);
    auto s = e.get_self_model();
    ACR_CHECK_EQ(s.current_focus, std::string("focus"));
    ACR_CHECK_NEAR(s.confidence_level, 0.5, 1e-12);
    ACR_CHECK_EQ(s.version, 1u);
}

ACR_TEST(attention_weights_are_the_single_source_of_priority) {
    CognitiveEngine e;
    e.set_attention_weight(SignalType::NOVELTY, 0.0);
    e.submit_to_workspace(1, "x", "t", {{SignalType::NOVELTY, 1.0, "t"}});
    ACR_CHECK_NEAR(e.process_next()->priority_score, 0.0, 1e-12);
}

ACR_TEST(engine_config_controls_capacity_and_audit_bound) {
    EngineConfig cfg;
    cfg.workspace.max_capacity = 1;
    cfg.audit_capacity = 4;
    CognitiveEngine e(cfg);
    ACR_CHECK(e.submit_to_workspace(1, "a", "t", {{SignalType::NOVELTY, 0.5, "t"}}));
    ACR_CHECK(!e.submit_to_workspace(2, "b", "t", {{SignalType::NOVELTY, 0.1, "t"}}));  // full, not better
    ACR_CHECK(e.submit_to_workspace(3, "c", "t", {{SignalType::NOVELTY, 0.9, "t"}}));   // replaces item 1
    ACR_CHECK_EQ(e.process_next()->id, 3u);
    ACR_CHECK(e.get_audit_trail(100).size() <= 4u);
    ACR_CHECK(e.audit_dropped() > 0u);
}

ACR_TEST(concurrent_use_of_all_entry_points) {
    CognitiveEngine e;
    e.initialize("t");
    constexpr int kThreads = 4, kPerThread = 2000;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t)
        threads.emplace_back([&, t] {
            for (int i = 0; i < kPerThread; ++i) {
                e.submit_to_workspace(static_cast<uint64_t>(t) * 10000 + i, "c", "s",
                                      {{SignalType::NOVELTY, 0.5, "s"}});
                e.process_next();
                e.update_self_model("f", 0.5, "r");
                e.get_audit_trail(5);
                e.set_attention_weight(SignalType::UNCERTAINTY, 0.25);
            }
        });
    for (auto& th : threads) th.join();
    ACR_CHECK_EQ(e.get_self_model().version, static_cast<uint64_t>(kThreads * kPerThread + 1));
}

ACR_TEST_MAIN()
