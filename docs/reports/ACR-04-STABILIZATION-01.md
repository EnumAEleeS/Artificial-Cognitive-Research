# ACR-04-STABILIZATION-01: Stabilize the C++ engine and establish the build/test foundation

Branch: `acr-04-stabilization`. Base: `fcbdefb`.

## Scope
Make the existing engine compile, correct the defects found in the initial
audit (`Test_Audition_ACR_Realese.md`), and add the missing build, test and
documentation foundation, without adding new cognitive modules.

Acceptance criteria:
1. The project configures and builds on GCC and clang in Release.
2. Sanitizer modes (address, thread, undefined) are separate and build.
3. Each defect from the audit has a test that fails when the defect is reintroduced.
4. The Python example runs.
5. Decisions are recorded.

## Changed files
- `CMakeLists.txt`: top-level options (`ACR_SANITIZER`, `ACR_BUILD_TESTS`, `ACR_BUILD_PYTHON`, `ACR_WERROR`); sanitizers are exclusive modes.
- `cognitive-engine/CMakeLists.txt` (new): header-only `acr_engine` target, tests, pybind11 module.
- `cognitive-engine/include/acr/{types,audit_log,self_model,attention,global_workspace,cognitive_engine}.hpp`: former `cognitive_engine.hpp`, split and corrected (see ADR-0002, 0003, 0005, 0006).
- `cognitive-engine/bindings/bindings.cpp` (moved): constructors with arguments, `WorkspaceConfig`/`EngineConfig`, GIL released around native calls, `age_ms` instead of a steady-clock timestamp, enum no longer exported into the module namespace.
- `cognitive-engine/examples/basic_usage.py`: replaces `Использование_Pyton.py` (removed).
- `cognitive-engine/tests/**`: five C++ test files, a small harness, and `tests/python/test_bindings.py`.
- `.github/workflows/ci.yml`, `.gitignore`, `README.md`, `docs/decisions/*`, `docs/reports/*`.

## Interfaces
Breaking changes for Python callers:
- `MotivationSignal` has no `weight` field; weights belong to the attention module (ADR-0003).
- `submit_to_workspace` and `update_self_model` raise `ValueError` for out-of-range or NaN input.
- Added: `CognitiveEngine(config)`, `EngineConfig`, `WorkspaceConfig`, `evict_expired()`, `set_attention_weight()`, `attention_weight()`, `audit_dropped()`, `AuditRecord.correlation_id`, `CognitiveItem.age_ms`.
- Removed: `CognitiveItem.timestamp` (a steady-clock value is meaningless outside the process).

C++: `GlobalWorkspace::submit` returns `SubmitResult`; `Config` is `GlobalWorkspaceConfig` (aliased).

## Verified
Environment: GCC 13.3, clang 18.1.3, CMake, Python 3.13, pybind11 3.1.0, Linux.
- GCC Release, `-Werror`: configure, build, `ctest` 6/6 passed (5 C++ binaries, 1 Python suite).
- clang Release, `-Werror`: 6/6 passed.
- GCC Debug with `ACR_SANITIZER=address`, `thread`, `undefined` (each its own build, Python off): 5/5 passed, no sanitizer reports.
- `ACR_SANITIZER=address,thread` is rejected at configure time.
- Test counts: audit_log 5, attention 9, self_model 6, global_workspace 11, engine 6 (C++); 13 in Python.
- Mutation check: reintroducing each of these made at least one test fail: TTL checked only at the top; `Submit` audit describing the queue top; no replacement of the lowest item on overflow; `SelfModel` mutating live state; summing repeated signals.

## Observed
- Before the change (base `fcbdefb`): GCC and clang both fail to compile `GlobalWorkspace(Config config = {}, ...)`; the default Debug configuration fails because ASan and TSan cannot be combined; the old example raises `TypeError` on `MotivationSignal(type=..., ...)`.
- After: `basic_usage.py` prints the selected item (priority 0.360), the self-model version, and an audit trail whose `Submit` record names the submitted item.

## Claimed but unverified
- The CI workflow has never run; it is untested until the branch is pushed.
- Thread-safety is supported by TSan on the concurrent tests only; no formal argument beyond that.
- The Python module was tested under the GIL being released in one process with four threads; no long-duration soak test.

## Pending
- Durable audit storage and the correlation of records to cognitive cycles (plan section 9).
- Integration and broadcast in the Global Workspace (plan 4.1); today it is a bounded priority store.
- Performance measurement; the O(n) expiry sweep is unmeasured.
- Sanitizer runs for the Python module (requires preloading the sanitizer runtime).

## Blocked
- clang with ThreadSanitizer could not be linked in the verification environment (`libclang_rt.tsan` runtime not installed). The GCC TSan run was used instead.

## Risks and limitations
- The "max per signal type" aggregation rule is a design choice (ADR-0003), not validated by experiments.
- `SelfModel::update` runs the modifier under the write lock; a modifier that re-enters the same object would deadlock (documented, not prevented).
- Item ids are not checked for uniqueness.
- Sequence of work: the plan (section 14) puts backend, contracts, storage, audit and the permission layer before this component. The engine is ahead of those; nothing here enforces permissions.
- Audit records are lost on restart and when the buffer wraps.

## Next dependencies
1. Merge or review this branch; confirm CI passes on GitHub.
2. Typed event, state, memory, goal and action contracts (plan 14, step 3).
3. FastAPI backend with health/status endpoints and the permission layer skeleton.
4. A simple baseline agent (LLM + vector memory + loop) so that integration benefits can be measured later (plan 15).
5. Threat model and evaluation-baseline documents.
