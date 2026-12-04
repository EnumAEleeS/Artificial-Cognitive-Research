# ADR-0006: Bounded in-memory audit log

**Status:** Accepted

## Context
`AuditLog` was an unbounded `std::vector`, which conflicts with the plan's
resource-budget requirements (sections 4.9, 8). It also had no field to link a
record to the event or cycle that caused it.

## Decision
- The buffer is bounded (`audit_capacity`, default 10000). When full, the oldest
  record is discarded and counted in `dropped()`.
- Sequence ids are strictly increasing and never reused, so truncation is
  detectable. `total_recorded()` reports the lifetime count.
- Each record has an optional `correlation_id` for linking records to an
  originating event or cognitive cycle. Nothing assigns it automatically yet.

## Consequences
The log is sufficient for inspection and tests but is **not durable**: records
are lost on restart and when the buffer wraps. Durable, append-only audit
storage belongs to the persistence layer (plan section 9) and is not
implemented. Until then it must not be relied on for reproducibility or for
security auditing.
