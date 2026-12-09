# P0-DECLARATION-UTILITY
Approved 2026-12-09. Release-blocking strategic audit.
## Reproducer
Revision 91d45eaf806f98a9e57d9b383e6476c7ffcb46f0, Sochi deal 8, actor 0, leader 2, auction pass/6S/pass. Twelve mask 1080253702, confirmed discard 6, allowed bids 67076095, seed signed -4799702211123219716. Heart histogram at eight worlds [0,0,0,0,0,0,0,1,6,1,0]. Observed recommendation bid 3 (6H); bid 8 (7H) has identical observed completion count. Actual subsequent play is not an input. Do not expose hidden hands to advisor.
## Gates
1. Freeze reproducer, test old comparator and new decision with independently computed settlement fixtures.
2. Inventory callers and all decision criteria: auction/pass, discard, declaration, defence/whist, ordinary play, misere, raspas, fallback and auto modes. Record source locations, objective, information boundary, counterexamples and tests. Search duplicated policies, stale decisions, fixed floors, tie breaks, risk-only and mean-only objectives.
3. Shared native valuation for human and bot; no divergent Java ranking. Explicit policy version and deterministic ties. No merely reversed level comparator.
4. Use actual convention settlement and ledger context, model defender choices, penalties and whists. Distinguish expected financial value from risk preference; validate all supported profiles independently.
5. Progressive matched samples, reuse distributions across levels; budget CPU, memory, cancellation and latency. Start with existing 8/32/128 checkpoints; larger offline studies only justified and bounded. Report sample count and uncertainty.
6. Double-dummy values are optimistic proxies, not calibrated success probabilities. Compare actor-local play and out-of-sample outcomes; avoid hidden-card leakage and selection bias.
7. Native and Android integration regression; paired bot/human decisions on identical public input, metamorphic hidden-world invariance, legal choices, stronger-holding and dominance counterexamples where assumptions apply. Verify actual logs and build provenance.
8. User agency: show recommendation, risk and financial alternatives with progressive disclosure; never silently declare. Explain provisional status and model limitations.
## Acceptance
No release-ready claim until all gates have evidence. Preserve previous P0-G/P0-S/P1-P6, upgrade signing/data preservation, and existing tests. No production changes solely to make the reproducer pass. Maintain audit inventory and unresolved limitations. Bounded experiments, no redundant CI runs. Coordinate with existing integration automation.
