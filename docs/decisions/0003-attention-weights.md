# ADR-0003: Attention module owns signal weights

**Status:** Accepted

## Context
`MotivationSignal` had a `weight` field that `compute_priority()` ignored,
while `AttentionModule` held its own weights. Two weight mechanisms existed and
only one had any effect. The plan (4.6) requires weights and selection rules to
be measurable and configurable in one place.

## Decision
- `AttentionModule` is the single owner of weights. `MotivationSignal` no
  longer has a `weight` field.
- Several signals of the same type count once, using the largest value, so
  repeating a signal cannot inflate priority.
- `priority = clamp(sum(weight[type] * max_value[type]), 0, 1)`.
- Signal values must be finite and within [0, 1]; weights must be finite and
  within [0, 1]. Violations throw `std::invalid_argument` (`ValueError` in
  Python). Weights may be changed at runtime; reads and writes are synchronized.

## Consequences
This is an API change: Python code that passed `weight=` to `MotivationSignal`
must drop it (the old example did not run in any case). The "max per type" rule
is a design choice, not the only possible one; it is recorded here so it can be
revisited with experiment data (plan section 10.2).
