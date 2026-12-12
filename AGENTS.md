# Release engineering changes

Read [version 1 of the corrective programme](release/atomic/PROGRAMME.md) and [the operating guide](release/ENGINEERING.md). Keep the fixed acceptance contract, inventory and fault scenarios in scope on every recovery. Independently approved changes to the contract require a new version and trusted external pin.

Check the remote ref and workflow triggers before updating the branch. Make local commits on engineering/atomic-release-harness with [skip ci] and push only by exact expected head after proving the update is a fast-forward or an authorized creation. Keep all other refs untouched. Record candidate and tree from Git.

Default to local, non-publishing verification. Capture failing and passing result artifacts on the exact candidate. Keep the existing application contract and regression assertions. Record unavailable infrastructure and outstanding real integrations in the acceptance report. A status document cannot advance a controller stage. Independently signed acceptance is required before any later authorization to activate.
