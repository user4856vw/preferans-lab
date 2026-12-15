# WP10-R01 and WP10-R02 persistence contract

## Retirement

The authoritative data for each convention remains its existing competitive preferences store. Its active `state` keeps the supported v1/v2 session schema. The new `session-lifecycle.v1` key distinguishes a committed close from a missing active snapshot. A fresh game after a close writes the new state with an active marker. Opening a session never selects a retired record as playable state.

Close and reset compare the saved state with the state held by the opening table. The indexed projection is preflighted from the validated committed ledger. A reset prepares and validates the fresh first-auction model before changing the current table. One preferences commit removes or replaces `state`, writes the lifecycle marker and preserves the unclassified settlement rows when present. The screen adopts the change after a successful commit.

Each retirement carries a convention, operation, pool transition UUID, source snapshot SHA-256 and actual source schema version. The retained values are the original ordered ledger ordinals, contract text and settlement vectors. A pool transition identity distinguishes separate retirements even when the legacy rows and their provenance bytes match. No per-deal identity, assistance classification or replay is inferred. The source hash identifies the committed snapshot at retirement. A v1 snapshot already restored by the application may therefore have v2 retirement provenance. The digest on the receipt protects consistency and accidental corruption. It carries no authentication claim.

The statistics reader takes a consistent copy of the active store and retained records. Active and retired unclassified counts remain separate from identified totals. The sum of active and retired rows is conserved across successful retirement and repeat recovery. If a retirement record is unreadable, its bytes remain in place and the report marks the missing history. Previously retained records remain separate from the active snapshot, including after an explicitly confirmed recovery from an unreadable active game. The existing active snapshot compatibility and fair-play boundaries remain in force.

## Failure and ordering

The identified index can commit before the convention-store edit. Until the latter commits, the old active snapshot remains authoritative. Its identified rows and the index meet on the existing stable key, so interruption at the boundary contributes each identified settlement once. A failed or contradictory index write aborts close or reset before the active snapshot and legacy history are retired.

Android preferences can publish an in-memory value before reporting a failed disk commit. Writers take the same lock used to copy statistics sources. An unconfirmed write restores the exact touched values through a compensating editor and returns failure to the table. The existing UI, model and decisions remain usable. Corrective tests exercise a real file obstruction in the host Android framework, and an injected lost acknowledgement after a real commit followed by a successful compensation. Errors in the compensating commit are reported. This protocol relies on Android's preference-file backup and atomic write behavior. The local evidence covers the exercised write and interruption conditions. Device filesystem behavior and persistence across power loss remain outside the host result.

The process-kill control recognizes a completed identified-index write before the session edit, and a completed convention-store write before the live table adopts it. It copies only the disposable host fixture's committed XML at those boundaries and reopens those bytes in fresh JVMs. The retained review evidence includes the file digests, exit records and repeat-recovery digests.

## Index transaction

The indexer validates all rows against both the existing values and the staged values before constructing a write. Byte-identical duplicates collapse. A conflicting key cannot publish either its selected value or an unrelated row in that batch. The snapshot decoder independently rejects duplicated IDs on the normal restoration path. The ordinary settlement save indexes one row at a time. The closer and repair path both use the same validated batch contract.
