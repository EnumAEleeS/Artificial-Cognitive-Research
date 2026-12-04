# ADR-0002: Global Workspace ordering, capacity and expiry

**Status:** Accepted

## Context
The first implementation used `std::priority_queue`. Review and tests showed:
expiry was only checked on the top element, so stale low-priority items stayed
forever; a full workspace silently rejected every new item although a comment
promised eviction of the lowest; and the `Submit` audit record described the
queue top instead of the submitted item.

## Decision
- Storage is an ordered map keyed by (priority descending, submission order).
  Selection takes the highest priority; equal priorities are served FIFO.
- **Capacity:** when full, a new item replaces the lowest-priority item only if
  its priority is strictly greater; otherwise it is rejected. Both outcomes are
  audited (`Evict reason=capacity`, `Reject`).
- **Expiry:** every item older than `max_item_age` is evicted wherever it sits.
  The sweep runs on `submit`, `select_top` and `evict_expired`, costs O(n) and
  n is bounded by `max_capacity`. `pending_count()` does not mutate.
- Priorities must be finite and within [0, 1]; invalid input throws
  `std::invalid_argument`. Invalid configuration (zero capacity, non-positive
  age) throws at construction.
- `Config` is a namespace-scope struct (`GlobalWorkspaceConfig`) aliased as
  `GlobalWorkspace::Config`; the nested definition did not compile as a default
  argument on GCC 13 and clang 18.

## Consequences
Behavior is deterministic and covered by tests. If profiling later shows the
O(n) sweep matters, a second index by timestamp can replace it without changing
the contract. This is still a bounded priority store: integration and
broadcast to other modules (plan 4.1) remain to be designed.
