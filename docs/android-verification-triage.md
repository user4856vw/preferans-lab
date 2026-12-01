# Android verification triage, 2026-12-01

Resource-discovery workflow 46602976305 failed in the combined emulator
test step, not in resource discovery. Latest matching failure 46610863776,
job 142515439741: XML report records five tests, two failures. Resource
discovery passed in 0.063 seconds, competitive information boundary
passed in 0.15 seconds, profile information boundary passed in 0.007 seconds.
Practice UI test failed at line 115 after tapping 7 diamonds (missing
discard confirmation); competitive UI test timed out awaiting settlement.
Logcat records a leaked contract dialog on teardown. No proof yet that
the leaked dialog caused either failure. Evidence transfer also failed:
adb pull found no external app proof directory, so no screenshots or
hierarchies were available in the downloaded artifact (15469305919).

Changes: resource probe gets a separate instrumentation execution, XML
and exit code; both failures still fail the combined workflow. Report
actual probe values and autoplay resource-pressure events in logcat.
No changes to WorkerLimits, caps, thermal thresholds, or sampling.
Give contract grid an explicit resource ID; scope scroll/cell lookup to
the dialog, never scroll arbitrary system windows. Assert that the
dialog closed after selection. Use 40dp equal-sized cells, scroll only
when required. Dismiss live contract dialog on activity destruction.
Capture test screenshots and accessibility hierarchy, including failures,
copy to shell-owned temporary directory while app is installed, then
retrieve from host. Tests still require successful settlement, replay
and idempotent restored ledger; no skipped assertions or timeout increase.

This is a candidate correction and diagnostics increment. Device
resource discovery passing on an emulator verifies API/JNI availability
and the serial gate, not real thermal regulation on physical hardware.
The two UI failures require fresh test results before claiming a fix.
