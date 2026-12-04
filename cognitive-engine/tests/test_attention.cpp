#include <cmath>
#include <limits>
#include <thread>
#include <vector>

#include "acr/attention.hpp"
#include "test_support.hpp"

using acr::AttentionModule;
using acr::MotivationSignal;
using acr::SignalType;

static MotivationSignal sig(SignalType t, double v) { return MotivationSignal{t, v, "test"}; }

ACR_TEST(default_weights_sum_to_one) {
    double sum = 0;
    for (double w : AttentionModule::default_weights()) sum += w;
    ACR_CHECK_NEAR(sum, 1.0, 1e-12);
}

ACR_TEST(priority_is_weighted_sum_of_signal_values) {
    AttentionModule m;
    const double p = m.compute_priority({sig(SignalType::PREDICTION_ERROR, 0.8),
                                         sig(SignalType::NOVELTY, 0.6)});
    ACR_CHECK_NEAR(p, 0.8 * 0.30 + 0.6 * 0.20, 1e-12);
}

ACR_TEST(empty_signal_list_has_zero_priority) {
    AttentionModule m;
    ACR_CHECK_NEAR(m.compute_priority({}), 0.0, 1e-12);
}

ACR_TEST(repeated_signal_type_counts_once_using_the_largest_value) {
    AttentionModule m;
    const double single = m.compute_priority({sig(SignalType::NOVELTY, 0.5)});
    const double repeated = m.compute_priority({sig(SignalType::NOVELTY, 0.5),
                                                sig(SignalType::NOVELTY, 0.5),
                                                sig(SignalType::NOVELTY, 0.5)});
    const double largest = m.compute_priority({sig(SignalType::NOVELTY, 0.2),
                                               sig(SignalType::NOVELTY, 0.9)});
    ACR_CHECK_NEAR(single, repeated, 1e-12);
    ACR_CHECK_NEAR(largest, 0.9 * 0.20, 1e-12);
}

ACR_TEST(priority_is_clamped_to_unit_interval) {
    AttentionModule::Weights w{};
    w.fill(1.0);
    AttentionModule m(w);
    ACR_CHECK_NEAR(m.compute_priority({sig(SignalType::NOVELTY, 1.0), sig(SignalType::UNCERTAINTY, 1.0)}),
                   1.0, 1e-12);
}

ACR_TEST(invalid_signal_values_are_rejected) {
    AttentionModule m;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    ACR_CHECK_THROWS(m.compute_priority({sig(SignalType::NOVELTY, -0.1)}), std::invalid_argument);
    ACR_CHECK_THROWS(m.compute_priority({sig(SignalType::NOVELTY, 1.1)}), std::invalid_argument);
    ACR_CHECK_THROWS(m.compute_priority({sig(SignalType::NOVELTY, nan)}), std::invalid_argument);
    ACR_CHECK_THROWS(m.compute_priority({sig(SignalType::NOVELTY, inf)}), std::invalid_argument);
}

ACR_TEST(set_weight_changes_priority_and_validates_input) {
    AttentionModule m;
    m.set_weight(SignalType::NOVELTY, 0.5);
    ACR_CHECK_NEAR(m.weight(SignalType::NOVELTY), 0.5, 1e-12);
    ACR_CHECK_NEAR(m.compute_priority({sig(SignalType::NOVELTY, 1.0)}), 0.5, 1e-12);
    ACR_CHECK_THROWS(m.set_weight(SignalType::NOVELTY, -0.1), std::invalid_argument);
    ACR_CHECK_THROWS(m.set_weight(SignalType::NOVELTY, 1.5), std::invalid_argument);
    ACR_CHECK_THROWS(m.set_weight(SignalType::NOVELTY, std::numeric_limits<double>::quiet_NaN()),
                     std::invalid_argument);
    ACR_CHECK_NEAR(m.weight(SignalType::NOVELTY), 0.5, 1e-12);  // unchanged after failures
}

ACR_TEST(constructor_rejects_invalid_weights) {
    AttentionModule::Weights w = AttentionModule::default_weights();
    w[2] = 2.0;
    ACR_CHECK_THROWS(AttentionModule{w}, std::invalid_argument);
}

ACR_TEST(concurrent_weight_updates_and_priority_computation) {
    AttentionModule m;
    std::vector<std::thread> threads;
    for (int t = 0; t < 2; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 5000; ++i) m.set_weight(SignalType::NOVELTY, (i % 10) / 10.0);
        });
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 5000; ++i) {
                const double p = m.compute_priority({sig(SignalType::NOVELTY, 1.0)});
                ACR_CHECK(p >= 0.0 && p <= 1.0);
            }
        });
    for (auto& th : threads) th.join();
}

ACR_TEST_MAIN()
