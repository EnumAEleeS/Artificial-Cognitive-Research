"""Minimal usage of the ACR cognitive engine from Python.

Run after building the module, with the directory that contains the built
module (build/cognitive-engine) on PYTHONPATH:

    PYTHONPATH=build/cognitive-engine python cognitive-engine/examples/basic_usage.py
"""

from cognitive_engine import CognitiveEngine, MotivationSignal, SignalType

engine = CognitiveEngine()
engine.initialize("0.1.0")

# Signals carry values in [0, 1]. Their importance is decided by the engine's
# attention module (see docs/decisions/0003-attention-weights.md).
signals = [
    MotivationSignal(type=SignalType.PREDICTION_ERROR, value=0.8, source_module="predictor"),
    MotivationSignal(type=SignalType.NOVELTY, value=0.6, source_module="perception"),
]
accepted = engine.submit_to_workspace(
    id=1, content="Unexpected sensor reading", source="sensor_fusion", signals=signals
)
print(f"accepted={accepted}")

# Process the highest-priority item.
item = engine.process_next()
if item:
    print(f"Selected: {item.content} (priority={item.priority_score:.3f})")

# Inspect the self-model.
state = engine.get_self_model()
print(f"Status: {state.runtime_status}, Version: {state.version}")

# Audit trail.
for record in engine.get_audit_trail(5):
    print(f"[{record.module}] {record.action}: {record.details}")
