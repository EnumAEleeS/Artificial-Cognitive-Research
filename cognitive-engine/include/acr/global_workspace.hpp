#pragma once

#include <chrono>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "acr/audit_log.hpp"
#include "acr/types.hpp"

namespace acr {

// ============================================================================
// Global Workspace (plan section 4.1)
// ============================================================================

struct GlobalWorkspaceConfig {
    std::size_t max_capacity = 1024;
    std::chrono::milliseconds max_item_age{30000};
};

enum class SubmitResult : uint8_t {
    ACCEPTED,                 // stored, there was room
    ACCEPTED_EVICTED_LOWEST,  // stored, the lowest-priority item was evicted
    REJECTED_FULL,            // workspace full and the item was not better than the lowest
};

/// Bounded, priority-ordered, time-limited store of candidate information.
///
/// Semantics (ADR-0002):
///  - Selection order: highest priority first; equal priorities are served in
///    submission order (FIFO).
///  - Capacity: when full, a new item replaces the lowest-priority item only if
///    its priority is strictly higher; otherwise it is rejected. Both outcomes
///    are audited.
///  - Age: every item older than max_item_age is evicted, wherever it sits in
///    the ordering. Expiry is applied on submit, select_top and evict_expired.
///    pending_count() does not modify state and may still count expired items
///    until the next sweep.
///  - The sweep is O(n) in the number of stored items, bounded by max_capacity.
///  - Item priorities must be finite and in [0, 1]; otherwise std::invalid_argument.
///
/// This is a bounded priority store with explicit selection; integration and
/// broadcast to other modules are not implemented yet.
class GlobalWorkspace {
public:
    using Config = GlobalWorkspaceConfig;

    explicit GlobalWorkspace(Config config = Config{}, AuditLog* audit = nullptr)
        : config_(config), audit_(audit) {
        if (config_.max_capacity == 0) {
            throw std::invalid_argument("max_capacity must be greater than zero");
        }
        if (config_.max_item_age.count() <= 0) {
            throw std::invalid_argument("max_item_age must be positive");
        }
    }

    /// Thread-safe submission of candidate information.
    SubmitResult submit(CognitiveItem item) {
        if (!std::isfinite(item.priority_score) || item.priority_score < 0.0 ||
            item.priority_score > 1.0) {
            throw std::invalid_argument("priority_score must be a finite number in [0, 1]");
        }
        std::lock_guard<std::mutex> lock(mutex_);
        sweep_expired_locked(std::chrono::steady_clock::now());

        SubmitResult result = SubmitResult::ACCEPTED;
        if (items_.size() >= config_.max_capacity) {
            auto lowest = std::prev(items_.end());
            if (item.priority_score > lowest->first.priority) {
                note("Evict", describe(lowest->second) + " reason=capacity replaced_by=item#" +
                                  std::to_string(item.id));
                items_.erase(lowest);
                result = SubmitResult::ACCEPTED_EVICTED_LOWEST;
            } else {
                note("Reject", describe(item) + " reason=capacity_full");
                return SubmitResult::REJECTED_FULL;
            }
        }

        const std::string submitted = describe(item);  // describe the submitted item, not top()
        items_.emplace(Key{item.priority_score, next_seq_++}, std::move(item));
        note("Submit", submitted);
        return result;
    }

    /// Removes and returns the highest-priority non-expired item.
    std::optional<CognitiveItem> select_top() {
        std::lock_guard<std::mutex> lock(mutex_);
        sweep_expired_locked(std::chrono::steady_clock::now());
        if (items_.empty()) return std::nullopt;

        auto first = items_.begin();
        CognitiveItem top = std::move(first->second);
        items_.erase(first);
        note("Select", describe(top));
        return top;
    }

    /// Evicts all expired items now; returns how many were removed.
    std::size_t evict_expired() {
        std::lock_guard<std::mutex> lock(mutex_);
        return sweep_expired_locked(std::chrono::steady_clock::now());
    }

    std::size_t pending_count() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

    const Config& config() const noexcept { return config_; }

private:
    struct Key {
        double priority;
        uint64_t seq;
    };
    struct KeyOrder {
        bool operator()(const Key& a, const Key& b) const noexcept {
            if (a.priority != b.priority) return a.priority > b.priority;  // highest first
            return a.seq < b.seq;                                          // then FIFO
        }
    };

    static std::string describe(const CognitiveItem& i) {
        return "item#" + std::to_string(i.id) + " priority=" + std::to_string(i.priority_score);
    }

    void note(const char* action, const std::string& details) {
        if (audit_) audit_->record("GlobalWorkspace", action, details);
    }

    std::size_t sweep_expired_locked(SteadyTime now) {
        std::size_t removed = 0;
        for (auto it = items_.begin(); it != items_.end();) {
            if (now - it->second.timestamp > config_.max_item_age) {
                note("Evict", describe(it->second) + " reason=ttl");
                it = items_.erase(it);
                ++removed;
            } else {
                ++it;
            }
        }
        return removed;
    }

    const Config config_;
    mutable std::mutex mutex_;
    std::map<Key, CognitiveItem, KeyOrder> items_;
    uint64_t next_seq_{0};
    AuditLog* audit_;
};

}  // namespace acr
