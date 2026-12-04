#pragma once

#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include "acr/audit_log.hpp"

namespace acr {

// ============================================================================
// Self-model (plan section 4.3, Level A)
//
// An operational data structure. Its existence does not establish subjective
// self-awareness.
// ============================================================================

struct SelfModelState {
    std::string runtime_status{"INITIALIZED"};
    std::string current_focus;
    std::vector<std::string> active_goals;
    double confidence_level{1.0};  // finite, in [0, 1]
    uint64_t version{0};
    std::chrono::system_clock::time_point last_updated{std::chrono::system_clock::now()};
};

class SelfModel {
public:
    SelfModelState get_snapshot() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return state_;
    }

    /// Transactional update with the strong exception guarantee.
    ///
    /// The modifier runs on a private copy. The copy is validated and only then
    /// swapped in with an incremented version. If the modifier throws or the
    /// result is invalid, the live state and version are unchanged, a
    /// "StateUpdateFailed" audit record is written, and the exception
    /// propagates. `version` and `last_updated` are controlled by this class;
    /// changes the modifier makes to them are overwritten.
    ///
    /// The modifier runs while the write lock is held: it must not call back
    /// into this SelfModel.
    bool update(const std::function<void(SelfModelState&)>& modifier,
                const std::string& reason, AuditLog& audit) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        const uint64_t previous_version = state_.version;
        try {
            SelfModelState candidate = state_;
            modifier(candidate);
            validate(candidate);
            candidate.version = previous_version + 1;
            candidate.last_updated = std::chrono::system_clock::now();
            state_ = std::move(candidate);
        } catch (const std::exception& e) {
            audit.record("SelfModel", "StateUpdateFailed",
                         "v" + std::to_string(previous_version) + ": " + reason +
                             " (" + e.what() + ")");
            throw;
        } catch (...) {
            audit.record("SelfModel", "StateUpdateFailed",
                         "v" + std::to_string(previous_version) + ": " + reason +
                             " (unknown error)");
            throw;
        }
        audit.record("SelfModel", "StateUpdate",
                     "v" + std::to_string(previous_version) + "->" +
                         std::to_string(state_.version) + ": " + reason);
        return true;
    }

private:
    static void validate(const SelfModelState& s) {
        if (!std::isfinite(s.confidence_level) || s.confidence_level < 0.0 ||
            s.confidence_level > 1.0) {
            throw std::invalid_argument("confidence_level must be a finite number in [0, 1]");
        }
    }

    mutable std::shared_mutex mutex_;
    SelfModelState state_;
};

}  // namespace acr
