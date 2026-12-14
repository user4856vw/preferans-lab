# OTK-SIV-ARCHIVE-003 — unchanged-candidate execution

The unchanged candidate `19ec48086380358c2f767179fc9e5f70780184ff` with tree `b6f60e098f04b4ffcc1c1d22d534b4b6ae54e079` built successfully from a clean detached checkout. The exact reviewer source at `f70f3951549dcda4b9b2a3c13cb88ae0be29c6e5` and blob `a10b38a5f254f87fa4d5800f8ed8ee9127819b63` compiled into a separate classes directory using the verified offline cache. Execution in the implementation-controlled Cloud returned exit 1. All five inventoried methods ran and failed on the intended assertions. [Commands and outcomes](BASELINE.json) · [Raw test output](raw/probe.stdout) · [Raw stderr](raw/probe.stderr)

| Finding | Actual failures |
|---|---|
| SIV-R03 | Publication accepted a trick before any action. Recovery accepted a resealed terminal result that contradicted the saved play. |
| SIV-R04 | Recovery ignored a published partial attempt outside the checkpoint inventory. |
| SIV-R05 | Publication accepted decreasing counters. Recovery accepted a checkpoint whose elapsed and CPU counters were below the committed result. |

The probe models logically inconsistent writer output. The resealed fixture tests semantic validation independently of the checksum. These results precede any archive correction. The WP8–WP9 acceptance decision remains open. [Reviewer request](https://github.com/user4856vw/preferans-lab/issues/4#issuecomment-7715759027) · [Evidence seal](SHA256SUMS)
