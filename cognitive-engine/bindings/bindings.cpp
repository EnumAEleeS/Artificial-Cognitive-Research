#include <pybind11/chrono.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <chrono>
#include <cstdint>
#include <string>

#include "acr/cognitive_engine.hpp"

namespace py = pybind11;

PYBIND11_MODULE(cognitive_engine, m) {
    m.doc() = "ACR Cognitive Engine - C++ core for artificial cognitive research";

    // Methods below take and return only C++ types, so the GIL is released for
    // the duration of the native call. Argument conversion happens before the
    // release and result conversion after the GIL is re-acquired.
    using Nogil = py::call_guard<py::gil_scoped_release>;

    // ---- SignalType (not exported into the module namespace) ---------------
    py::enum_<acr::SignalType>(m, "SignalType")
        .value("NOVELTY", acr::SignalType::NOVELTY)
        .value("UNCERTAINTY", acr::SignalType::UNCERTAINTY)
        .value("PREDICTION_ERROR", acr::SignalType::PREDICTION_ERROR)
        .value("GOAL_RELEVANCE", acr::SignalType::GOAL_RELEVANCE)
        .value("CONTRADICTION", acr::SignalType::CONTRADICTION)
        .value("INFORMATION_GAIN", acr::SignalType::INFORMATION_GAIN);

    // ---- MotivationSignal --------------------------------------------------
    py::class_<acr::MotivationSignal>(m, "MotivationSignal")
        .def(py::init<>())
        .def(py::init([](acr::SignalType type, double value, std::string source_module) {
                 acr::MotivationSignal s;
                 s.type = type;
                 s.value = value;
                 s.source_module = std::move(source_module);
                 return s;
             }),
             py::arg("type"), py::arg("value"), py::arg("source_module") = "")
        .def_readwrite("type", &acr::MotivationSignal::type)
        .def_readwrite("value", &acr::MotivationSignal::value)
        .def_readwrite("source_module", &acr::MotivationSignal::source_module)
        .def("__repr__", [](const acr::MotivationSignal& s) {
            return "<MotivationSignal value=" + std::to_string(s.value) +
                   " source_module='" + s.source_module + "'>";
        });

    // ---- CognitiveItem -----------------------------------------------------
    py::class_<acr::CognitiveItem>(m, "CognitiveItem")
        .def_readonly("id", &acr::CognitiveItem::id)
        .def_readonly("content", &acr::CognitiveItem::content)
        .def_readonly("source_module", &acr::CognitiveItem::source_module)
        .def_readonly("priority_score", &acr::CognitiveItem::priority_score)
        .def_readonly("signals", &acr::CognitiveItem::signals)
        .def_property_readonly("age_ms", [](const acr::CognitiveItem& i) {
            using namespace std::chrono;
            return duration<double, std::milli>(steady_clock::now() - i.timestamp).count();
        });

    // ---- SelfModelState ----------------------------------------------------
    py::class_<acr::SelfModelState>(m, "SelfModelState")
        .def_readonly("runtime_status", &acr::SelfModelState::runtime_status)
        .def_readonly("current_focus", &acr::SelfModelState::current_focus)
        .def_readonly("active_goals", &acr::SelfModelState::active_goals)
        .def_readonly("confidence_level", &acr::SelfModelState::confidence_level)
        .def_readonly("version", &acr::SelfModelState::version)
        .def_readonly("last_updated", &acr::SelfModelState::last_updated);

    // ---- AuditRecord -------------------------------------------------------
    py::class_<acr::AuditRecord>(m, "AuditRecord")
        .def_readonly("sequence_id", &acr::AuditRecord::sequence_id)
        .def_readonly("timestamp", &acr::AuditRecord::timestamp)
        .def_readonly("module", &acr::AuditRecord::module)
        .def_readonly("action", &acr::AuditRecord::action)
        .def_readonly("details", &acr::AuditRecord::details)
        .def_readonly("correlation_id", &acr::AuditRecord::correlation_id);

    // ---- Configuration -----------------------------------------------------
    py::class_<acr::GlobalWorkspaceConfig>(m, "WorkspaceConfig")
        .def(py::init([](std::size_t max_capacity, int64_t max_item_age_ms) {
                 acr::GlobalWorkspaceConfig c;
                 c.max_capacity = max_capacity;
                 c.max_item_age = std::chrono::milliseconds(max_item_age_ms);
                 return c;
             }),
             py::arg("max_capacity") = 1024, py::arg("max_item_age_ms") = 30000)
        .def_readwrite("max_capacity", &acr::GlobalWorkspaceConfig::max_capacity)
        .def_property(
            "max_item_age_ms",
            [](const acr::GlobalWorkspaceConfig& c) {
                return static_cast<int64_t>(c.max_item_age.count());
            },
            [](acr::GlobalWorkspaceConfig& c, int64_t ms) {
                c.max_item_age = std::chrono::milliseconds(ms);
            });

    py::class_<acr::EngineConfig>(m, "EngineConfig")
        .def(py::init([](acr::GlobalWorkspaceConfig workspace, std::size_t audit_capacity) {
                 acr::EngineConfig c;
                 c.workspace = workspace;
                 c.audit_capacity = audit_capacity;
                 return c;
             }),
             py::arg("workspace") = acr::GlobalWorkspaceConfig{},
             py::arg("audit_capacity") = 10000)
        .def_readwrite("workspace", &acr::EngineConfig::workspace)
        .def_readwrite("audit_capacity", &acr::EngineConfig::audit_capacity);

    // ---- CognitiveEngine facade -------------------------------------------
    py::class_<acr::CognitiveEngine>(m, "CognitiveEngine")
        .def(py::init<acr::EngineConfig>(), py::arg("config") = acr::EngineConfig{})
        .def("initialize", &acr::CognitiveEngine::initialize, py::arg("runtime_version"),
             Nogil(), "Initialize engine and set self-model status to RUNNING")
        .def("submit_to_workspace", &acr::CognitiveEngine::submit_to_workspace,
             py::arg("id"), py::arg("content"), py::arg("source"), py::arg("signals"),
             Nogil(),
             "Submit candidate information. Returns False if the workspace is full of "
             "better items. Raises ValueError for signal values outside [0, 1].")
        .def("process_next", &acr::CognitiveEngine::process_next, Nogil(),
             "Remove and return the highest-priority non-expired item, or None")
        .def("evict_expired", &acr::CognitiveEngine::evict_expired, Nogil(),
             "Evict all expired items now; returns how many were removed")
        .def("get_self_model", &acr::CognitiveEngine::get_self_model, Nogil(),
             "Snapshot of the current self-model state")
        .def("update_self_model", &acr::CognitiveEngine::update_self_model,
             py::arg("focus"), py::arg("confidence"), py::arg("reason"), Nogil(),
             "Transactional update of focus and confidence. Raises ValueError if "
             "confidence is outside [0, 1]; the state is then unchanged.")
        .def("set_attention_weight", &acr::CognitiveEngine::set_attention_weight,
             py::arg("type"), py::arg("weight"), Nogil())
        .def("attention_weight", &acr::CognitiveEngine::attention_weight,
             py::arg("type"), Nogil())
        .def("get_audit_trail", &acr::CognitiveEngine::get_audit_trail,
             py::arg("count") = 100, Nogil(), "Most recent audit records, oldest first")
        .def("audit_dropped", &acr::CognitiveEngine::audit_dropped, Nogil(),
             "Number of audit records discarded because the buffer was full")
        .def("workspace_pending", &acr::CognitiveEngine::workspace_pending, Nogil(),
             "Number of items currently stored in the workspace");
}
