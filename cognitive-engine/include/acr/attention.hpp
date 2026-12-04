#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <vector>

#include "acr/types.hpp"

namespace acr {

// ============================================================================
// Attention module (plan section 4.6)
// ============================================================================

/// Computes a priority in [0, 1] from motivation signals.
///
/// Contract (ADR-0003):
///  - AttentionModule is the only owner of signal weights.
///  - When several signals share a type, the largest value of that type counts
///    once, so repeating a signal cannot inflate priority.
///  - priority = clamp(sum over types of weight[type] * max value of type, 0, 1).
///  - Signal values must be finite and in [0, 1]; otherwise std::invalid_argument.
/// Weights are readable and writable concurrently with priority computation.
class AttentionModule {
public:
    using Weights = std::array<double, kSignalTypeCount>;

    static Weights default_weights() noexcept {
        // NOVELTY, UNCERTAINTY, PREDICTION_ERROR, GOAL_RELEVANCE,
        // CONTRADICTION, INFORMATION_GAIN
        return {0.20, 0.25, 0.30, 0.15, 0.05, 0.05};
    }

    explicit AttentionModule(Weights weights = default_weights()) : weights_(weights) {
        for (double w : weights_) validate_weight(w);
    }

    double compute_priority(const std::vector<MotivationSignal>& signals) const {
        std::array<double, kSignalTypeCount> max_value{};
        for (const auto& sig : signals) {
            if (!std::isfinite(sig.value) || sig.value < 0.0 || sig.value > 1.0) {
                throw std::invalid_argument("signal value must be a finite number in [0, 1]");
            }
            const std::size_t idx = index(sig.type);
            max_value[idx] = std::max(max_value[idx], sig.value);
        }
        std::shared_lock<std::shared_mutex> lock(mutex_);
        double score = 0.0;
        for (std::size_t i = 0; i < kSignalTypeCount; ++i) score += weights_[i] * max_value[i];
        return std::clamp(score, 0.0, 1.0);
    }

    void set_weight(SignalType type, double weight) {
        validate_weight(weight);
        std::unique_lock<std::shared_mutex> lock(mutex_);
        weights_[index(type)] = weight;
    }

    double weight(SignalType type) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return weights_[index(type)];
    }

private:
    static std::size_t index(SignalType type) {
        const auto i = static_cast<std::size_t>(type);
        if (i >= kSignalTypeCount) throw std::invalid_argument("unknown SignalType");
        return i;
    }
    static void validate_weight(double w) {
        if (!std::isfinite(w) || w < 0.0 || w > 1.0) {
            throw std::invalid_argument("weight must be a finite number in [0, 1]");
        }
    }

    mutable std::shared_mutex mutex_;
    Weights weights_;
};

}  // namespace acr
