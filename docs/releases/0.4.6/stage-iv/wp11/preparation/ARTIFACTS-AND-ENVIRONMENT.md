# Artifact identities and execution environment

| Input | Observation |
| --- | --- |
| Approved specification | `c4914adc129b7557c0fe7560dffd2a5c4e7ae522`, unchanged specification content at the preparation checkout |
| Accepted WP10 starting checkpoint | `91aab1b605b221c92c242e310761491528819fe8`, tree `537da93771645829b5e4c8cbb2d34ef771c637cd`. Its direct parent is `44ffadc1e81047adb1861de376a842869851b926`. |
| WP11-A tested source | `db96bb2a084e715afbe1a263c5b78fd7e8993c95`, tree `de8b5075ad33b622888d0a1ee076baaa5e0d2a7d` |
| Delivered 0.4.5 source | `91523be027d004b8accd575ba91a1eac2cd285af`, tree `393e3eb7f703d807367f727854f4203743f8ea03` and evidence `6694fe245105863788656d4433147c3ab4620192` |
| Delivered 0.4.5 package | `org.preferanslab`, 0.4.5, versionCode 12, 9,000,068 bytes, debuggable, min API 26, target API 35, arm64-v8a and x86_64 |
| Delivered 0.4.5 APK SHA-256 | `ffd8c95981cc098ff0ade734ab22583505eaad1d0379dc19b21d67d8f30583ca` |
| Delivered 0.4.5 download ZIP SHA-256 | `ea5541a9183e08ab1b7f2c2635de7720af3dd99196e2b3c5d5f16d09b3e03fd0`, artifact 16678323715 from run 49115557875 |
| Permanent signing certificate SHA-256 | `AC:5C:F8:EC:DF:5E:60:78:E1:C3:62:87:39:F2:26:8A:59:D4:47:29:82:35:E9:C4:10:20:0F:A3:2B:C0:DB:E0` |
| 0.4.6 candidate APK and instrumentation APK | Outstanding. The pinned checkout still declares 0.4.5/12. The proposed release allocation is 0.4.6/13, subject to the release owner checking for another reservation and approving the version-only change at the next gate. No published release or version tag was observed through the checked repository endpoints. |
| Original REL/FI migration inputs | 0.4.3/10, artifact 16493277044, `8366f8c133fc08748f39a022684f380e13257c6f55e33bdce68e34051e7cddbf`. 0.4.4/11, artifact 16566287722, `8a0fd024ab4149239bc4ce496918b0e7753e982dbcdddd3cd86895ba87916c71`. These retain the frozen MIG contract. |

The retained predecessor bytes passed `apksigner verify --verbose --print-certs` and `aapt dump badging` with cached build-tools 35.0.0. The certificate matches the repository pin. The GitHub artifact metadata identified the predecessor source and ZIP digest and reported the APK artifact unexpired through 2027-03-13 13:29:17 UTC. The independent reviewer can retrieve it with their repository access. [Predecessor proof](raw/intake/predecessor-verified.json) · [Signature output](raw/intake/predecessor-signature.log) · [Provider artifact record](raw/intake/predecessor-github-artifacts.json) · [Download from the original run](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875/artifacts/16678323715)

## Observed resources

The Cloud workspace has Linux x86_64, Debian 13, JDK 21, GCC 14.2, CMake 4.2.3, a two-CPU quota and an 8 GiB cgroup memory limit. About 1.5 GiB of workspace space was available at intake. The offline host cache has 54 pinned dependency files. ADB 37.0.4 and Android build-tools 35.0.0 are present in recovered tool directories. The current task has no reserved device serial, no full configured SDK, no emulator or sdkmanager on PATH, no Gradle, and no `/dev/kvm`. The available Android build-tools executed public package checks. No target installation or device execution was possible in the observed workspace. [Environment log](raw/intake/environment.txt)

The successful 0.4.5 run used a disposable accelerated API 35 x86_64 emulator at 1080 × 2400 and 420 dpi, JDK 17, Gradle 8.9, NDK 27.2.12479018 and CMake 3.22.1. It took 44 min 33 s including 1,807 s for genuine migration. It is historical workload evidence. Current runner inventory returned HTTP 403 `Resource not accessible by integration`. The reusable workflow targets `self-hosted, atomic-release, android-migration` for the migration scope with a 105-minute job limit. Availability and permissions for any current runner remain unverified. The old 0.4.5 manual workflow is scoped to the 0.4.5 integration ref. [Runner query](raw/intake/runner-access.txt) · [Historical run](https://github.com/user4856vw/preferans-lab/actions/runs/49115557875)

## Provisioning for a later authorized run

Reserve an independent emulator host with KVM, at least 4 vCPU, 12 GiB RAM and 30 GiB free disk for one serial test device. A combined builder and device host should have about 16 GiB RAM and 40 GiB free disk. Validate the SDK image, platform tools, Gradle/AGP, NDK, CMake and byte digests of the cached Maven dependencies before starting. Use JDK 17, Gradle 8.9, AGP 8.7.3, compile/target API 35, NDK 27.2.12479018 and CMake 3.22.1 as the source configuration dictates. Verify dependency and toolchain attestations through the existing strict offline check. The verified 54-file host cache is separate from the Android Gradle/SDK supply.

Use one candidate build and one candidate instrumentation build across the planned scopes. Reuse the exact bytes for each subsequently approved device profile. Use the existing per-candidate/scope claim, preserve process logs and observe the original process before treating an interface timeout as a failure. The repository has an Android device matrix budget of 5,400 seconds within the 105-minute job limit for the pinned migration evidence. The 0.4.5-only observer has its own proposed 5,400-second reservation and needs a later grant. WP10-specific device, SAF and compatibility cells require separate measured deadlines before dispatch. The combined workload is expected to take longer than the predecessor's 44-minute job because it adds a second genuine matrix, controlled failure cases and additional profiles. Those workloads have no current signed run measurements.

The proposed execution route is a reviewer-controlled host. Self-hosted runner minutes and actual charge depend on that host and its allocation. A future GitHub-hosted plan requires the actual rate, billing baseline, applicable limits and a dispatch authorization before execution. WP11-A used zero hosted runner minutes and incurred no additional expenditure.
