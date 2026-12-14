# preferans.de études: initial four fixtures

Source index https://preferans.de/etude (72 numbered entries at inspection).
Read direct image links from the individual pages. Do not mix in extra
problems embedded in comments. Store card data and factual annotations,
not copies of the photographs or long discussion texts.

## Sources and interpretation

001 https://preferans.de/001 — seven-card heart-trump endgame, South
declarer, West leads. Photo yaro-1.jpg. W/E/S. All seven defender tricks
possible by either club lead. Independent exhaustive search confirmed
every opening value. Forum final answer likewise gives seven.

002 https://preferans.de/002 — Lasker misere, North declarer (top of
photo), West leads, clockwise W/N/E. Photo etud-2_1.jpg. SQ SK dead.
Maximin two penalty tricks, not three. Forum discussion corrects its
initial claim of three with a heart discard on the fourth diamond.
Every diamond and CK guarantees two; other leads zero. These root
values do not by themselves establish every branch in the discussion.

003 https://preferans.de/003 — Arkady Kaplun, South 7 clubs, South leads.
Photo yaro-3.jpg. W/E/S, S8 S7 dead. Only CK/CQ make seven. DA gets six
against best defence, as discussed on source page; DQ gets five.

004 https://preferans.de/004 — East misere, West leads. Photo yaro-4_0.jpg.
W/E/S, CA CK dead. All ten leads have minimax zero penalty. Source
solution also identifies a mirroring-discard escape.

## Local reference measurements
Native v0.1.1 source archive, g++ -O3, 101 evaluations of all legal
opening alternatives after initialization. Median/p95 in ms:
001 3.67936 / 7.96849
002 10.7271 / 13.2636
003 16.5858 / 24.5745
004 12.9385 / 15.0381
Only 001 checked by independent exhaustive recursion in this local run.
Other values agree with the corrected published outcomes and are
reference regression expectations, not independent exhaustive proofs.

New fixture compares current integrated and uncached paths against
all 37 move values; run both with and without packed assets.
101 trials of integrated evaluation with assets; reset root cache
and previous contract context for each trial, load assets before timing.
No claim about imperfect-information performance or physical-phone latency.
No new production policy. Raspas problems require separate objective.
