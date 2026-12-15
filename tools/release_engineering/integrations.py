"""Read-only external observations and Android execution adapters."""
from datetime import datetime
import json
from pathlib import Path
import os
import re
import tempfile
import time

from .artifact import (APPLICATION_ID, CERTIFICATE, apk_identity, expected_product, pair, verify_identity,
                       verify_manifest, verify_tested_apk)
from .cli import evidence_dir, passed, write_results
from .common import Rejected, atomic_write, checked, digest, fields, file_sha, oid, read_json, require, sha, write_json
from .contract import Contract
from .evidence import Trust
from .operations import Claims, execution_key
from .supervision import external_verdict


def inspect_apks(repository, candidate, context, *, historical=False):
    old = apk_identity(context["baseline_apk"])
    expected = expected_product(repository, candidate)
    if historical:
        expected = {**expected, "version_code": 11}
        # Archive controls only. They are never evidence for a new immutable candidate.
        new = apk_identity(context["candidate_apk"])
    else:
        trust = Trust(read_json(context["trust"]))
        new, _ = verify_manifest(repository, candidate, context["root"], read_json(context["manifest"]), trust)
    pair(old, new, expected)
    wrong = apk_identity(context["unexpected_apk"])
    require(wrong["application_id"] == APPLICATION_ID and wrong["certificate"] != CERTIFICATE,
            "negative control must be a valid Preferans Lab APK with an unexpected signer")
    try:
        verify_identity(wrong, {"certificate": CERTIFICATE})
    except Rejected as exc:
        unexpected = str(exc)
    else:
        raise Rejected("unexpected certificate accepted")
    try:
        verify_tested_apk(new, [old["sha256"]])
    except Rejected as exc:
        substituted = str(exc)
    else:
        raise Rejected("substituted APK accepted")
    prefix = "historical-" if historical else ""
    if not historical:
        write_json(evidence_dir() / "apk-inspections.json",
                   {"baseline": old, "candidate": new, "negative_control": wrong})
    else:
        for label, identity in (("baseline", old), ("archived candidate", new), ("unexpected signer", wrong)):
            print(label, json.dumps(identity, sort_keys=True))
    write_results({prefix + "signed-apk-identity": {"status": "pass", "details": [
        f"same application, versionCode {old['version_code']} to {new['version_code']}",
        f"permanent certificate verified through apksigner; {substituted}"]},
        prefix + "signed-apk-unexpected-certificate": {"status": "pass", "details": [unexpected]}})


def parse_instrumentation(text, expected):
    bundle = {}
    observed = set()
    started = set()
    finished = None
    for line in text.splitlines():
        if line.startswith("INSTRUMENTATION_STATUS: "):
            key, _, value = line.removeprefix("INSTRUMENTATION_STATUS: ").partition("=")
            bundle[key] = value
        elif line.startswith("INSTRUMENTATION_STATUS_CODE: "):
            code = int(line.rsplit(" ", 1)[-1])
            test = f"{bundle.get('class')}#{bundle.get('test')}"
            if code == 0:
                require(test in started and test not in observed, f"invalid repeated or unstarted Android test: {test}")
                observed.add(test)
            elif code == 1:
                require(test not in started, f"Android test started twice: {test}")
                started.add(test)
            else:
                raise Rejected(f"Android test {test} was skipped or failed with status {code}")
            bundle = {}
        elif line.startswith("INSTRUMENTATION_CODE: "):
            finished = int(line.rsplit(" ", 1)[-1])
    require(finished == -1 and observed == started == expected, "Android test inventory or instrumentation exit mismatch")
    return sorted(observed)


def installed_sha(device, package=APPLICATION_ID):
    path = device.shell("pm", "path", package).strip()
    require(re.fullmatch(r"package:/[a-zA-Z0-9._=/+~-]+\.apk", path), "ambiguous installed APK path")
    digest_line = device.shell("sha256sum", path.removeprefix("package:"))
    fields = digest_line.split()
    require(fields and digest(fields[0]), "unable to measure installed APK bytes")
    return fields[0]


def android_verify(repository, candidate, context):
    from tools.saved_session import Android
    require(context["isolated_fixture"] is True, "Android regressions require an explicitly reserved fixture")
    trust = Trust(read_json(context["trust"]))
    actual, apk = verify_manifest(repository, candidate, context["root"], read_json(context["manifest"]), trust)
    test_apk = Path(context["instrumentation_apk"])
    verify_identity(apk_identity(test_apk, instrumentation=True), {"application_id": APPLICATION_ID + ".test",
                                            "certificate": CERTIFICATE, "sha256": context["instrumentation_sha256"]})
    device = Android(context["serial"])
    runner = APPLICATION_ID + ".test/org.preferanslab.ApkProofRunner"
    device.install(apk, upgrade=device.installed())
    device.install(test_apk, upgrade=device.installed(APPLICATION_ID + ".test"), test_only=True)
    device.package(actual)
    device.shell("settings", "put", "secure", "immersive_mode_confirmations", "confirmed")
    evidence = evidence_dir()
    details = []
    measurements = []
    classes = ("DeviceResourceTest", "TableSmokeTest", "EngineDiagnosticsTest", "MascotTest")
    for group in classes:
        class_id = f"{APPLICATION_ID}.{group}"
        source = repository.git("show", f"{candidate['commit']}:app/src/androidTest/java/org/preferanslab/{group}.java")
        names = {f"{class_id}#{name.decode()}" for name in re.findall(rb"@Test\s+public\s+void\s+([A-Za-z0-9_]+)", source)}
        require(names, f"empty instrumentation inventory for {group}")
        details.extend(run_android_case(device, runner, class_id, group, names, actual, evidence, measurements))
        if group == "TableSmokeTest":
            device.shell("settings", "put", "system", "user_rotation", "0")
            device.shell("settings", "put", "system", "accelerometer_rotation", "1")
    original_font = device.shell("settings", "get", "system", "font_scale").strip()
    class_id = APPLICATION_ID + ".TableSmokeTest"
    large = {f"{class_id}#{name}" for name in
             ("homeMenuTextFits", "tableHeaderLiveBothModes", "completedReviewReadOnlyAndUnplayedPolicy")}
    try:
        device.shell("settings", "put", "system", "font_scale", "1.3")
        details.extend("large-font:" + t for t in run_android_case(
            device, runner, ",".join(sorted(large)), "large-font", large, actual, evidence, measurements))
    finally:
        if original_font == "null":
            device.shell("settings", "delete", "system", "font_scale")
        else:
            require(re.fullmatch(r"\d+(?:\.\d+)?", original_font), "invalid original font setting")
            device.shell("settings", "put", "system", "font_scale", original_font)
    write_json(evidence / "installed.json", {"candidate": candidate, "installed": measurements})
    passed("android-regressions-and-installed-apk", details)


def run_android_case(device, runner, selection, name, expected, actual, evidence, measurements):
    device.adb("logcat", "-c")
    text = device.shell("am", "instrument", "-w", "-r", "-e", "class", selection, runner, timeout=600)
    atomic_write(evidence / f"instrumentation-{name}.log", text.encode())
    names = parse_instrumentation(text, expected)
    proof = device.adb("logcat", "-d", "-v", "raw", "-s", "PreferansApkProof:I", "*:S")
    atomic_write(evidence / f"identity-{name}.log", proof.encode())
    measured = re.findall(r"^installed-sha256=([a-f0-9]{64})$", proof, re.M)
    require(len(measured) == 1, "expected exactly one in-process APK proof per instrumentation invocation")
    verify_tested_apk(actual, [measured[0], installed_sha(device)])
    measurements.append(measured[0])
    return names


def device_verify(repository, candidate, context):
    from tools.saved_session import Android
    trust = Trust(read_json(context["trust"]))
    actual, _ = verify_manifest(repository, candidate, context["root"], read_json(context["manifest"]), trust)
    device = Android(context["serial"])
    require(device.shell("getprop", "ro.kernel.qemu").strip() not in ("1", "true") and
            device.shell("getprop", "ro.boot.qemu").strip() not in ("1", "true"), "physical Android device required")
    device.package(actual)
    verify_tested_apk(actual, [installed_sha(device)])
    observation = trust.verify(read_json(context["device_observation"]), "device-operator")
    fields(observation, "candidate apk_sha256 device completed checks", "physical device observation")
    require(observation["candidate"] == candidate and observation["apk_sha256"] == actual["sha256"]
            and observation["device"] == context["serial"] and observation["completed"] is True
            and isinstance(observation["checks"], dict)
            and set(observation["checks"]) == {"launch", "competitive-play", "restoration", "layout", "scoring"}
            and all(value == "pass" for value in observation["checks"].values()), "physical acceptance evidence incomplete")
    passed("physical-device-acceptance", sorted(observation["checks"]))


def read_hosted_claims(repository, candidate, trust, config):
    from .hosted import WORKFLOW, check_campaign
    from .hosted_journal import GitJournal, JournalCampaign

    fields(config, "permit authorization head_observation read_askpass", "independent hosted claim reader")
    permit = trust.verify(read_json(config["permit"]), "authorizer")
    require(permit.get("version") == 2, "hosted review requires the version 2 journal permit")
    check_campaign(permit, candidate, permit["controller"], sha(repository.git("show", f"{candidate['commit']}:{WORKFLOW}")),
                   permit["opens"])
    grant = trust.verify(read_json(config["authorization"]), "authorizer")
    envelope = trust.verify(read_json(config["head_observation"]), "ci-observer")
    fields(envelope, "version binding journal_head observed_at read_credential_sha256", "independent journal head")
    key = Path(config["read_askpass"])
    require(type(envelope["version"]) is int and envelope["version"] == 1 and oid(envelope["journal_head"])
            and type(envelope["observed_at"]) is int and permit["opens"] <= envelope["observed_at"] <= int(time.time())
            and key.is_absolute() and key.resolve() == key and not key.is_relative_to(repository.path)
            and key.is_file() and os.access(key, os.X_OK) and file_sha(key) == envelope["read_credential_sha256"]
            and envelope["read_credential_sha256"] != permit["askpass_sha256"],
            "independent hosted journal read credential or witness is invalid")
    location = permit["journal"]
    with tempfile.TemporaryDirectory(prefix="wp11-journal-audit-") as work:
        backend = GitJournal(Path(work) / "journal", location["url"], location["ref"], key,
                             envelope["read_credential_sha256"])
        chain = backend.history()
        require(chain and chain[-1][0] == envelope["journal_head"], "hosted journal differs from the independently witnessed head")
        first = trust.verify(chain[0][2], "hosted-journal-writer")
        campaign = JournalCampaign(backend, candidate, permit, file_sha(config["permit"]), grant,
                                   first["identity"], first["deadline"], trust, None, None)
        require(envelope["binding"] == campaign.binding, "independent journal witness uses a different authorization")
        ledger = campaign.replay(chain, envelope["journal_head"])
    require({name: row["stage"] for name, row in ledger.lanes.items()} ==
            {"primary": "published", "reuse": "reused", "fault": "published"},
            "completed primary, revalidated reuse and separate fault scope are required")
    require(all(row["at"] <= envelope["observed_at"] for row in ledger.lanes.values()),
            "independent journal observation predates a publication")
    return {row["identity"]["run_id"]: (name, row) for name, row in ledger.lanes.items()}


def check_hosted_job(run, jobs, identity, deadline, candidate):
    from .hosted import BRANCH, JOB_NAME, OWNER, REPO_ID, RUNNER, WORKFLOW, WORKFLOW_ID
    require(run["workflow_id"] == WORKFLOW_ID and run["path"] == WORKFLOW and run["event"] == "workflow_dispatch"
            and run["head_branch"] == BRANCH and run["repository"]["id"] == run["head_repository"]["id"] == REPO_ID
            and run["actor"]["login"] == OWNER and run["triggering_actor"]["login"] == OWNER,
            "hosted journal provider run differs from its authorization")
    matches = [job for job in jobs["jobs"] if job["name"] == JOB_NAME]
    require(jobs["total_count"] == len(jobs["jobs"]) and len(matches) == 1,
            "hosted journal provider job inventory is incomplete")
    job = matches[0]
    require(job["id"] == identity["job_id"] and job["run_id"] == identity["run_id"]
            and job["head_sha"] == candidate["commit"] and job["labels"] == [RUNNER]
            and job["runner_group_name"] == "GitHub Actions" and job["status"] == "completed"
            and job["conclusion"] == "success" and isinstance(job["completed_at"], str)
            and job["completed_at"].endswith("Z")
            and datetime.fromisoformat(job["completed_at"]).timestamp() < deadline,
            "hosted provider did not conclude the journal job successfully before its deadline")


def read_ci_provider(endpoint):
    return json.loads(checked(["curl", "--fail", "--silent", "--show-error", "--max-time", "20",
                               f"https://api.github.com/{endpoint}"]))


def observe_ci(repository, candidate, context):
    scope = context["scope"]
    trust = Trust(read_json(context["trust"]))
    hosted_claims = None
    if "hosted_journal" in context:
        require(scope == "android-migration", "hosted primary scope differs from the campaign")
        hosted_claims = read_hosted_claims(repository, candidate, trust, context["hosted_journal"])
        ledger = next(row for lane, row in hosted_claims.values() if lane == "primary")
    else:
        root = Path(context["claim_store"])
        ledger = read_json(root / (execution_key(candidate, scope) + ".json"))
        Claims.validate(ledger, candidate, scope)
        require(ledger["status"] == "passed" and digest(ledger["evidence"]), "CI successful claim missing")
    executions = context["executions"]
    require(isinstance(executions, list) and len(executions) >= 3, "independent CI audit needs duplicate and separate scope controls")
    require(len({(row["run_id"], row["run_attempt"]) for row in executions}) == len(executions),
            "repeated GitHub execution record")
    if hosted_claims is not None:
        require({row["run_id"] for row in executions} == set(hosted_claims) and len(executions) == len(hosted_claims),
                "provider executions do not cover the exact hosted journal lanes")
    summaries = []
    for row in executions:
        fields(row, "run_id run_attempt scope outcome evidence_sha256", "CI observation")
        require(type(row["run_id"]) is int and row["run_id"] > 0 and type(row["run_attempt"]) is int
                and row["run_attempt"] > 0 and digest(row["evidence_sha256"]), "invalid run identity")
        endpoint = f"repos/user4856vw/preferans-lab/actions/runs/{row['run_id']}/attempts/{row['run_attempt']}"
        run = read_ci_provider(endpoint)
        require(run["head_sha"] == candidate["commit"] and run["id"] == row["run_id"]
                and run["run_attempt"] == row["run_attempt"] and run["status"] == "completed"
                and run["conclusion"] == "success", "GitHub Actions records contradict CI evidence")
        if hosted_claims is not None:
            lane, entry = hosted_claims[row["run_id"]]
            identity = entry["identity"]
            require(row["run_attempt"] == identity["run_attempt"] and row["scope"] == identity["scope"]
                    and row["evidence_sha256"] == entry["evidence"]
                    and row["outcome"] == ("reused" if lane == "reuse" else "acquired"),
                    "provider observations contradict hosted journal evidence or scope")
            check_hosted_job(run, read_ci_provider(endpoint + "/jobs?per_page=100"), identity, entry["deadline"], candidate)
        source = Path(context["observation_root"]) / f"{row['run_id']}-{row['run_attempt']}.json"
        observed = trust.verify(read_json(source), "ci-observer")
        require(observed == {**row, "candidate": candidate}, "GitHub run lacks independent matching claim observation")
        summaries.append(f"{row['scope']} {row['run_id']}/{row['run_attempt']}: {row['outcome']}")
    scoped = [row for row in executions if row["scope"] == scope]
    require(sum(row["outcome"] == "acquired" for row in scoped) == 1
            and any(row["outcome"] in ("duplicate", "reused") for row in scoped)
            and all(row["evidence_sha256"] == ledger["evidence"] for row in scoped)
            and any(row["scope"] != scope and row["outcome"] == "acquired" for row in executions),
            "workflow deduplication and separate scope controls were not observed")
    passed("workflow-dispatch-and-dedup", summaries)


def observe_supervision(repository, candidate, context):
    trust = Trust(read_json(context["trust"]))
    contract = Contract(repository.path / "release/atomic/contract-v1.json", trusted_pin=trust.contract_sha256)
    checks = {"valid": ("success", "completion independently verified"),
              "no-dispatch": ("failure", "scheduled dispatch missing"),
              "watchdog-dead": ("failure", "watchdog or independent witness heartbeat missing"),
              "worker-dead": ("failure", "worker disappeared or did not start after dispatch"),
              "worker-exit": ("failure", "worker exited 1"),
              "no-heartbeat": ("failure", "worker heartbeat missing"),
              "stalled": ("failure", "worker execution stalled"),
              "no-completion": ("failure", "worker exited without engineering completion evidence"),
              "contradiction": ("failure", "contradictory execution identity")}
    cases = context["cases"]
    require(cases.keys() == checks.keys(), "incomplete external supervision scenarios")
    details = []
    seen = set()
    for case, expected in checks.items():
        entry = cases[case]
        envelope = read_json(entry["schedule"])
        plan = trust.verify(envelope, "scheduler")
        require(plan["candidate"] == candidate and plan["execution"] not in seen,
                "stale or repeated external supervision scenario")
        seen.add(plan["execution"])

        def completion(value):
            receipt = contract.verified_scope(entry["evidence"], candidate, "rehearsal", trust)
            require(receipt["sha256"] == value, "supervisor completion receipt does not match")

        observation = read_json(entry["observation"])
        witness = read_json(entry["witness"])
        verified_witness = trust.verify(witness, "watchdog-witness")
        now = verified_witness["observed_at"]
        require(type(now) is int and now <= int(time.time()) and int(time.time()) - now <= 7 * 86400,
                "external supervisor evidence is stale")
        verdict = external_verdict(trust, envelope, observation, witness, now, completion)
        require(verdict == expected, f"unexpected supervision verdict for {case}: {verdict}")
        details.append(f"{case}: {verdict[1]}")
    passed("independent-supervision", details)
