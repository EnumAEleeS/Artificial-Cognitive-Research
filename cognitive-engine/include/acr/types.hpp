#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace acr {

using SteadyTime = std::chrono::steady_clock::time_point;

// ============================================================================
// Core types and signals (plan sections 4.6, 4.10)
// ============================================================================

enum class SignalType : uint8_t {
    NOVELTY = 0,
    UNCERTAINTY,
    PREDICTION_ERROR,
    GOAL_RELEVANCE,
    CONTRADICTION,
    INFORMATION_GAIN,
};

inline constexpr std::size_t kSignalTypeCount = 6;

/// A computational signal produced by a module. `value` must be a finite
/// number in [0, 1]. The importance of each signal type is owned by
/// AttentionModule (single source of truth, see ADR-0003); a signal does not
/// carry its own weight. These are computational variables, not feelings.
struct MotivationSignal {
    SignalType type{SignalType::NOVELTY};
    double value{0.0};
    std::string source_module;
};

struct CognitiveItem {
    uint64_t id{0};
    std::string content;
    std::string source_module;
    double priority_score{0.0};  // finite, in [0, 1]
    SteadyTime timestamp{};
    std::vector<MotivationSignal> signals;
};

}  // namespace acr
