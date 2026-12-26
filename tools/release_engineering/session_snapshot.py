"""Strict, typed comparison of the authenticated Android session schemas."""
from copy import deepcopy
import json
import re

from .common import Rejected, canonical, require, unique_object


V1_FIELDS = frozenset("""
version modernBotPolicy profile streak initialMountain seed analysis leader number declared
discard selected open revealUnplayed recorded hint autoUsed adviceLog adviceLogTruncated
auction defence path pool mountain rounds whists
""".split())
V2_FIELDS = V1_FIELDS | {"paused"}
V2_POLICY_FIELDS = V2_FIELDS | {"opponentPolicyVersion"}
BOOL_FIELDS = frozenset("modernBotPolicy open revealUnplayed recorded hint autoUsed adviceLogTruncated".split())
ROUND_FIELDS = frozenset("number contract settlement".split())
ROUND_STATS = ROUND_FIELDS | frozenset("id profile bid declarer tricks unplayed whistMask category".split())
ADVICE_FIELDS = frozenset("""
kind phase seat auctionPrefix defencePrefix playPrefix selected confirmedDiscard declared samples openMisere payload
""".split())
POSITION_FIELDS = frozenset("phase actor tricks bid mode raspas done unplayed".split())


class SessionLost(Rejected):
    """The persisted or live restored position differs from its committed predecessor."""


def parse(raw):
    try:
        return json.loads(raw, object_pairs_hook=unique_object, parse_constant=lambda _: require(False, "invalid number"))
    except (ValueError, RecursionError, TypeError):
        raise SessionLost("saved session is not strict JSON") from None


def keyset(obj, expected, label):
    require(type(obj) is dict and obj.keys() == expected, f"invalid {label} fields")


def integer(number, low, high, label):
    require(type(number) is int and low <= number <= high, f"invalid {label} integer")
    return number


def boolean(value, label):
    require(type(value) is bool, f"invalid {label} boolean")


def vector(value, length, low=0, high=2**31 - 1, *, minimum=None):
    require(type(value) is list and (length if minimum is None else minimum) <= len(value) <= length,
            "invalid snapshot array length")
    return [integer(v, low, high, "array") for v in value]


def score(payload):
    whists = payload["whists"]
    require(type(whists) is list and len(whists) == 3, "invalid whist matrix")
    return [vector(payload["pool"], 3), vector(payload["mountain"], 3), *(vector(row, 3) for row in whists)]


def cards(value):
    sequence = vector(value, 30, 0, 31, minimum=0)
    require(len(sequence) == len(set(sequence)), "repeated card in play history")


def mask(value, label):
    require(integer(value, 0, 2**32 - 1, label).bit_count() <= 2, f"invalid {label} card mask")


def text(value, label):
    require(type(value) is str and value, f"invalid {label} text")



def count(value):
    integer(value, 0, 2**63 - 1, "advice count")


def recommended(value):
    require(integer(value["recommendedDiscard"], 0, 2**32 - 1, "discard").bit_count() == 2,
            "invalid recommended discard")
    integer(value["recommendedBid"], 0, 25, "recommended bid")


def pickup_result(result, samples):
    counters = {"worlds", "legalDiscards", "successes", "candidateKeys", "ddRequests"}
    legacy = counters | {"recommendedDiscard", "recommendedBid", "rows"}
    revised = type(result) is dict and result.keys() == legacy | {"uniqueWorlds", "policy"}
    keyset(result, legacy | {"uniqueWorlds", "policy"} if revised else legacy, "pickup result")
    recommended(result)
    for key in counters:
        count(result[key])
    if revised:
        require(result["policy"] == "pickup-success-then-level-v2", "invalid pickup policy")
        n = integer(result["worlds"], 1, 128, "pickup worlds")
        require(n == samples == integer(result["uniqueWorlds"], 1, 128, "unique worlds"),
                "pickup world count mismatch")
        integer(result["successes"], 0, n, "pickup successes")
    require(type(result["rows"]) is list, "invalid pickup estimates")
    for row in result["rows"]:
        keyset(row, {"mode", "discard", "histogram"}, "pickup estimate")
        integer(row["mode"], 0, 5, "mode")
        require(integer(row["discard"], 0, 2**32 - 1, "discard").bit_count() == 2, "invalid pickup discard")
        vector(row["histogram"], 11)
        if revised:
            require(sum(row["histogram"]) == n, "pickup histogram mass mismatch")


def payload_for(kind, value, samples):
    if kind in {"card", "auction", "whist", "automatic-forced", "automatic-equivalent", "auto-auction", "auto-whist"}:
        keyset(value, {"recommendation", "explanation"}, kind)
        integer(value["recommendation"], -2, 31, "recommendation")
        text(value["explanation"], "explanation")
    elif kind == "card-estimates":
        keyset(value, {"recommendation", "worlds", "exact", "estimates"}, kind)
        integer(value["recommendation"], 0, 31, "recommended card")
        count(value["worlds"])
        boolean(value["exact"], "exact")
        estimates = value["estimates"]
        require(type(estimates) is list and len(estimates) <= 32, "invalid card estimates")
        for estimate in estimates:
            keyset(estimate, {"card", "mean", "zero", "votes"}, "card estimate")
            integer(estimate["card"], 0, 31, "card")
            require(type(estimate["mean"]) in (int, float) and 0 <= estimate["mean"] <= 10, "invalid expected tricks")
            count(estimate["zero"])
            count(estimate["votes"])
    elif kind in {"auto-discard", "auto-declaration"}:
        legacy = {"recommendedDiscard", "recommendedBid", "worlds", "successes"}
        revised = type(value) is dict and value.keys() == legacy | {"result"}
        keyset(value, legacy | {"result"} if revised else legacy, kind)
        recommended(value)
        count(value["worlds"])
        count(value["successes"])
        if revised:
            result = value["result"]
            pickup_result(result, samples)
            require("policy" in result and all(value[key] == result[key] for key in legacy),
                    "automatic pickup evidence mismatch")
    elif kind in {"pickup", "declaration"}:
        keyset(value, {"recommendedDiscard", "recommendedBid", "required", "allowedBidMask", "twelve", "result"}, kind)
        recommended(value)
        mask(value["required"], "required")
        integer(value["allowedBidMask"], 0, 2**32 - 1, "allowed bid mask")
        integer(value["twelve"], 0, 2**32 - 1, "talon pickup")
        pickup_result(value["result"], samples)
    else:
        raise Rejected("unknown advice kind")


def advice(entry):
    keyset(entry, ADVICE_FIELDS, "advice")
    text(entry["kind"], "advice kind")
    integer(entry["phase"], 0, 5, "phase")
    integer(entry["seat"], 0, 0, "observer")
    integer(entry["declared"], -1, 25, "declaration")
    integer(entry["samples"], 1, 512, "samples")
    boolean(entry["openMisere"], "open misere")
    mask(entry["selected"], "selected")
    mask(entry["confirmedDiscard"], "discard")
    vector(entry["auctionPrefix"], 60, -1, 25, minimum=0)
    vector(entry["defencePrefix"], 2, 0, 1, minimum=0)
    cards(entry["playPrefix"])
    payload_for(entry["kind"], entry["payload"], entry["samples"])


def validate(snapshot, version):
    require(version in (1, 2), "unsupported expected snapshot schema")
    revised = version == 2 and type(snapshot) is dict and snapshot.keys() == V2_POLICY_FIELDS
    keyset(snapshot, V1_FIELDS if version == 1 else V2_POLICY_FIELDS if revised else V2_FIELDS,
           f"snapshot v{version}")
    if revised:
        require(snapshot["modernBotPolicy"] is True
                and integer(snapshot["opponentPolicyVersion"], 2, 2, "opponent policy") == 2,
                "invalid opponent policy revision")
    integer(snapshot["version"], version, version, "snapshot version")
    for field in BOOL_FIELDS | ({"paused"} if version == 2 else set()):
        boolean(snapshot[field], field)
    for field, low, high in (("seed", -2**63, 2**63 - 1), ("analysis", -2**63, 2**63 - 1),
                             ("leader", 0, 2), ("profile", 0, 2), ("streak", 0, 2),
                             ("number", 1, 2**31 - 1), ("declared", -1, 25)):
        integer(snapshot[field], low, high, field)
    for field in ("discard", "selected"):
        mask(snapshot[field], field)
    vector(snapshot["initialMountain"], 3)
    vector(snapshot["auction"], 60, -1, 25, minimum=0)
    vector(snapshot["defence"], 2, 0, 1, minimum=0)
    cards(snapshot["path"])
    rounds = snapshot["rounds"]
    require(type(rounds) is list and len(rounds) == snapshot["number"] - (0 if snapshot["recorded"] else 1),
            "invalid chronological round ledger")
    identities = set()
    cumulative = [[0] * 3 for _ in range(5)]
    for number, row in enumerate(rounds, 1):
        require(type(row) is dict and row.keys() in (ROUND_FIELDS, ROUND_STATS), "invalid round fields")
        integer(row["number"], number, number, "round number")
        text(row["contract"], "round contract")
        if "id" in row:
            text(row["id"], "round identity")
            require(re.fullmatch(r"[a-f0-9]{1,16}:[a-f0-9]{1,16}", row["id"]) and row["id"] not in identities,
                    "invalid or repeated round identity")
            identities.add(row["id"])
            integer(row["profile"], snapshot["profile"], snapshot["profile"], "round convention")
            integer(row["bid"], -1, 25, "round bid")
            integer(row["declarer"], -1, 2, "round declarer")
            integer(row["whistMask"], 0, 7, "whist mask")
            boolean(row["unplayed"], "unplayed")
            require(row["category"] in ("auto", "manual", "assisted"), "invalid statistics category")
            require(sum(vector(row["tricks"], 3, 0, 10)) == (0 if row["unplayed"] else 10),
                    "invalid completed trick counts")
        keyset(row["settlement"], {"pool", "mountain", "whists"}, "settlement")
        cumulative = [[a + b for a, b in zip(x, y, strict=True)] for x, y in
                      zip(cumulative, score(row["settlement"]), strict=True)]
    require(cumulative == score(snapshot), "inconsistent cumulative score")
    log = snapshot["adviceLog"]
    require(type(log) is list and len(log) <= 256, "invalid advice history")
    for event in log:
        advice(event)


def expected_upgrade(before, source_version=1):
    """Supported signed predecessors use the full v1 writer. No missing fields are inferred."""
    validate(before, source_version)
    expected = deepcopy(before)
    if source_version == 1:
        expected["version"] = 2
        expected["paused"] = before["autoUsed"] and not before["recorded"]
    return expected


def equal(left, right):
    """Recursively compare JSON types and values. Object order is immaterial."""
    if type(left) is not type(right):
        return False
    if type(left) is dict:
        return left.keys() == right.keys() and all(equal(value, right[key]) for key, value in left.items())
    if type(left) is list:
        return len(left) == len(right) and all(equal(a, b) for a, b in zip(left, right))
    return left == right


def position(value):
    keyset(value, POSITION_FIELDS, "replayed position")
    for key, low, high in (("phase", 0, 5), ("actor", 0, 2), ("bid", -1, 25), ("mode", -1, 5)):
        integer(value[key], low, high, key)
    vector(value["tricks"], 3, 0, 10)
    for key in ("raspas", "done", "unplayed"):
        boolean(value[key], key)


def restore_check(before, after, *, source_version=1, before_position=None, after_position=None):
    try:
        expected = expected_upgrade(before, source_version)
        validate(after, 2)
        require(after.keys() == expected.keys(), "changed logical session fields")
        for key, value in expected.items():
            require(equal(value, after[key]), f"changed logical session field {key}")
        if before_position is not None or after_position is not None:
            position(before_position)
            position(after_position)
            for key, value in before_position.items():
                require(equal(value, after_position[key]), f"changed replayed position field {key}")
    except (Rejected, KeyError, TypeError, RecursionError) as error:
        raise SessionLost(f"genuine competitive position did not restore: {error}") from None
    return expected


def fingerprint(snapshot, derived, nonce):
    """An ephemeral key prevents recovery of private seed or hand data from evidence."""
    import hashlib
    import hmac
    return hmac.new(nonce, canonical({"snapshot": snapshot, "position": derived}), hashlib.sha256).hexdigest()
