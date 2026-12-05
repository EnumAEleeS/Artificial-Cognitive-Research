# Working directions and integration rules

`main` is the single integration point. Work is organized by direction, not by
task. Each direction has one long-lived branch; tasks are commits inside it,
each with a report following plan section 13 (`docs/reports/TEMPLATE.md`).
New per-task branches are not created.

## Directions

| Direction | Branch | Scope (plan phases) |
|---|---|---|
| Engine | `dir/engine` | C++ engine and bindings; later self-model, metacognition, motivation signals, goals (ACR-04 to 07) |
| Backend and safety | `dir/backend` | FastAPI, typed contracts, LLM adapter, Permission Layer, audit (ACR-02, 08) |
| Memory | `dir/memory` | PostgreSQL, pgvector, migrations, durable audit (ACR-03) |
| Interface | `dir/interface` | Browser UI, pause and stop controls (ACR-01) |
| Research | `dir/research` | Threat model, baseline agent, experiments and reports (ACR-10) |

Backend and safety are one direction on purpose: the Permission Layer is
designed together with the call boundaries it guards.

## Integration rules

1. **Contracts first.** Event, state, goal and action contracts live in a shared
   location and change only through `main`, so directions do not drift apart.
2. **`main` stays green.** A direction merges in small slices. CI and the tests
   in `tests/integration` check compatibility between directions.
3. **Sync before merging.** A direction merges `main` into its branch before
   opening a merge, so conflicts surface early.
4. **Evidence for acceptance.** A slice is accepted on inspectable changes and
   reproducible verification, not on a statement that it is done.
5. **Decisions are recorded** in `docs/decisions/` as ADRs.

## Current baseline

`main` contains the stabilized engine (see
`docs/reports/ACR-04-STABILIZATION-01.md`). The Permission Layer, backend,
persistence and interface do not exist yet.
