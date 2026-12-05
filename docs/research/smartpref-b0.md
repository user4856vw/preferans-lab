# B0 — SmartPref 1.1.73 evidence inventory, 2026-12-05

Recovered two user-provided APK copies, byte-identical (SHA256 4838cf2519055aadb1a0e3f84bae5ea0d66f77b7121e2c7086b465f05a9db52c, 20624594 bytes). Do not redistribute APK, SWF, proprietary tables or native library in this repository. Independent ZIP/raw-DEFLATE/AMF3 inspection:

- assets/data/hands_table.deflate: 19848 -> 131123 bytes; decoded SHA256 433f8a37efc25708454d9517c4438e2b1106ae7c5883c3fc116e67a4ebe7af96.
- assets/data/weight_table.deflate: 74806 -> 2023181 bytes; decoded SHA256 d658ff52dffade92966699e98aa428a74ac246212362ccb554aaf73b2e522472.
- assets/PrefApp.swf: 2472778 bytes, FWS, SHA256 678c737672adab4862e195705b2f31cc7f0b0e7ede5543e96213942cb31cc473.
- lib/armeabi-v7a/libBCalc.so: 46232 bytes, SHA256 874e81bc405c43b03cc149ed652dbe69a11ada305d51c4f117863cf7004d73d7.

Both AMF3 streams consumed exactly; 256 own-suit configurations, keys are rank-index strings (N empty). For each own subset O, enumerate all 2^(8-|O|) labeled partitions of remaining ranks; 6561 total, no invalid partitions, duplicate or omitted splits. Weight table has 256 x 37 keys x 2 variants = 18944 records, fields take_tricks/drop_tricks (9-bin count histograms), take_weight/drop_weight (percentages), take_mean/drop_mean, length,total. Both histogram sums equal total in every record; percentages sum to 100 within 0.01 rounding. 37 keys correspond to zero/single/pair excluded ranks; verify semantics and variant ordering in bytecode before claiming equivalence. Prior static analysis reported TradeCalcService.calc_final -> CountService.calc_short, candidate discard generation/filter, calc_suit, AIUtils.getContract. Reconfirmed identifiers in SWF, not fresh call-graph proof. Tactical closed-card path previously reported native BCalc; do not infer normal declaration native solver use from presence of library.

Local Python reconstruction: 7 x 100000 randomized take_mean accesses (random.Random(42), warm decoded dictionary, including summation), median 231 ns/access, range 223–348 ns. This measures a host lookup microbenchmark, not Android or entire evaluator. No SmartPref decision agreement or APK runtime measured.

Next: recover exact rank encoding, exclusion semantics, two variant semantics, capacity weights, contract and discard filters and tie ordering via ABC inspection; clean independent implementation, then fixed paired external decisions with original APK on device. No copied proprietary executable/table data in PreferansLab; no production adoption based on this evidence alone.
