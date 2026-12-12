#!/usr/bin/env python3
"""Exercise the real competitive UI across an in-place Android package upgrade."""
import argparse
import json
from pathlib import Path
import re
import sys
import time
from xml.etree import ElementTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.release_engineering.artifact import APPLICATION_ID, apk_identity, expected_product, pair
from tools.release_engineering.checkpoint import authorized
from tools.release_engineering.common import Rejected, Unavailable, checked, require
from tools.release_engineering.evidence import Repository

SESSION = "shared_prefs/competitive_session.xml"
STATS = "shared_prefs/competitive_rounds_v1.xml"
PUBLIC = ("profile", "leader", "number", "declared", "auction", "defence", "pool", "mountain", "whists")
START = ("Игровой стол", "Game table", "Play table")
AUTO = ("Авто", "Auto")
STOP = ("Остановить авто", "Stop auto")
NEXT = ("Следующая раздача", "Next deal")
CLOSE = ("Закрыть", "Close")
SCORE = ("Пуля · гора · висты", "Pool · mountain · whists")


class SessionLost(Rejected):
    pass


def wait_for(predicate, seconds, description):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        result = predicate()
        if result is not None and result is not False:
            return result
        time.sleep(0.25)
    raise Rejected(f"timed out waiting for {description}")


class Android:
    def __init__(self, serial):
        require(isinstance(serial, str) and re.fullmatch(r"[a-zA-Z0-9._:-]+", serial), "a dedicated adb serial is required")
        self.prefix = ["adb", "-s", serial]
        if self.adb("get-state").strip() != "device":
            raise Unavailable("the explicitly reserved Android device is unavailable")

    def adb(self, *args, timeout=30):
        return checked([*self.prefix, *args], timeout=timeout).decode(errors="replace").replace("\r", "")

    def shell(self, *args, timeout=30):
        return self.adb("shell", *args, timeout=timeout)

    def installed(self, package=APPLICATION_ID):
        listing = self.shell("pm", "list", "packages", package).splitlines()
        return f"package:{package}" in listing

    def install(self, apk, *, upgrade=False, test_only=False):
        command = ["install"]
        if upgrade:
            command.append("-r")
        if test_only:
            command.append("-t")
        result = self.adb(*command, str(Path(apk).resolve()), timeout=90).strip().splitlines()
        require(result and result[-1] == "Success", "adb did not install APK")

    def stop(self):
        self.shell("am", "force-stop", APPLICATION_ID)

    def package(self, identity):
        result = self.shell("dumpsys", "package", APPLICATION_ID)
        require(re.search(rf"\bversionCode={identity['version_code']}\b", result)
                and re.search(rf"^\s*versionName={re.escape(identity['version_name'])}$", result, re.M),
                "installed package version differs from tested APK")
        uid = re.search(r"\b(?:userId|appId)=(\d+)\b", result)
        first = re.search(r"\bfirstInstallTime=([^\n]+)", result)
        require(uid and first, "missing installed application UID or creation time")
        return uid[1], first[1]

    def hierarchy(self):
        target = "/data/local/tmp/preferans-atomic-window.xml"
        # UIAutomator exposes accessibility labels from public application views.
        self.shell("uiautomator", "dump", target, timeout=12)
        return ElementTree.fromstring(self.shell("cat", target))

    def control(self, labels, *, resource=None, prefix=False):
        for node in self.hierarchy().iter("node"):
            if node.get("package") != APPLICATION_ID and node.get("package") != "android":
                continue
            if node.get("enabled") != "true" or (resource and node.get("resource-id") != resource):
                continue
            values = [node.get(key, "") for key in ("text", "content-desc")]
            matched = any(value.startswith(label) if prefix else value == label for label in labels for value in values)
            if matched:
                bounds = [int(value) for value in re.findall(r"\d+", node.get("bounds", ""))]
                if len(bounds) == 4 and bounds[0] < bounds[2] and bounds[1] < bounds[3]:
                    return (bounds[0] + bounds[2]) // 2, (bounds[1] + bounds[3]) // 2
        return None

    def click(self, labels, **options):
        x, y = wait_for(lambda: self.control(labels, **options), 20, "public control " + "/".join(labels))
        self.shell("input", "tap", str(x), str(y))

    def enter(self):
        self.shell("am", "start", "-W", "-n", f"{APPLICATION_ID}/.HomeActivity")
        self.click(START)
        self.click(("Сочи", "Sochi"))
        wait_for(lambda: self.control(SCORE), 20, "live competitive table")

    def autoplay(self):
        self.click(AUTO)
        self.click(AUTO, resource="android:id/button1")

    def preferences(self, name):
        listing = self.shell("run-as", APPLICATION_ID, "ls", "shared_prefs").splitlines()
        if Path(name).name not in listing:
            return {}
        raw = self.shell("run-as", APPLICATION_ID, "cat", name)
        try:
            return {element.get("name"): json.loads(element.text) for element in ElementTree.fromstring(raw)
                    if element.tag == "string" and element.text}
        except (ElementTree.ParseError, ValueError):
            raise Rejected("test-owned application preferences could not be decoded") from None

    def session(self):
        return self.preferences(SESSION).get("state")

    def stats(self):
        return self.preferences(STATS)

    def remove_fixture_session(self):
        self.shell("run-as", APPLICATION_ID, "rm", "-f", SESSION, SESSION + ".bak")
        require(self.session() is None, "fault injection did not remove the genuine saved session")


def restore_check(before, after):
    if (after is None or any(after.get(key) != before[key] for key in PUBLIC + ("seed", "analysis"))
            or len(after["path"]) < len(before["path"]) or after["path"][:len(before["path"])] != before["path"]
            or after["rounds"] != before["rounds"] or after["recorded"]):
        raise SessionLost("genuine competitive position, public score or persisted history did not restore")


def verify_settlement(before, settled, previous_stats, stats):
    require(settled["recorded"] and settled["number"] == before["number"] and
            settled["seed"] == before["seed"] and settled["path"][:len(before["path"])] == before["path"]
            and len(settled["path"]) == 30 and len(set(settled["path"])) == 30,
            "restored game did not legally reach the end of ten tricks")
    require(settled["rounds"][:-1] == before["rounds"] and len(settled["rounds"]) == len(before["rounds"]) + 1,
            "settlement ledger was lost, changed or duplicated")
    row = settled["rounds"][-1]
    require(not row["unplayed"] and sum(row["tricks"]) == 10 and row["number"] == before["number"],
            "completed round lacks the expected tricks and deal number")
    key = f"{row['profile']}:{row['id']}"
    require(key not in previous_stats and stats == {**previous_stats, key: row},
            "settlement statistics were lost or duplicated")
    for score in ("pool", "mountain"):
        require(settled[score] == [x + y for x, y in zip(before[score], row["settlement"][score], strict=True)],
                f"settlement did not apply {score} exactly once")
    require(settled["whists"] == [[x + y for x, y in zip(line, delta, strict=True)] for line, delta in
                                zip(before["whists"], row["settlement"]["whists"], strict=True)],
            "settlement did not apply directed whists exactly once")


def migrate(old, new, serial, *, expected, inject=False, report=print):
    previous, current = pair(apk_identity(old), apk_identity(new), expected)
    device = Android(serial)
    require(not device.installed(), "migration requires a test-owned clean device without Preferans Lab installed")
    device.install(old)
    original_installation = device.package(previous)
    device.enter()
    device.autoplay()
    wait_for(lambda: (s := device.session()) and s["recorded"] and s, 180, "first genuine deal settlement")
    for _ in range(4):
        device.click(NEXT)
        device.autoplay()
        position = wait_for(lambda: (s := device.session()) and (s["recorded"] or len(s["path"]) >= 3) and s,
                            180, "meaningful unfinished play or normal early settlement")
        if not position["recorded"] and len(position["path"]) < 24:
            device.click(STOP)
            break
    else:
        raise Rejected("four genuine competitive deals did not yield an unfinished position")
    device.stop()
    before = device.session()
    statistics = device.stats()
    require(before is not None and not before["recorded"] and before["number"] >= 2
            and len(before["rounds"]) == len(statistics) == before["number"] - 1
            and 3 <= len(before["path"]) < 30, "failed to persist an unfinished real deal")
    report(f"old app {previous['version_name']} saved deal {before['number']} after {len(before['path'])} played cards")
    device.install(new, upgrade=True)
    require(device.package(current) == original_installation, "upgrade was not an in-place package replacement")
    if inject:
        device.remove_fixture_session()
        report("injected removal of the test-owned saved session after a verified in-place replacement")
    else:
        restore_check(before, device.session())
    device.enter()
    after = wait_for(device.session, 25, "competitive app state after upgraded app launch")
    try:
        restore_check(before, after)
    except SessionLost:
        if not inject:
            raise
        report("genuine saved-session loss rejected by release verification")
        return ["old version installed", "real unfinished deal persisted", "in-place replacement",
                "saved session actually removed", "restoration rejected"]
    require(not inject, "fault injection unexpectedly accepted a lost session")
    require(device.stats() == statistics, "restoring unfinished play changed statistics")
    device.click(SCORE)
    device.click(CLOSE, resource="android:id/button1")
    device.autoplay()
    settled = wait_for(lambda: (s := device.session()) and s["recorded"] and s, 180, "restored deal settlement")
    final_stats = wait_for(lambda: (x := device.stats()) and len(x) == len(statistics) + 1 and x,
                           20, "new settlement statistics")
    verify_settlement(before, settled, statistics, final_stats)
    for _ in range(2):
        device.stop()
        device.enter()
        restored = wait_for(device.session, 20, "settled game after process restart")
        require(restored == settled and device.stats() == final_stats, "relaunch duplicated or changed settlement")
    device.click(SCORE)
    device.click(CLOSE, resource="android:id/button1")
    device.stop()
    report(f"new app {current['version_name']} finished the restored deal; one ledger and statistics record")
    return ["verified old/new APKs and one install identity", "genuine public game state and score restored",
            "ten legally played tricks after continuation", "one settlement and statistics row after two relaunches"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inject-session-loss", action="store_true")
    args = parser.parse_args()
    from tools.release_engineering.cli import authorized_release, scope_context, write_results
    context = scope_context()
    repository = Repository(Path.cwd())
    candidate = repository.candidate(repository.git("rev-parse", "HEAD").decode().strip())
    grant = authorized_release(candidate, context["authorization"], context["trust"])
    authorized(grant, "device_verify", 1, {})
    require(context["isolated_fixture"] is True, "an independently reserved, destructive-test fixture is required")
    old, new = context["baseline_apk"], context["candidate_apk"]
    require(apk_identity(new)["sha256"] == context["apk_sha256"], "migration candidate APK differs from scope binding")
    test = "genuine-saved-session-rejects-loss" if args.inject_session_loss else "genuine-saved-session"
    observed = migrate(old, new, context["serial"], expected=expected_product(repository, candidate),
                       inject=args.inject_session_loss)
    write_results({test: {"status": "pass", "details": observed}})


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, Rejected) as exc:
        sys.exit(f"saved-session verification rejected: {exc}")
