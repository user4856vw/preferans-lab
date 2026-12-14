#!/usr/bin/env python3
"""Independent two-card replay, public-world enumeration and minimax."""

import argparse
from functools import lru_cache
from itertools import combinations
import json
from pathlib import Path


def require(condition, label):
    if not condition:
        raise ValueError(label)


def suit(card):
    return card // 8


def legal(hand, table, trump):
    if table:
        led = {card for card in hand if suit(card) == suit(table[0])}
        if led:
            return led
        trumps = {card for card in hand if suit(card) == trump}
        if trumps:
            return trumps
    return hand


def play(hands, table, leader, card, trump, declarer):
    actor = (leader + len(table)) % 3
    require(card in legal(hands[actor], table, trump), "played card is illegal")
    changed = list(hands)
    changed[actor] = changed[actor] - {card}
    table += (card,)
    won = 0
    if len(table) == 3:
        led = suit(table[0])
        best = max(range(3), key=lambda i: (2 if suit(table[i]) == trump else int(suit(table[i]) == led), -(table[i] % 8)))
        leader = (leader + best) % 3
        won = int(leader == declarer)
        table = ()
    return tuple(changed), table, leader, won


def maximize(actor, declarer, misere):
    return (actor == declarer) != misere


@lru_cache(maxsize=None)
def solve(hands, table, leader, trump, declarer, misere):
    if not any(hands):
        return 0
    actor = (leader + len(table)) % 3
    values = []
    for card in legal(hands[actor], table, trump):
        changed, following, new_leader, won = play(hands, table, leader, card, trump, declarer)
        values.append(won + solve(changed, following, new_leader, trump, declarer, misere))
    return (max if maximize(actor, declarer, misere) else min)(values)


def worlds(hands, actor, excluded):
    left, right = (actor + 1) % 3, (actor + 2) % 3
    unknown = hands[left] | hands[right]
    for picker in combinations(unknown, len(hands[left])):
        possible = list(hands)
        possible[left] = frozenset(picker)
        possible[right] = unknown - possible[left]
        if all(suit(card) not in excluded[left] for card in possible[left]) and all(
                suit(card) not in excluded[right] for card in possible[right]):
            yield tuple(possible)


def verify_arm(config, deal, line, tested, field):
    hands = tuple(frozenset(card for card in range(32) if mask & (1 << card)) for mask in deal["hands"])
    require(all(len(hand) == 2 for hand in hands) and len(set.union(set(), *hands)) == 6, "two-card partition")
    leader, declarer, trump, misere = deal["leader"], deal["declarer"], config["trump"], config["misere"]
    table, taken = (), 0
    public_exclusions = [set(), set(), set()]
    forced = decisions = comparisons = 0
    for card, actual in zip(line["path"], line["decisions"], strict=True):
        actor = (leader + len(table)) % 3
        policy = config[field] if actor == tested else config["opponents"]
        require(actual["actor"] == actor and actual["policy"] == policy, "wrong actor or policy")
        options = sorted(legal(hands[actor], table, trump))
        support = list(worlds(hands, actor, public_exclusions))
        require(hands in support and len(support) == actual["support"], "public support differs")
        if len(options) == 1:
            forced += 1
            require(actual["method"] == "forced" and actual["denominator"] == actual["unique"] == actual["duplicates"] == 0
                    and actual["moves"] == [], "forced move sampled")
        else:
            decisions += 1
            require(actual["method"] == "exhaustive" and actual["denominator"] == actual["unique"] == len(support)
                    and actual["duplicates"] == 0, "exhaustive denominator differs")
            sums = [[choice, 0, 0, 0] for choice in options]
            larger = maximize(actor, declarer, misere)
            for world in support:
                values = []
                for choice in options:
                    changed, following, new_leader, won = play(world, table, leader, choice, trump, declarer)
                    values.append(taken + won + solve(changed, following, new_leader, trump, declarer, misere))
                best = (max if larger else min)(values)
                for move, value in zip(sums, values, strict=True):
                    move[1] += value
                    move[2] += value == best
                    move[3] += value == 0
            comparisons += len(sums)
            require(sums == actual["moves"], "exact estimates differ from independent minimax")
            expected = max(sums, key=lambda move: move[2] if policy == "voting@1" else move[1] if larger else -move[1])
            require(card == expected[0], "policy choice or tie order differs")
        if table and suit(card) != suit(table[0]):
            public_exclusions[actor].add(suit(table[0]))
            if trump < 4 and suit(card) != trump:
                public_exclusions[actor].add(trump)
        hands, table, leader, won = play(hands, table, leader, card, trump, declarer)
        taken += won
    require(not any(hands) and not table and taken == line["tricks"], "terminal line differs")
    return forced, decisions, comparisons


def main(path):
    payload = json.loads(path.read_text(encoding="utf-8"))
    require(payload["version"] == 1 and len(payload["positions"]) == 2, "expected two fixed oracle inputs")
    observed_modes = set()
    forced = decisions = comparisons = 0
    for sample in payload["positions"]:
        config, deal = sample["config"], sample["deal"]
        observed_modes.add(config["misere"])
        require(config["sampling"] == "uniform-distinct@1" and config["budget"] == 6, "oracle input scope")
        require(len(deal["seats"]) == 3, "missing seat pair")
        for tested, pair in enumerate(deal["seats"]):
            require(pair["tested"] == tested, "incorrect seat order")
            a, b = pair["a"], pair["b"]
            require([s["analysisSeed"] for s in a["decisions"]] == [s["analysisSeed"] for s in b["decisions"]], "unpaired seeds")
            for field in ("a", "b"):
                f, d, c = verify_arm(config, deal, pair[field], tested, field)
                forced += f
                decisions += d
                comparisons += c
            primary_difference = next((i for i, (left, right) in enumerate(zip(a["path"], b["path"], strict=True)) if left != right), -1)
            require(pair["firstDivergence"] == primary_difference, "first divergence differs")
            delta = b["tricks"] - a["tricks"]
            require(pair["delta"] == (delta if maximize(tested, deal["declarer"], config["misere"]) else -delta), "signed result differs")
    require(observed_modes == {True, False} and forced and decisions and forced + decisions == 72, "oracle coverage")
    print(f"independent oracle: 2 deals, 12 legal replays, {forced} forced actions, {decisions} exhaustive decisions, {comparisons} exact move estimates")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("native_record", type=Path)
    main(cli.parse_args().native_record)
