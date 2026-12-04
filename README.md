# Artificial Cognitive Research (ACR)

A research and engineering project that investigates a modular software
architecture with persistent state, integrated information processing,
metacognitive evaluation, predictive mechanisms and bounded autonomy.

**Consciousness is treated as an open research question, not as a property or
a goal of this code.** Functional results are reported as functional results.
See [`ACR_RESEARCH_AND_DEVELOPMENT_PLAN.md`](ACR_RESEARCH_AND_DEVELOPMENT_PLAN.md).

## Status

Early prototype. The table separates what exists from what is only planned.

| Area (plan section) | State |
|---|---|
| Global Workspace (4.1) | Bounded priority store with explicit selection, eviction and expiry. No integration or broadcast yet. |
| Self-model (4.3) | Versioned, transactional state structure. |
| Attention (4.6) | Weighted priority from motivation signals. |
| Audit (2, 8) | Bounded in-memory log. Not durable. |
| Python bridge (3.1) | pybind11 module over the engine facade. |
| LLM adapter, memory, metacognition, prediction, goal formation, runtime, **permission layer**, persistence, backend, frontend | Not implemented. |

The first implemented component is the C++ engine, which the plan places in
phase ACR-04. The plan's own order (section 14) starts with backend, contracts,
storage and the permission layer; see the open items in
[`docs/reports/ACR-04-STABILIZATION-01.md`](docs/reports/ACR-04-STABILIZATION-01.md).

## Build and test

Requirements: CMake 3.18+, a C++20 compiler (GCC 13 and clang 18 are tested),
and, for the Python module, Python 3 with `pybind11`.

```sh
# Regular build with tests (C++ and Python)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -Dpybind11_DIR=$(python3 -m pybind11 --cmakedir)
cmake --build build -j
ctest --test-dir build --output-on-failure

# C++ only, no pybind11 needed
cmake -S . -B build -DACR_BUILD_PYTHON=OFF

# Sanitizers are separate build modes: address | thread | undefined
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=Debug \
      -DACR_SANITIZER=thread -DACR_BUILD_PYTHON=OFF
cmake --build build-tsan -j && ctest --test-dir build-tsan --output-on-failure
```

Example: `PYTHONPATH=build/cognitive-engine python cognitive-engine/examples/basic_usage.py`

## Layout

```
cognitive-engine/
  include/acr/   header-only engine (types, audit_log, self_model, attention,
                 global_workspace, cognitive_engine)
  bindings/      pybind11 module
  tests/         C++ tests and tests/python
  examples/      usage example
docs/decisions/  architecture decision records
docs/reports/    task reports (template: docs/reports/TEMPLATE.md)
```

Further directories from plan section 12 are created when their modules exist.

## Working agreement

Every task ends with an evidence-based report following plan section 13
(Verified / Observed / Claimed but unverified / Pending / Blocked). A task is
accepted on inspectable changes and reproducible verification, not on an
implementation agent's statement that it is done.
