# Packed exact endgames and integrated solver, 0.3.3

## Purpose
Keep fixed-budget PIMC and its existing voting/zero-trick objectives unchanged.
Retain the prepared allocation sampler, exact canonical root cache, repeated
world reuse, optimized native compilation and Linux process workers. Enable
compatible internal transposition reuse and both packed exact endgame tables
in the candidate build. Adaptive sampling is not enabled. The solver still
receives only sampled hypothetical full-information positions, never the
opponents' actual concealed cards.

## Combinatorial address
At a complete-trick boundary, normalize declarer to seat 0 and preserve the
cyclic order of the other seats. Encode each suit's surviving ranks as a word
of owners 0,1,2 terminated by 3. Sort side suits (all four at no-trump and
misere). Retain physical trump as the first suit for trump contracts.

For d cards per player, there are 3d rank slots. A length composition
(l0,l1,l2,l3), with each li <= 8 and sum 3d, is identified by the first
three lengths. Concatenate the four ownership words. The positions of
owner 0 form a d-subset S0 of 3d; remove those slots, then owner 1 forms
a d-subset S1 of 2d. Owner 2 is the complement.

For sorted zero-based subset elements p1<...<pd, colex rank is
sum(C(pj,j), j=1..d). It maps d-subsets bijectively to [0,C(n,d)).
The balanced owner word has rank
rank(S0)*C(2d,d)+rank(S1). Therefore a raw position has address
composition_index*C(3d,d)*C(2d,d)+word_rank.
A bitmap for trump and a bitmap shared by NT/misere eliminate noncanonical
addresses. Prefix population counts plus the current word's popcount give
the dense rank. Each canonical trump position has three leader values;
each NT/misere position has six (three per objective). Each value uses
three bits. No truncated keys, probabilistic hashes or stored suit-key
records. A predecoded suit-word array and small combinadic-rank table
reduce lookup overhead.

For d=4, C(12,4)*C(8,4)=34,650 balanced words; 375 length compositions
give 12,993,750 possible raw addresses. Two bitmaps need about 3.25 MB,
and the previously measured 10,559,952 values need about 3.96 MB.
Thus the predicted serialized size is approximately 7.21 MB (6.88 MiB),
versus 190,079,152 bytes for PREFEG01. Actual size and timing are
reported by CI; rank prefixes and decode arrays consume additional RAM.

## Format and activation
PREFPK01: magic, little-endian uint32 depth and address-universe size,
then for trump and NT/misere: canonical position count, uint64 bitmap
words, and packed 3-bit values (rounded up to a byte). End with little-endian
uint64 FNV-1a checksum of the payload. This is corruption detection, not
cryptographic authentication. The reader limits allocation, checks format,
counts, bounds, padding, checksum and depth. No external download at runtime.
The APK build depends on successful generator and validation jobs. Both
assets load on a background application thread; absent/corrupt local-build
assets log a diagnostic and leave the exact recursive solver available.
Headless binaries can load both assets by setting PREFERANS_ENDGAME_DIR
to the directory containing endgame3.bin and endgame4.bin. The generated
files are included in the CI headless artifact. Linux workers inherit
read-only tables via fork, with private mutable solver state.

## Recursive search integration
At a complete-trick search node, try the existing compatible internal
transposition entry first. For depth 3 or 4, probe the corresponding
packed table; convert exact remaining declarer tricks to the vendor
signed side-to-lead evaluation, record an exact hash entry and return.
If unavailable, continue ordinary search. No lookup during a partial
trick until recursion completes it. Internal reuse retains the previous
conservative condition: same physical trump, declarer and misere objective.
The uncached reference API still resets the generation and disables all
table probes. Packed tables use no hidden game information.

## Validation gate
1. Generate original canonical table values using uncached solver.
2. Check every packed lookup against the old record representation.
3. Serialize, read back, and compare every entry again.
4. Independently exhaustively solve every three-card canonical entry.
5. For every four-card entry, enumerate one complete legal trick using
   a separate bitmask recurrence and the independently checked 3-card
   table as continuation. Use min/max based on role and objective.
   This validates all four-card values by backward induction, not merely
   agreement of two encodings of the same upstream result.
6. Reject corrupted, truncated and wrong-format files.
7. Compare combined production path against uncached solver on random
   2–10-card positions, full and partial tricks, all six contract modes,
   forward and shuffled orders; require hits and zero missing valid nodes.
8. Compare actual paired headless JSON and CSV with and without assets;
   benchmark TT alone versus TT plus packed lookup on identical roots.

Measured performance can be worse if lookup overhead dominates the
remaining search; evaluate it separately from correctness. No claim
of device acceleration before timing on the phone. The tests do not
prove all possible larger positions, nor actual playing strength beyond
the preserved fixed-budget policy.

## Android UI
Use the SDK manager discovery path already working in the APK workflow,
test with API 35, capture screenshots and logcat. Verify both bundled
tables loaded, visible contract controls and representative equal
geometry, diamond contract, misere, talon/discard, full automatic play and
history. Replace unexplained immersive flag literal with named APIs and
reserve system-bar/display-cutout insets; reserve vertical space between
opponent hands and played cards. These are targeted fixes, not a full
GUI redesign or implementation of competitive bidding/scoring.

## Reproduction
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
build/packed-study endgames
PREFERANS_ENDGAME_DIR="$PWD/endgames" build/preferans-misere -d 100 -c 6 -n 32 -w auto
# For a local Android build, copy the validated files:
mkdir -p app/src/main/assets
cp endgames/*.bin app/src/main/assets/
gradle :app:assembleDebug
```
