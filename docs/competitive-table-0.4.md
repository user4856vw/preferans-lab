# Competitive table candidate 0.4.0

## Scope and convention
The main table is now competitive (human seat 0, two local AI opponents).
The separate practice table preserves the free-choice training/rewind workflow.
Three-player Sochi-style profile: 6S,6C,6D,6H,6NT ... 8NT, misere, 9S ... 10NT.
Sequential ordinary bids, senior-hand equal bid ("здесь"), pass irreversible,
misere first word only and overcalled by nine. Misere without talon not enabled.
The auction winner sees the public talon, discards privately, and declares
at or above their bid; misere cannot be substituted after ordinary bidding.
Two opponents decide whist/pass, both pass settles without play. Ordinary
defence is closed, including one-whist games; all three play their own hands.
Misere uses the previous traditional exposure rule and zero-policy declarer.
All pass leads to independent three-way raspas (first two talon suits, first
three leads by first hand, no trump). Fixed one-point raspas, zero gets one
pool point; no escalation or exit restrictions. If no card matches the
talon suit, first-played suit determines the trick (explicit fallback).
Responsible non-gentlemanly whist ledger; pool, mountain, directed whists and
consolation per deal. No half-whist, return-whist, open ordinary defence,
"without three", forced ten check, session pool closure or final monetary
settlement. This is a declared restricted profile, not a complete code of
all Sochi conventions. Session ledger is in-memory only. Sources:
https://preferans.games/rules/ and https://preferans.games/sochi/rules/ ;
https://www.pocketpref.ru/pref/rules/rules.phtml?part_num=3.7 .

## Architecture and information boundary
Native auction replay validates all calls and chooses permissible actions.
JNI reconstructs the seeded deal and public histories. UI receives only
the human hand, publicly revealed talon and legitimately exposed defenders;
opponent discard and unexposed declarer holding never returned.
The bid bot receives ONLY its own ten cards and public auction state;
heuristic uses honor weights A=4,K=3,Q=2,J=1, bonus 2 per trump beyond 2,
threshold 19+4*(level-6), misere gaps <=11. These are provisional,
not calibrated decisions. Bot discard uses 66 alternatives, simple
strength (ordinary) or rank gaps (misere). Whist thresholds 11/8/5 by
contract level. Raspas bot is a simple legal-card risk heuristic, not
a solver of the independent three-player objective. No substitution of
misere minimax for raspas. Existing fixed-budget native PIMC policy remains
for ordinary/misere moves; no adaptive sampling or new inference default.

## UI and verification
Russian-first separate table modes, per-seat bid/role display, legal
contract cells, active-player indication, card backs for the talon, felt
gradient, width-dependent side panel, visible discard, whist/pass,
settlement and cumulative score dialog. Existing custom sorting, hints and
Auto remain. Competitive rewind disabled to prevent duplicate ledger and
hindsight; practice replay remains. Fix WindowInsetsController access:
initialize decor, obtain controller from attached root, retain cutout
padding. Native rule fixtures (rotation, equal bidding, misere, all-pass,
settlement, 1000 seeded auctions), JNI hidden-information fixtures and
emulator actual-play screenshots added. Visual parity and touchscreen
quality still require real device inspection. Session ledger and game state
do not survive app restart. No native solver parallelism changed.

## Literature-derived problem suite
Use docs/literature-problems.md for reproducible problem transcription.
The native position CLI evaluates the same engine as the app and reports
legal alternatives, DD values, and timings. Keep source answers separate
from input so testing is blind. Do not equate exact DD values with
imperfect-information optimal play or emulator timing with phone timing.
