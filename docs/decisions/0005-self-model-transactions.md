# ADR-0005: Transactional self-model updates

**Status:** Accepted

## Context
`SelfModel::update` ran the caller's modifier directly on the live state. If the
modifier threw, the state kept partial changes while the version stayed
unchanged, so the state and its version disagreed. Plan section 7 (Level A)
requires validation, atomic writes and recovery from interrupted operations.

## Decision
- The modifier runs on a private copy. The copy is validated (`confidence_level`
  finite and within [0, 1]) and then swapped in with `version + 1` under the
  write lock. On any failure the live state and version are unchanged, a
  `StateUpdateFailed` audit record is written, and the exception propagates.
- `version` and `last_updated` are owned by `SelfModel`; changes a modifier
  makes to them are overwritten.
- The modifier runs while the write lock is held and must not call back into
  the same `SelfModel`.
- Reads (`get_snapshot`) take a shared lock and return a copy; they are not
  lock-free.

## Consequences
Strong exception guarantee, with tests covering throwing modifiers, invalid
values and concurrent updates (final version equals the number of updates).
The self-model remains an operational data structure; it does not establish
subjective self-awareness (plan 4.3).
