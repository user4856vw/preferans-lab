# 0.4.2 — three competitive profiles and statistics

Scope: three-player local competition, restricted Sochi/Rostov/Leningrad
profiles. Select convention at the main-menu entry to the competitive
table. Each has an independent session and ledger; the existing Sochi
snapshot remains compatible. The convention and start-of-deal mountain
are persisted so that reopening an already settled Leningrad all-pass
cannot apply a zero-trick credit twice or calculate it against a different
mountain. The old practice table and playing policies are unchanged.

## Rules

Sources: https://preferans.games/rostov/rules/ ;
https://preferans.games/leningrad/rules/ ;
https://pro.smartpref.pro/knowledge/scores-rec ;
https://populsar.com/rules/leningrad .

Contract price p=2*(level-5). All profiles award p in pool for a made
ordinary contract, 10 for clean misere. Leningrad doubles declarer
undertrick penalties and trick whists, not pool awards. Misere penalty
10 per trick for Sochi/Rostov, 20 Leningrad. Whist liability p in Sochi,
p/2 in Rostov and p in Leningrad (half of doubled stake). Chosen base
profile uses half responsibility even on nine, consistent with the
preferans.games tables; clubs differ on nine. Rostov consolation is 10
whists per declarer undertrick to each defender; Leningrad 2p, Sochi p.
When declarer fails against one whister, Rostov/Leningrad split combined
defence earnings equally (gentleman whist). Otherwise existing
individual/sole-whister allocation and obligation rules retained.

Rostov all-pass: no exposed kitty or kitty-suit restriction; every trick
winner leads next, 5 whists per losing player's trick to minimum-trick
player(s), tied winners split. With 10 tricks and two tied minima the
loser's count is even, so integer arithmetic is exact. Zero tricks
awards one pool point, no mountain charge or progression. No exit floor.

Leningrad all-pass: retain existing first-two kitty-suit convention.
Mountain price 2/4/6 for successive all-pass deals, capped at 6. No
amnesty. Zero tricks credits the mountain up to its balance, remainder
goes to pool at face value (explicit chosen convention). Minimum ordinary
opening bid 6/7/8 by streak; a first-word misere is still allowed.
A successfully completed ordinary contract resets streak, failure or
misere does not. This is a declared simplified exit profile, not a
claim that every club's exit exceptions are implemented. Sochi retains
its original fixed-price all-pass profile.

Not implemented: pool target/closure/help/final monetary settlement,
ordinary open whist, half-whist/return-whist, Rostov kitty bonus/refusal,
special nine/ten checking, Stalingrad, without-three, alternative
amnesty/progression/exit switches, four-player variants. Existing
restricted defence and provisional bidding/raspas bot remain. These
limitations must not be hidden by calling a profile complete.
Rules are data/state, not changes to DD search.

## GUI and statistics

Profile name in table header/score sheet; menu selector, independent
session storage, adaptive contract-grid cell height for short landscape,
single-line auto-sized title/status, selectable manual trick display
350/850/1500 ms (existing 850 ms retained as default), last trick winner.
New terms exposed in language editor. Statistics now report per
convention and manual/assisted/auto category: completed deals, unplayed
deals, own contracts and success, clean misere, defence/whist, raspas,
mean own tricks for actually played deals, cumulative pool/heap/net whists.
Use a stable seed+analysis ID and one stored record per settled deal;
reopen is idempotent and new pool doesn't erase lifetime results. Old
rows lacking role/contract provenance are not guessed or backfilled.
Statistics are raw ledger figures, not final settled whists. No
cross-convention skill comparison. No network play or export yet.

Native fixtures check all five ordinary prices and gentleman splits,
misere, whist liability, Rostov tied/sole winners and normal trick leads,
Leningrad all-pass credit and bidding floor. JNI fixtures verify hidden
Rostov kitty and Leningrad minimum bid; existing UI test now selects
Sochi in menu. Existing emulator failures (missing discard confirmation,
competitive settlement timeout) not claimed fixed until green rerun.
