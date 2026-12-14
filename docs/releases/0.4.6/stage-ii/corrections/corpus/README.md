# Recovered Kaplun sources

The private handoff `Preferans_Lab_StageII_recovered_sources.zip` supplied with the Stage II correction contains the 25 original WebP files. Its SHA-256 is `599a33836c72089266d0e7e65b8b97dadc02d318c75dff7d16ef5b3361629312`. The independent reviewer can retrieve the same archive from the commissioning handoff and identify every original by archive member name, byte count and hash. [Handoff manifest](handoff-manifest.json)

Run `python3 tools/verify_stage_two_sources.py /path/to/Preferans_Lab_StageII_recovered_sources.zip` from the correction candidate. It checks the archive hash and exact member list, the ZIP CRCs, both embedded photo checksum manifests, and byte equality of the tracked intake manifest and oracle. The optional `--compare-drive /path/to/originals` checks each of the 23 CALC photos against the separately retrieved source copy by basename. The photographs stay in the private handoff.

The transcription uses book seats `W`, `E`, and `S` and ranks `A K Q J T 9 8 7`. The opening seat is recorded separately from the printed seat name. Published outcomes, assumptions, and diagram-derived corrections have separate fields. Scoring examples retain the book's stated conventions and context. [Structured transcription](recovered-cases.json)

| Case | Printed pages | Use in Учебный стол |
|---|---|---|
| AK-BEAUTY-006 | 172–173 | Seven-card open or actor-local practice, with two checked branches |
| AK-CALC-001 | 220–221 | Defence decision with one hand and a public talon |
| AK-CALC-002 | 221–223 | Bidding question using the second hand and retrospective results |
| AK-CALC-003 | 223–224 | Raspas decision using the first hand, talon and two recorded tricks |
| AK-CALC-004 | 225–226 | All 32 cards at pickup, with the two eventual discards unknown |
| AK-CALC-005 | 226–227 | Discard and contract decision with one twelve-card hand |
| AK-CALC-006 | 227–228 | Bidding decision with one hand and duplicate tournament outcomes |
| AK-CALC-007 | 228–229 | Talon return and accounting under stated local conventions |
| AK-CALC-008 | 229–230 | Raspas ending with one hand, known counts and two scoring alternatives |
| AK-CALC-009 | 231–232 | Verified after-discard position with a legal editorial continuation |

CALC 001–008 open as source exercises with the published holdings and decision context. Their missing cards or discards preclude a faithful replay. In CALC 009, the original text names 8♥ as the losing exit. The diagram puts 8♥ in the discard and leaves 9♥ in the defender's hand. The supplied continuation uses 9♥ and explicitly identifies unspecified intermediate cards as an editorial reconstruction.

Beauty 006 preserves the two printed occurrences of 8♦ in `printed_line`. The first playable line substitutes 9♦ at move 13. The second playable line reconstructs the author's abbreviated continuation. The candidate exact solver and the separately supplied exhaustive minimax check the root, all seven opening values, and the zero-trick finishes for East. [Independent oracle](beauty006_independent_oracle.py)

The active index is regenerated from the original 32 pinned research refs and the ten recovered transcriptions. The checker first reproduces the sealed historical inventory and library at the reviewed checkpoint. The old chapter locator resolves to the nine established AK-CALC IDs. Existing limitations elsewhere in the literature inventory remain visible. [Active index](index.json) · [Historical inventory](../../corpus.json)
