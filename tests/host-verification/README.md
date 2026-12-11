# Preferans Lab 0.4.4 host verification

The original API 35 Robolectric and Linux JNI run verified source commit `f489670001dc61378c99d94b234d81c0dc0b3f0b`. Candidate `3aa07bc434457d2cfa108c04a1fceb31c2341cf4` contains the same application and regression source. This archive was recovered from `/workspace/scratch/preferans-044`.

## Recovered files

- `LocalTableVerification.java` is the original 322-line source containing all eight executed tests. Its SHA-256 is `8fc2c758fc1b4bb6fc62fadfcf3eeac7fed38fd06cd621a7d7b1c8a99db2308b`. [Test source](LocalTableVerification.java)
- `compile-java.sh` and `run-host.sh` are the recovered scripts with the portability changes below.
- `generated/org/preferanslab/R.java` and `BuildConfig.java` are the original generated stubs. `host-pom.xml` is the original dependency specification for Robolectric 4.16.1. The Linux JNI build uses the candidate's existing native source files, listed in the build command below.
- `evidence/` contains 15 original files. The archive includes the final eight-test and intermediate six-test host logs, Java compilation, JVM unit tests, equivalent-card and release-guard tests, native build and CTest output, detailed native baseline and candidate logs, the original Java source list, both progress JSON records, and two intermediate source diffs. The progress records keep their historical paths. [Final host log](evidence/host-final.log) · [Final progress record](evidence/progress-after.json)
- `originals.sha256` checks the byte-for-byte copies. `dependency-downloads.tsv` records exact artifact URLs, and `dependencies.sha256` records digests of the 54 compile-time and runtime artifacts used for reproduction. `prepare-dependencies.sh` is a new setup helper that downloads and checks those artifacts outside the checkout.

The machine-local `host-settings.xml` described the original Maven proxy. Supply your own external settings file with `HOST_VERIFICATION_MAVEN_SETTINGS` where needed. Downloaded tools and libraries, build outputs, signing material, and caches are excluded. The scratch directory had no standalone raw stderr files for the early failed setup invocations. The recorded Java and Robolectric setup failures are preserved in `progress-after.json`.

## Portability changes

| Script | Original SHA-256 | Changes |
|---|---|---|
| `compile-java.sh` | `1677688f0e5f30657a1d950a3a5e982acc5da4b9b348e858a6ea0e7eff096848` | Derives the checkout from the script path. Reads build, dependency, and optional Java locations from the environment. Passes filenames as quoted arguments so paths containing spaces work. Keeps the generated stub logic, source sets, compiler flags, and JAR order. |
| `run-host.sh` | `dd4903451ab430b039611efc0e4dc778c8a43dd63ff77af79ee89f018b67b789` | Reads the same configurable paths and compiles the archived test source beside the script. Removes the empty compile classpath entry. Keeps the runtime classpath order, offline SDK selection, JNI loading, and JUnit entry point. |

The portability diff reverses to both original scripts byte for byte. [Script changes](script-portability.diff)

Verify the preserved files from the checkout root.

```sh
(cd tests/host-verification && sha256sum --check originals.sha256)
```

## Reproduce from a clean checkout

Use Linux x86_64 with Bash, GNU coreutils and findutils, a full JDK 21, a C++20 compiler, CMake 3.20 or newer, Make, Python 3, Maven, curl, and unzip. The original run used OpenJDK 21.0.13+9, GCC 14.2.0, CMake 4.5.1, and Maven 3.9.9. The original Debian JNI headers came from `openjdk-21-jdk-headless 21.0.13+9-1~deb13u2 amd64`.

From a clean checkout of `review/0.4.4-host-harness` at its repository root, set a writable working directory outside the checkout. Point `JAVA_HOME` to your JDK 21 installation for both Java and the JNI headers.

```sh
export HOST_VERIFICATION_WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/preferans-044-host.XXXXXX")"
jdk="${JAVA_HOME:?Set JAVA_HOME to the JDK 21 installation}"
export HOST_VERIFICATION_JAVA="$jdk/bin/java"
bash tests/host-verification/prepare-dependencies.sh
```

The dependency directory defaults to `HOST_VERIFICATION_WORK_DIR`. Set `HOST_VERIFICATION_DEPS_DIR` to reuse a separate folder containing `downloads/`, `host-deps/`, and `host-sdk/`. Set `HOST_VERIFICATION_MAVEN` if Maven is outside `PATH`. The setup helper resolves the archived POM using Maven Dependency Plugin 3.8.1 and extracts `classes.jar` from the AARs. It downloads the Android compile jar `15-robolectric-12650502` and the instrumented runtime jar `15-robolectric-13954326-i7`. The latter is the SDK expected by Robolectric 4.16.1 for this test.

### Build Linux JNI

```sh
work="$HOST_VERIFICATION_WORK_DIR"
cmake -S . -B "$work/native" -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel 3

g++ -std=c++20 -O3 -fPIC -shared -pthread -DCONSOLE -DFINAL_RELEASE \
    -I src -I vendor/solver -I "$jdk/include" -I "$jdk/include/linux" \
    src/table_android.cpp src/competitive_android.cpp \
    src/pickup_advice_android.cpp src/device_android.cpp \
    "$work/native/libpref.a" "$work/native/libupstream.a" \
    -o "$work/libpreferans_jni.so"
```

### Compile and run the original eight tests

```sh
bash tests/host-verification/compile-java.sh
cmp "$work/generated/org/preferanslab/R.java" tests/host-verification/generated/org/preferanslab/R.java
cmp "$work/generated/org/preferanslab/BuildConfig.java" tests/host-verification/generated/org/preferanslab/BuildConfig.java
bash tests/host-verification/run-host.sh
```

The final original host run exited `0` with `OK (8 tests)`. It exercised the app through `LocalTableVerification`, a programmatic activity intent, Robolectric's API 35 runtime, and the Linux JNI library. Android instrumentation, packaged resources and assets, certificate verification, emulator upgrade, and physical-device acceptance require separate Android verification. [Original host output](evidence/host-final.log)

### Companion checks recorded in the archive

```sh
deps="${HOST_VERIFICATION_DEPS_DIR:-$work}"
ctest --test-dir "$work/native" --output-on-failure -j 3
"$HOST_VERIFICATION_JAVA" -cp "$work/classes:$deps/downloads/junit-4.13.2.jar:$deps/downloads/hamcrest-core-1.3.jar" \
    org.junit.runner.JUnitCore org.preferanslab.AnalysisBudgetTest org.preferanslab.CardOrderTest org.preferanslab.WorkerLimitsTest
"$HOST_VERIFICATION_JAVA" -cp "$work/classes" org.preferanslab.EquivalentCardsTest
PYTHONDONTWRITEBYTECODE=1 python3 tools/release_guard.py release/gates.json
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s tests -p test_release_guard.py
```

The original resource-only check used AAPT2 `8.7.3-12006047`. To match it, extract the Linux executable into your work directory and compile the resource directory.

```sh
unzip -p "$deps/downloads/aapt2.jar" aapt2 > "$work/aapt2"
chmod +x "$work/aapt2"
"$work/aapt2" compile --dir app/src/main/res -o "$work/resources.zip"
```

The original overall result was 74 passed and 0 failed. All 27 Android instrumentation methods compiled and awaited device execution. [0.4.4 implementation and verification report](../../docs/releases/0.4.4-implementation-report.md)

During recovery, a fresh dependency directory reproduced all 54 artifact digests. A fresh build directory with a space in its path reproduced both generated stubs and passed all eight archived host tests, all 50 CTest cases, the eight JVM unit tests, the standalone equivalent-card regression, and seven release-guard unit tests. The release guard also accepted the two archived progress records. These replay results are separate from the original output in `evidence/`.
