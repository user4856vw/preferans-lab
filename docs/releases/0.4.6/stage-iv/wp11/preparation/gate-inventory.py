#!/usr/bin/env python3
"""Materialize the WP11 preparation matrix from the unmodified atomic contract."""
import json
from pathlib import Path
import sys

source, evidence = map(Path, sys.argv[1:])
sys.dont_write_bytecode = True
sys.path.insert(0, str(source.resolve()))

from tools.release_engineering.contract import Contract, PIN
from tools.release_engineering.migration_contract import MIGRATION_PIN

contract = Contract(source / "release/atomic/contract-v1.json")
contract.inventory(source / "release/atomic/acceptance-v1.json")
verification = json.loads((evidence / "verification.json").read_bytes())

local = verification["local_scopes"]
external = {
    "android-dependencies": ("Android build owner", "Approved Android SDK, NDK, Gradle and dependency cache with authenticated inventory",
                            "The 54-file host cache does not include the trusted Android build cache."),
    "android-migration": ("Independent device executor", "Reserved emulator and authorized permanently signed app, test APK and pinned predecessors",
                          "Run the 13 original fixture variants and retain installed APK proof."),
    "android-migration-fault": ("Independent device executor", "Attested MIG-09 evidence from the original signed device matrix",
                                "Genuine deleted-session evidence is still required for this candidate."),
    "signed-apk": ("Authorized signing operator and reviewer", "Approved candidate, external builder attestation, package bytes and public SDK verifiers",
                   "The candidate APK is unavailable. The verified 0.4.5 predecessor is a separate artifact."),
    "android": ("Independent device executor", "Reserved emulator and exact signed APK/instrumentation pair",
                "Reflection discovered 52 methods. Device invocations and installed-byte proof are outstanding."),
    "physical": ("Independent device tester", "Authorized non-destructive physical arm64 acceptance of the tested APK",
                 "Record compatibility, continuity and actual APK identity on hardware."),
    "github": ("Authorized CI operator and independent reviewer", "Qualified runner, durable claim store and exact candidate approved scope",
               "The prior 0.4.5 live claim is historical. The 0.4.6 candidate claim/retry tests are outstanding."),
    "external-supervision": ("Independent operations witness", "Separate scheduler, observer and trust/storage failure domains",
                             "Local failure controls cannot establish independently observed external dispatch, watchdog or completion."),
}

def scope_row(name, expected):
    if name in local:
        source_record = local[name]
        if not set(expected) <= set(source_record["ids"]):
            raise SystemExit(f"missing required local execution IDs for {name}")
        return {"scope": name, "status": "PASS", "required_tests": expected, "owner": "Implementation executor",
                "environment": "Clean pinned source on the verified offline Linux/Java/JNI host",
                "proof": [source_record["execution"], source_record["results"]],
                "independent_status": "NOT RUN"}
    owner, environment, limitation = external[name]
    return {"scope": name, "status": "BLOCKED", "required_tests": expected, "owner": owner, "environment": environment,
            "proof": ["DEVICE-PLAN.md", "ARTIFACTS-AND-ENVIRONMENT.md"], "limitation": limitation,
            "independent_status": "BLOCKED"}


rows = {}
for key, item in sorted(contract.items.items()):
    checks = [{**scope_row(name, data["tests"]), "test_reference": data["reference"]}
              for name, data in sorted(item["checks"].items())]
    rows[key] = {"requirement": item["description"], "implementation": item["implementation"], "checks": checks,
                 "implementation_verification": "PASS" if all(row["status"] == "PASS" for row in checks) else "BLOCKED",
                 "independent_acceptance": "NOT RUN" if all(row["status"] == "PASS" for row in checks) else "BLOCKED"}

migration = {}
for key, value in sorted(contract.migration["cases"].items()):
    migration[key] = {"description": value["description"], "phase": value["phase"],
                      "pinned_predecessors_execution": "NOT RUN", "delivered_045_execution": "NOT RUN",
                      "independent_acceptance": "BLOCKED", "owner": "Independent device executor",
                      "required_environment": external["android-migration"][1],
                      "proof": ["DEVICE-PLAN.md", "ANDROID-INVENTORY.json"]}
migration_findings = {key: {"description": row["description"], "required_tests": row["tests"], "release_status": "BLOCKED",
                            "local_scope_proof": local["migration-local"]["results"], "plan": "DEVICE-PLAN.md",
                            "owner": "Independent device executor and reviewer",
                            "required_environment": external["android-migration"][1]}
                      for key, row in sorted(contract.migration["findings"].items())}

def wp(requirement, status, owner, environment, proof, outstanding=None):
    entry = {"requirement": requirement, "status": status, "owner": owner, "required_environment": environment,
             "proof": proof}
    if outstanding:
        entry["outstanding"] = outstanding
    return entry

runner = "Authorized instance with the exact app, test APK, predecessor and disposable device profile"
independent = "Reviewer-controlled checkout, pinned dependencies and independently executed verification"
wp11 = {
    "WP11-A-FREEZE": wp("Verify the scoped WP10 decision, immutable candidate, historical corpus, tests and evidence.",
        "PASS", "Implementation executor", "Verified Git objects and exact host qualification",
        ["../../wp10/INDEPENDENT-ACCEPTANCE.md", "verification.json"]),
    "WP11-A-HOST": wp("Execute the complete retained host suite and new offline preparation controls.",
        "PASS", "Implementation executor", "Verified 54-file cache and pinned Linux host",
        ["verification.json", "REPRODUCE.md"]),
    "WP11-INDEPENDENT-HOST": wp("Independently reproduce the complete host execution for the release source.",
        "NOT RUN", "Independent reviewer", independent, ["REPRODUCE.md"], "The implementation-side run is available for comparison."),
    "WP11-PREDECESSOR": wp("Authenticate the actual delivered signed release from which to upgrade.",
        "PASS", "Implementation executor", "Existing signed 0.4.5 APK and Android public verification tools",
        ["ARTIFACTS-AND-ENVIRONMENT.md", "raw/intake/predecessor-verified.json"]),
    "P0-RELEASE": wp("Maintain package, certificate, APIs and ABIs, and verify advancing 0.4.6 versionCode and exact tested APK.",
        "BLOCKED", "Release owner and independent verifier", runner, ["ARTIFACTS-AND-ENVIRONMENT.md"],
        "Version allocation, approval, final signed app/test artifacts and exact installed/delivery bytes are pending."),
    "RELEASE-MIGRATION": wp("Validate real signed in-place upgrade of 0.4.5 across all required phases, data and faults.",
        "BLOCKED", "Independent device executor", runner, ["DEVICE-PLAN.md", "ANDROID-INVENTORY.json"],
        "No signed candidate and no reserved Android environment. The two migration inventories remain mandatory."),
    "WP11-DEVICE-REGRESSIONS": wp("Execute every device check at the specified API, ABI, layout and lifecycle configurations.",
        "NOT RUN", "Independent device executor", runner, ["ANDROID-INVENTORY.json", "DEVICE-PLAN.md"],
        "Android methods are host-compiled and discovered. The APK test package has not been built."),
    "WP11-SAF": wp("Use the real Android picker, provider and grants for both accepted and failing portable operations.",
        "NOT RUN", "Independent device executor", runner, ["DEVICE-PLAN.md"],
        "Run the six existing provider methods and the WP10 report format checks."),
    "WP11-WP10-DATA": wp("Verify real device retirement, rollback, engine compatibility, interruption and stats isolation.",
        "NOT RUN", "Independent device executor", runner, ["DEVICE-PLAN.md", "ANDROID-INVENTORY.json"],
        "Host results are separate. Verify close/reset at both commit boundaries with PID exits and exact data hashes."),
    "WP11-BYTE-IDENTITY": wp("Bind the entire signed candidate and installed instrumentation inventory to the immutable source.",
        "BLOCKED", "Independent artifact verifier", runner, ["ARTIFACTS-AND-ENVIRONMENT.md", "DEVICE-PLAN.md"]),
    "B6": wp("Observe worker, dispatch, interruption, evidence completion and supervisor failure independently.",
        "BLOCKED", "Independent operations witness", external["external-supervision"][1],
        [local["fault"]["results"], "DEVICE-PLAN.md"], external["external-supervision"][2]),
    "B7": wp("Execute unchanged independent acceptance over every REL/FI, Android, physical and migration scope.",
        "BLOCKED", "Independent release reviewer", independent, ["raw/process/atomic-denied/stderr.log", "DEVICE-PLAN.md"],
        "Requires approved external scope evidence and an independent acceptance signature."),
    "RELEASE-ACCEPTANCE": wp("Independently accept all release scopes and obtain explicit owner release approval.",
        "BLOCKED", "Independent release reviewer and owner", independent, ["DEVICE-PLAN.md", "REPRODUCE.md"]),
    "WP11-HOSTED-AUTHORIZATION": wp("Verify cost and time budget, candidate claim and authorization for any hosted execution.",
        "BLOCKED", "Release owner and CI operator", external["github"][1], ["ARTIFACTS-AND-ENVIRONMENT.md"]),
    "WP11-DELIVERY": wp("Deliver approved exact tested bytes and retain recovery path to the prior approved artifact.",
        "NOT RUN", "Authorized delivery operator", runner, ["DEVICE-PLAN.md"],
        "Release approval is separate from WP11 preparation and independent acceptance."),
}

print(json.dumps({
    "schema": "preferans.wp11.preparation-gates/1", "request": verification["request"],
    "source": verification["source"], "atomic_contract_sha256": PIN, "migration_contract_sha256": MIGRATION_PIN,
    "status_vocabulary": {
        "PASS": "Successful execution for the exact stated scope",
        "FAIL": "Execution observed and failed its assertion or planned result",
        "BLOCKED": "A mandatory prerequisite is missing",
        "NOT RUN": "Execution is outstanding. Source, compilation and discovery can be recorded separately."
    },
    "overall_release_gate": "BLOCKED", "requirements": rows,
    "migration_findings": migration_findings, "migration_cases": migration,
    "additional_atomic_scopes": {name: scope_row(name, sorted(ids)) for name, ids in sorted(contract.scopes.items())},
    "wp11": wp11,
    "authorization": {"wp11_a_offline_preparation": True, "signed_execution": False, "hosted_ci": False,
                      "signing": False, "packaging": False, "release": False}
}, indent=2, ensure_ascii=False))
