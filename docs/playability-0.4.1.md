# Playability increment 0.4.1

Persistent competitive session: one versioned JSON snapshot contains the
deal/analysis seeds, initial leader, public auction/defence/play histories,
human discard and selection, exposure convention, settlement flag, cumulative
pool/mountain/directed whists, and per-round ledger entries. Commit after
successful state transition and on pause. Native replay validates restored
state; unreadable data is preserved until user explicitly starts a new pool.
Returning to a completed hand must not add its score a second time.
Auto is not restarted on resume; pending UI callbacks are invalidated.
The exact solver is unchanged. Pending native calculation may finish on the
existing single worker, but its stale result is ignored.

Score dialog: three-player totals, net directed whists, who owes whom,
and chronological per-deal pool/mountain changes; quick own-score display.
Explicit confirmed new pool. These are accumulated ledger entries under
the restricted existing Sochi-style profile, not final settlement or pool
closure. Full rule variants remain outstanding. Practice table remains
separate. New text keys exposed in the existing editable language settings.
No durable replay of historical deals yet; score history is not a full
historical game archive. Local storage only, no network synchronization.
Snapshot assumes the same deterministic deal generator across versions.

Tests: existing competitive round followed by closing/reopening the table,
assert saved score/history/settled flag unchanged; score sheet screenshots.
Additional failure screenshot and UI hierarchy for settlement timeout.
Previous UI workflow reached instrumentation but failed two tests:
discard confirmation not found and competitive settlement timeout.
This increment does not claim those failures are resolved until rerun.
