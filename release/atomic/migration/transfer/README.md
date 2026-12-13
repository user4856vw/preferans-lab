# Offline transfer

Audited prerequisite fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76

Tested source 58aef23996daef8f74f25b81fdc39bcf6aaa930c with tree 58f603269812c91c740ffa528d0342709abf8aa7

Evidence commit 9a27597d0380ece94b7ed8c519b185f0ad1a48b7 with tree 00643c77ec147114db927005bd98f846eeee0d6f

Bundle SHA-256 b95376f57cffcc7b708a965b2dea4987f58388a256290fff18f0b24671ad5978

The incremental Git bundle contains the tested source and separately committed evidence. It requires the already transferred audited source object. The bundle contains Git objects only. The original host dependency cache can be used as transferred.

Run from the existing offline Git repository after downloading the bundle.

    git cat-file -t fd8d95ac8c3efc1212ea122ecc3d6e7039f29e76
    git bundle verify /absolute/path/to/preferans-android-migration.bundle
    git fetch /absolute/path/to/preferans-android-migration.bundle refs/heads/engineering/atomic-release-harness:refs/heads/migration-review
    git show -s --format="%H %T" migration-review
    git show migration-review:release/atomic/migration/REPORT.md

The imported branch must equal the recorded evidence commit. The verification log records an actual offline import into a repository that initially contained only the previous audited history, followed by verification of every package checksum and all five retained execution scopes. [Import log](offline-import.log) · [Checksum](SHA256SUMS)
