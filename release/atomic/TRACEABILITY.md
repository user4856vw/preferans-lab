# Requirement-to-test traceability

The pinned contract enumerates the mandatory verification scopes. The run inventory records observed evidence and remaining work. [Contract](contract-v1.json) · [Run inventory](evidence/acceptance-as-executed.json)

| ID | Implementation | Required scope and test identifiers |
| --- | --- | --- |
| REL-01 | [evidence.py](../../tools/release_engineering/evidence.py) | fault · FI-02, test_exact_patch_and_tree |
| REL-02 | [evidence.py](../../tools/release_engineering/evidence.py) | fault · FI-01, FI-05, test_real_runner_record; native · native-regressions |
| REL-03 | [controller.py](../../tools/release_engineering/controller.py) | fault · FI-04, FI-11, FI-15 |
| REL-04 | [checkpoint.py](../../tools/release_engineering/checkpoint.py) | fault · FI-03 |
| REL-05 | [operations.py](../../tools/release_engineering/operations.py) | fault · test_qualification_failure, FI-08 |
| REL-06 | [operations.py](../../tools/release_engineering/operations.py) | fault · FI-09; github · workflow-dispatch-and-dedup |
| REL-07 | [checkpoint.py](../../tools/release_engineering/checkpoint.py) | fault · test_authorization_and_budget, FI-10 |
| REL-08 | [dependencies.py](../../tools/release_engineering/dependencies.py) | android-dependencies · verified-android-dependencies; fault · FI-08, test_verified_cache; host-dependencies · verified-host-dependencies |
| REL-09 | [saved_session.py](../../tools/saved_session.py) | android-migration · genuine-saved-session; android-migration-fault · genuine-saved-session-rejects-loss |
| REL-10 | [artifact.py](../../tools/release_engineering/artifact.py) | android · android-regressions-and-installed-apk; fault · FI-06, FI-07; signed-apk · signed-apk-identity |
| REL-11 | [supervision.py](../../tools/release_engineering/supervision.py) | external-supervision · independent-supervision; fault · FI-12, FI-13, test_worker_signals |
| REL-12 | [checkpoint.py](../../tools/release_engineering/checkpoint.py) | fault · FI-11, test_checkpoint_validation |
| FI-01 | [evidence.py](../../tools/release_engineering/evidence.py) | fault · FI-01 |
| FI-02 | [evidence.py](../../tools/release_engineering/evidence.py) | fault · FI-02 |
| FI-03 | [checkpoint.py](../../tools/release_engineering/checkpoint.py) | fault · FI-03 |
| FI-04 | [controller.py](../../tools/release_engineering/controller.py) | fault · FI-04 |
| FI-05 | [evidence.py](../../tools/release_engineering/evidence.py) | fault · FI-05 |
| FI-06 | [artifact.py](../../tools/release_engineering/artifact.py) | fault · FI-06; signed-apk · signed-apk-identity |
| FI-07 | [artifact.py](../../tools/release_engineering/artifact.py) | fault · FI-07; signed-apk · signed-apk-unexpected-certificate |
| FI-08 | [dependencies.py](../../tools/release_engineering/dependencies.py) | fault · FI-08 |
| FI-09 | [operations.py](../../tools/release_engineering/operations.py) | fault · FI-09; github · workflow-dispatch-and-dedup |
| FI-10 | [operations.py](../../tools/release_engineering/operations.py) | fault · FI-10 |
| FI-11 | [checkpoint.py](../../tools/release_engineering/checkpoint.py) | fault · FI-11 |
| FI-12 | [supervision.py](../../tools/release_engineering/supervision.py) | external-supervision · independent-supervision; fault · FI-12 |
| FI-13 | [supervision.py](../../tools/release_engineering/supervision.py) | external-supervision · independent-supervision; fault · FI-13 |
| FI-14 | [saved_session.py](../../tools/saved_session.py) | android-migration-fault · genuine-saved-session-rejects-loss; fault · FI-14 |
| FI-15 | [controller.py](../../tools/release_engineering/controller.py) | fault · FI-15; rehearsal · local-release-rehearsal |
| FI-16 | [contract.py](../../tools/release_engineering/contract.py) | fault · FI-16 |
