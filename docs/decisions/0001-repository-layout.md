# ADR-0001: Repository layout and header split

**Status:** Accepted

## Context
The first commits placed `cognitive_engine.hpp`, `bindings.cpp` and a Python
example in the repository root, while the plan (section 12) proposes a
structure with `cognitive-engine/{include,bindings,tests}`. The single header
mixed five responsibilities.

## Decision
- Engine code lives in `cognitive-engine/` (`include/acr/`, `bindings/`,
  `tests/`, `examples/`). Include paths are `acr/<header>.hpp`.
- The header is split by responsibility: `types`, `audit_log`, `self_model`,
  `attention`, `global_workspace`, and the `cognitive_engine` facade.
- Directories for modules that do not exist yet (`backend/`, `frontend/`,
  `database/`) are **not** created. The plan states its structure is proposed,
  not implemented; empty placeholders would suggest otherwise.
- The old Python example moved to `cognitive-engine/examples/basic_usage.py`
  (ASCII name, working API).

## Consequences
Module interfaces are separable, as section 4 of the plan requires. File moves
are visible in history as renames. Anything that included `cognitive_engine.hpp`
from the root must use `acr/cognitive_engine.hpp`.
