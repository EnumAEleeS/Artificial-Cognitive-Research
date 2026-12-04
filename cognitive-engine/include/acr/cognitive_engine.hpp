#pragma once

// ACR cognitive engine: facade over the audit log, self-model, attention module
// and global workspace. Header-only. Public API surface for the pybind11 layer.
//
// Status: ACR-04 prototype. The workspace is a bounded priority store; the
// engine does not yet integrate, broadcast, or run a cognitive cycle.

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "acr/attention.hpp"
#include "acr/audit_log.hpp"
#include "acr/global_workspace.hpp"
#include "acr/self_model.hpp"
#include "acr/types.hpp"

namespace acr {

struct EngineConfig {
    GlobalWorkspaceConfig workspace{};
    std::size_t audit_capacity = 10000;
    AttentionModule::Weights attention_weights = AttentionModule::default_weights();
};

class CognitiveEngine {
public:
    explicit CognitiveEngine(EngineConfig config = EngineConfig{})
        : audit_(config.audit_capacity),
          attention_(config.attention_weights),
          workspace_(config.workspace, &audit_) {}

    void initialize(const std::string& runtime_version) {
        self_model_.update(
            [&](SelfModelState& s) { s.runtime_status = "RUNNING v" + runtime_version; },
            "Engine initialized", audit_);
    }

    /// Returns true if the item was stored (possibly evicting a lower-priority
    /// item) and false if the workspace was full of better items.
    /// Throws std::invalid_argument for signal values outside [0, 1] or NaN.
    bool submit_to_workspace(uint64_t id, const std::string& content,
                             const std::string& source,
                             const std::vector<MotivationSignal>& signals) {
        CognitiveItem item;
        item.id = id;
        item.content = content;
        item.source_module = source;
        item.signals = signals;
        item.timestamp = std::chrono::steady_clock::now();
        item.priority_score = attention_.compute_priority(signals);
        return workspace_.submit(std::move(item)) != SubmitResult::REJECTED_FULL;
    }

    std::optional<CognitiveItem> process_next() { return workspace_.select_top(); }

    std::size_t evict_expired() { return workspace_.evict_expired(); }

    SelfModelState get_self_model() const { return self_model_.get_snapshot(); }

    /// Atomically updates focus and confidence. Throws std::invalid_argument if
    /// confidence is outside [0, 1]; the self-model is then left unchanged.
    bool update_self_model(const std::string& focus, double confidence,
                           const std::string& reason) {
        return self_model_.update(
            [&](SelfModelState& s) {
                s.current_focus = focus;
                s.confidence_level = confidence;
            },
            reason, audit_);
    }

    void set_attention_weight(SignalType type, double weight) {
        attention_.set_weight(type, weight);
    }
    double attention_weight(SignalType type) const { return attention_.weight(type); }

    std::vector<AuditRecord> get_audit_trail(std::size_t count) const {
        return audit_.get_recent(count);
    }
    uint64_t audit_dropped() const { return audit_.dropped(); }

    std::size_t workspace_pending() const { return workspace_.pending_count(); }

private:
    // Declaration order matters: audit_ is used by workspace_.
    AuditLog audit_;
    SelfModel self_model_;
    AttentionModule attention_;
    GlobalWorkspace workspace_;
};

}  // namespace acr
