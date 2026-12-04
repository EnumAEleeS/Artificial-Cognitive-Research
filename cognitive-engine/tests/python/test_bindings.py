"""Tests for the pybind11 layer. Run through CTest (python.bindings) or directly:

    PYTHONPATH=<build>/cognitive-engine python -m unittest discover -s cognitive-engine/tests/python -v
"""

import runpy
import threading
import unittest
from pathlib import Path

import cognitive_engine as ce

EXAMPLE = Path(__file__).resolve().parents[2] / "examples" / "basic_usage.py"


def signal(kind, value, source="test"):
    return ce.MotivationSignal(type=kind, value=value, source_module=source)


class SignalConstruction(unittest.TestCase):
    def test_keyword_constructor(self):
        s = ce.MotivationSignal(type=ce.SignalType.NOVELTY, value=0.4, source_module="perception")
        self.assertEqual(s.type, ce.SignalType.NOVELTY)
        self.assertAlmostEqual(s.value, 0.4)
        self.assertEqual(s.source_module, "perception")

    def test_signal_has_no_weight_attribute(self):
        self.assertFalse(hasattr(signal(ce.SignalType.NOVELTY, 0.1), "weight"))

    def test_enum_is_not_exported_into_module_namespace(self):
        self.assertFalse(hasattr(ce, "NOVELTY"))


class EngineBehaviour(unittest.TestCase):
    def test_submit_and_process(self):
        e = ce.CognitiveEngine()
        e.initialize("0.1.0")
        self.assertTrue(e.submit_to_workspace(1, "low", "t", [signal(ce.SignalType.NOVELTY, 0.1)]))
        self.assertTrue(e.submit_to_workspace(2, "high", "t", [signal(ce.SignalType.PREDICTION_ERROR, 0.9)]))
        item = e.process_next()
        self.assertEqual(item.id, 2)
        self.assertAlmostEqual(item.priority_score, 0.27)
        self.assertGreaterEqual(item.age_ms, 0.0)
        self.assertEqual(e.get_self_model().runtime_status, "RUNNING v0.1.0")

    def test_empty_workspace_returns_none(self):
        self.assertIsNone(ce.CognitiveEngine().process_next())

    def test_invalid_signal_raises_value_error(self):
        e = ce.CognitiveEngine()
        with self.assertRaises(ValueError):
            e.submit_to_workspace(1, "x", "t", [signal(ce.SignalType.NOVELTY, 1.5)])
        with self.assertRaises(ValueError):
            e.submit_to_workspace(1, "x", "t", [signal(ce.SignalType.NOVELTY, float("nan"))])
        self.assertEqual(e.workspace_pending(), 0)

    def test_invalid_confidence_raises_and_state_unchanged(self):
        e = ce.CognitiveEngine()
        e.update_self_model("focus", 0.5, "ok")
        with self.assertRaises(ValueError):
            e.update_self_model("other", 2.0, "bad")
        state = e.get_self_model()
        self.assertEqual(state.current_focus, "focus")
        self.assertEqual(state.version, 1)

    def test_config_controls_capacity(self):
        cfg = ce.EngineConfig(workspace=ce.WorkspaceConfig(max_capacity=1, max_item_age_ms=60000),
                              audit_capacity=50)
        e = ce.CognitiveEngine(cfg)
        self.assertTrue(e.submit_to_workspace(1, "a", "t", [signal(ce.SignalType.NOVELTY, 0.5)]))
        self.assertFalse(e.submit_to_workspace(2, "b", "t", [signal(ce.SignalType.NOVELTY, 0.1)]))
        self.assertEqual(e.workspace_pending(), 1)

    def test_invalid_config_raises(self):
        with self.assertRaises(ValueError):
            ce.CognitiveEngine(ce.EngineConfig(workspace=ce.WorkspaceConfig(max_capacity=0)))

    def test_attention_weights_roundtrip_and_validation(self):
        e = ce.CognitiveEngine()
        e.set_attention_weight(ce.SignalType.NOVELTY, 0.5)
        self.assertAlmostEqual(e.attention_weight(ce.SignalType.NOVELTY), 0.5)
        with self.assertRaises(ValueError):
            e.set_attention_weight(ce.SignalType.NOVELTY, -1.0)

    def test_audit_trail_names_the_submitted_item(self):
        e = ce.CognitiveEngine()
        e.submit_to_workspace(1, "a", "t", [signal(ce.SignalType.PREDICTION_ERROR, 0.9)])
        e.submit_to_workspace(2, "b", "t", [signal(ce.SignalType.NOVELTY, 0.1)])
        submits = [r for r in e.get_audit_trail(10) if r.action == "Submit"]
        self.assertEqual(len(submits), 2)
        self.assertIn("item#1", submits[0].details)
        self.assertIn("item#2", submits[1].details)

    def test_threads_can_use_the_engine_concurrently(self):
        e = ce.CognitiveEngine()
        errors = []

        def worker(base):
            try:
                for i in range(500):
                    e.submit_to_workspace(base + i, "c", "s", [signal(ce.SignalType.NOVELTY, 0.5)])
                    e.process_next()
                    e.update_self_model("f", 0.5, "r")
            except Exception as exc:  # pragma: no cover - failure path
                errors.append(exc)

        threads = [threading.Thread(target=worker, args=(n * 10000,)) for n in range(4)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        self.assertEqual(errors, [])
        self.assertEqual(e.get_self_model().version, 4 * 500)


class Example(unittest.TestCase):
    def test_example_script_runs(self):
        runpy.run_path(str(EXAMPLE), run_name="__main__")


if __name__ == "__main__":
    unittest.main()
