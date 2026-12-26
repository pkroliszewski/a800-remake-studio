# Session core

The core tracks sessions, rejects stale observations and selects one of two resources using a byte lookup table. Tests distinguish a valid zero from a missing observation or an event left over from an earlier session. The core is independent of SDL and Python. See the [frame lifecycle](../docs/architecture.md).
