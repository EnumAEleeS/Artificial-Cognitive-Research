#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace acr {

// ============================================================================
// Audit and traceability (plan sections 2, 8)
// ============================================================================

struct AuditRecord {
    uint64_t sequence_id{0};
    std::chrono::system_clock::time_point timestamp{};
    std::string module;
    std::string action;
    std::string details;
    /// Optional link to a cognitive cycle / originating event. Empty if none.
    std::string correlation_id;
};

/// Thread-safe, bounded in-memory audit buffer.
///
/// When the buffer is full the oldest record is discarded and counted in
/// dropped(). Sequence ids are strictly increasing and never reused, so a gap
/// at the start of get_recent() output is detectable. Durable storage is a
/// separate concern (plan section 9) and is not implemented here.
class AuditLog {
public:
    explicit AuditLog(std::size_t capacity = 10000)
        : capacity_(capacity == 0 ? 1 : capacity) {}

    void record(const std::string& module, const std::string& action,
                const std::string& details = "",
                const std::string& correlation_id = "") {
        std::lock_guard<std::mutex> lock(mutex_);
        if (records_.size() >= capacity_) {
            records_.pop_front();
            ++dropped_;
        }
        records_.push_back({next_seq_++, std::chrono::system_clock::now(), module,
                            action, details, correlation_id});
    }

    /// Returns up to `count` most recent records, oldest first.
    std::vector<AuditRecord> get_recent(std::size_t count) const {
        std::lock_guard<std::mutex> lock(mutex_);
        const std::size_t n = count < records_.size() ? count : records_.size();
        return {records_.end() - static_cast<std::ptrdiff_t>(n), records_.end()};
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return records_.size();
    }
    std::size_t capacity() const noexcept { return capacity_; }
    uint64_t total_recorded() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return next_seq_ - 1;
    }
    uint64_t dropped() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return dropped_;
    }

private:
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::deque<AuditRecord> records_;
    uint64_t next_seq_{1};
    uint64_t dropped_{0};
};

}  // namespace acr
