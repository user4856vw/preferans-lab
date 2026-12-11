# Release engineering gates
Run from repository root: python3 tools/release_guard.py release/gates.json
Run regression: python3 -m unittest discover -s tests -p test_release_guard.py
For each iteration record previous and current JSON and run the guard with both paths after gates.json.
G0 implementation: source and regression changes.
G1 readiness: source review, version and signing configuration; no APK-dependent evidence.
G2 build: authorized compilation and signed artifact.
G3 artifact: exact APK certificate, emulator and upgrade/data preservation evidence.
G4 device: physical acceptance.
Never require downstream evidence at an earlier gate. No unsupported PASS claims.
A stalled iteration requires a patch or concrete remediation record; repeated blockers require a changed approach.
Keep commits reachable via a safe ref, inspect workflow triggers before updating refs, use expected-head nonforce updates. No paid build without authorization.
The guard checks record structure, not authenticity; retain actual logs and verify source SHA and artifact digest.
