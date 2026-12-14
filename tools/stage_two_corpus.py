#!/usr/bin/env python3
"""Reproduce the Stage II corpus inventory and the application catalogue from pinned Git objects."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from collections import Counter

from verify_stage_two_sources import ARCHIVE_NAME, ARCHIVE_SHA256, PHOTO_NUMBERS, PHOTOS, RECOVERY, require

ROOT = Path(__file__).resolve().parents[1]
STAGE = ROOT / "docs/releases/0.4.6/stage-ii"
BASE = "5213a988421a403b54bb720a5f543eaf5e814b81"
REVIEWED = "fb10fc7497dd3b4d0c42a03195830cbcb143e547"
LIBRARY = ROOT / "app/src/main/assets/training-library.json"
INVENTORY = RECOVERY / "index.json"
SUITS = {"S": 0, "H": 1, "D": 2, "C": 3, "N": 4, "NT": 4, "M": 5}
DECK = (1 << 32) - 1
RAS_ID = re.compile(r'\{"(AK-R-\d\d\d[a-z]?)",\{([^}]+)\},([^\n]+)')
CARDS = re.compile(r"\b[SHDC][AKQJT987]\b")
BRANCH_COUNT = 32


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])


def output(path, value, check, compact=False):
    if compact:
        rows=[json.dumps(row,ensure_ascii=False,sort_keys=True) for row in value]
        data="[\n  "+",\n  ".join(rows)+"\n]\n"
    else:
        data=json.dumps(value,ensure_ascii=False,sort_keys=True,indent=2)+"\n"
    if check:
        if path.read_text(encoding="utf-8") != data:
            raise SystemExit(f"stale or modified {path.relative_to(ROOT)}")
    else:
        path.write_text(data, encoding="utf-8")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def source_path(path):
    if path.startswith(("tests/literature/", "research/")):
        return True
    if path.startswith("docs/releases/"):
        return False
    return bool(re.search(r"/[^/]*(?:kaplun|lesnoy|erik|literatur|preferans-de|etude|gambit|vienna|"
                          r"raspas|beauty|shrewd|razboynik|piter-skak|research-computational-budget)[^/]*$", path, re.I))


def tree_index(refs):
    entries = {}
    counts = {}
    for branch, revision in refs.items():
        count = 0
        for line in git("ls-tree", "-r", "-z", revision).decode().split("\0"):
            if not line:
                continue
            meta, path = line.split("\t", 1)
            _, kind, blob = meta.split()
            if kind != "blob" or not source_path(path):
                continue
            count += 1
            key = path, blob
            if key not in entries:
                data = git("cat-file", "blob", blob)
                entries[key] = {"path": path, "git_blob": blob, "sha256": sha(data), "bytes": len(data), "refs": []}
            entries[key]["refs"].append(branch)
        counts[branch] = count
    return [entries[key] for key in sorted(entries)], counts


def text(ref, path):
    return git("show", f"{ref}:{path}").decode("utf-8")


def card_list(source):
    cards = ["SHDC".index(token[0]) * 8 + "AKQJT987".index(token[1]) for token in CARDS.findall(source)]
    if len(set(cards)) != len(cards):
        raise ValueError(f"duplicate cards: {source}")
    return cards


def mask(source):
    return sum(1 << card for card in card_list(" ".join(source) if isinstance(source, list) else source))


def playable(hands, mode, first, declarer, *, level=0, recorded="", talon="", profile=0):
    masks = [mask(hand) for hand in hands]
    count = masks[0].bit_count()
    if any(hand.bit_count() != count for hand in masks) or sum(masks) != masks[0] | masks[1] | masks[2]:
        raise ValueError("invalid indexed deal")
    absent = DECK ^ (masks[0] | masks[1] | masks[2])
    if mode == -1 and mask(talon) != absent:
        raise ValueError("invalid indexed raspas talon")
    return dict(hands=masks, mode=mode, leader=first, declarer=declarer, level=level, profile=profile,
                recorded=card_list(recorded), talon=card_list(talon), discard=absent if count == 10 else 0,
                out=absent if count < 10 else 0)


def source_line(data, pattern):
    match = re.search(pattern, data, re.I | re.M)
    return match.group(1).strip() if match else None


def metadata_pages(data):
    return list(dict.fromkeys(re.findall(r"(?:\bpp?\.?\s*|\bpages?\s+|\bстр\.\s*)(\d{2,3}(?:[–-]\d{2,3})?)", data, re.I)))


class Catalogue:
    def __init__(self, refs):
        self.refs = refs
        self.inventory = []
        self.library = []

    def case(self, ident, group, ref, paths, source, pages, state, note, *, fixture=None, expected=None, title=None):
        revision = self.refs[ref]
        provenance = []
        for path in paths:
            data = git("show", f"{revision}:{path}")
            provenance.append(dict(path=path, git_blob=git("rev-parse", f"{revision}:{path}").decode().strip(), sha256=sha(data)))
        row = dict(id=ident, category=group, source=source, source_pages=pages, source_ref=ref,
                   source_commit=revision, inputs=provenance, previous_validation=state,
                   stage_ii_validation="see Stage II evidence for replayed checks", limitation=note)
        if expected is not None:
            row["expected"] = expected
        if fixture is not None:
            row["playable_fixture_sha256"] = sha(json.dumps(fixture, sort_keys=True, separators=(",", ":")).encode())
        self.inventory.append(row)
        if group != "erik_tables":
            self.library.append(dict(id=ident, source=group if group in {"experiment", "glossary"} else "literature",
                title=title or ident, note=note, provenance=f"{ident} @ {revision}", **(fixture or {})))

    def etudes(self):
        path = "tests/literature/preferans-de.psv"
        ref_path = "tests/literature/preferans-de-reference.psv"
        inputs = [path, ref_path, "docs/preferans-de-corpus.md"]
        reference = dict(line.split("|", 1) for line in text(BASE, ref_path).splitlines())
        seen = set()
        for row in text(BASE, path).splitlines():
            ident, suit, declarer, leader, *parts = row.split("|")
            seen.add(ident)
            if ident in ("040", "041", "067", "072"):
                continue
            for mode in "SHDCN" if suit == "*" else suit:
                name = f"ETUDE-{ident}"+(f"-{mode}" if suit == "*" else "")
                fixture = playable(parts[:3], SUITS[mode], int(leader), int(declarer), recorded=parts[3])
                fixture["cursor"] = fixture["recorded"]
                note = "Значения из фиксированной проверки. Источник и соглашения описаны в docs/preferans-de-corpus.md."
                if ident in ("014w", "021w"):
                    note = "Сконструированный проверочный расклад. Исходная полная диаграмма отсутствует."
                self.case(name, "etudes", "baseline", inputs, f"https://preferans.de/{ident[:3]}", [],
                          "baseline_fixed_position", note, fixture=fixture, expected=reference[ident+mode if suit=="*" else ident])
        for number in ("040", "041", "067", "072"):
            seen.add(number)
            self.case("ETUDE-"+number, "etudes", "baseline", inputs+["tests/literature/corpus.cpp"],
                      f"https://preferans.de/{number}", [], "baseline_discard_enumeration",
                      "Для 12 карт проверяются отдельные варианты сноса. Исходный вопрос нельзя открыть как один готовый контракт.",
                      expected=reference[number])
        missing = {"012":"Требуется исходное множество неизвестных раскладов.",
                   "024":"Проверяется выбор контракта для неполной информации.",
                   "033":"Показана только одна рука для распасов.",
                   "034":"Известна только часть распределения на распасах.",
                   "044":"Часть достоинств на исходной диаграмме не читается.",
                   "053":"Полного расклада для торговой задачи нет."}
        for number, reason in missing.items():
            seen.add(number)
            self.case("ETUDE-"+number,"etudes","baseline",inputs,f"https://preferans.de/{number}",[],
                      "source_gap",reason)
        assert sorted({i[:3] for i in seen}) == [f"{i:03d}" for i in range(1,73)]

    def kaplun_play(self):
        closed_levels=(6,7,6,7,6,7,6,6,7,6,6,6)
        for number in range(4,16):
            ident=f"AK-{number:03d}"
            note=f"tests/literature/{ident}.md"
            program=f"tests/literature/kaplun{number:03d}.cpp"
            prose=text(BASE,note)
            cpp=text(BASE,program)
            fixture=cpp_position(cpp, alt=1 if number==4 else None)
            fixture["level"]=closed_levels[number-4]
            self.case(ident,"kaplun_closed","baseline",[note,program],"А. Каплун · закрытый розыгрыш",
                      metadata_pages(prose), "baseline_native_case",
                      "Историческое решение и проверка по сведениям игрока описаны в исходной задаче.",
                      fixture=fixture)
            if number==4:
                self.case("AK-004/counterfactual","kaplun_closed","baseline",[note,program],
                    "А. Каплун · закрытый розыгрыш",metadata_pages(prose),"baseline_native_case",
                    "Проверочный контрпример. В исходной задаче этого расклада нет.",fixture=dict(cpp_position(cpp,alt=0),level=6))
        ref="research/kaplun-open-play"
        open_levels=(7,7,7,7,6,6,0,6,6,6,7,7,6,10,7)
        for number in range(1,16):
            ident=f"AK-O-{number:03d}"
            note=f"tests/literature/{ident}.md"
            program=f"tests/literature/kaplun_open{number:03d}.cpp"
            prose=text(self.refs[ref],note)
            cpp=text(self.refs[ref], program)
            default=cpp_position(cpp, allow_modified=number==9)
            if default:
                default["level"]=open_levels[number-1]
            if number==7:
                for suffix,index in (("primary",1),("alternate",0)):
                    fixture=cpp_position(cpp, alt=index)
                    self.case(ident if suffix=="primary" else f"{ident}/{suffix}","kaplun_open",ref,[note,program],"А. Каплун · открытый розыгрыш",
                              metadata_pages(prose),"historical_reference","Два варианта расположения карт из теста.",
                              fixture=fixture)
            else:
                self.case(ident,"kaplun_open",ref,[note,program],"А. Каплун · открытый розыгрыш",
                    metadata_pages(prose),"historical_reference",
                    "Точное решение и дополнительные ветви сохранены в исходном тесте." if default
                    else "Параметризованный исходный тест. Отдельные расклады нельзя подменять одной версией.",
                    fixture=default)
        ref="research/kaplun-problems"
        for number in range(2,11):
            digits=f"{number:03d}"
            path=f"tests/literature/kaplun_problem{digits}.cpp"
            cpp=text(self.refs[ref],path)
            self.case(f"AK-P-{digits}","kaplun_problems",ref,[path,f"tests/literature/kaplun_problem{digits}.py"],
                "А. Каплун · задачи",metadata_pages(cpp),"historical_reference",
                "Эталонные действия и контрольные расчёты хранятся в исходных тестах.",fixture=cpp_position(cpp))
        ref="research/kaplun-bidding"
        paths=git("ls-tree","-r","--name-only",self.refs[ref],"tests/literature").decode().splitlines()
        for number in range(1,16):
            digits=f"{number:03d}"
            note=f"docs/research/kaplun-bidding{digits}.md"
            tests=[path for path in paths if f"kaplun_bidding{digits}." in path]
            assert any(path.endswith(".cpp") for path in tests)
            prose=text(self.refs[ref], note)
            fixture,limitation=bidding_fixture(number,prose,text(self.refs[ref],f"tests/literature/kaplun_bidding{digits}.cpp"))
            self.case(f"AK-B-{digits}","kaplun_bidding",ref,[note,*tests],
                "А. Каплун · торговля", metadata_pages(prose), "historical_reference",limitation,fixture=fixture)

    def raspas(self):
        ref="research/raspas-literature-regression"
        path="tests/literature/kaplun_passout_cases.hpp"
        rows=list(RAS_ID.finditer(text(self.refs[ref],path)))
        assert len(rows)==18
        for row in rows:
            ident, hands, data=row.groups()
            talon, order, history, favorite, note=re.findall(r'"([^"]*)"',data)
            assert order.endswith(talon)
            fixture=playable(re.findall(r'"([^"]+)"',hands),-1,0,0,talon=talon,recorded=history)
            fixture["cursor"]=fixture["recorded"]
            self.case(ident,"kaplun_raspas",ref,[path,"docs/kaplun-passout-regression.md"],"А. Каплун · распасы",
                      ["191–218"],"historical_public_support",note,fixture=fixture,
                      expected={"reference_moves":favorite,"feasible_worlds":int(re.search(r'",(\d+),',data)[1])})
        early="research/kaplun-r014-early-exhaustive"
        self.case("AK-R-014a/early-exhaustive","kaplun_raspas",early,
                  ["tests/literature/kaplun_r014_early.cpp","tests/literature/kaplun_r014_early_aggregate.py"],
                  "А. Каплун · распасы",["191–218"],"historical_bounded_search",
                  "Расширенная независимая проверка раннего выбора. Неполные результаты поиска не являются опровержением.")

    def beauty(self):
        ref="research/kaplun-beauty-008"
        base="tests/literature/kaplun/beauty/"
        path=base+"validation_manifest.json"
        manifest=json.loads(text(self.refs[ref],path))
        ledger=json.loads(text(self.refs[ref],base+"gate_ledger.json"))
        assert [x["id"] for x in manifest["cases"]]==ledger["expected_ids"]
        for case in manifest["cases"]:
            ident=case["id"]
            variants=case.get("variants",[case])
            for variant in variants:
                variant_id=ident+"/"+variant["id"] if variant is not case else ident
                fixture=None
                if variant.get("hands"):
                    fixture=playable(variant["hands"],5 if case["misere"] else SUITS[case["trump"]],
                        case["leader"],case["declarer"],level=case.get("contract_level") or 0)
                note="См. ограничения транскрипции и статуса в исходном реестре."
                if ident=="AK-BEAUTY-006":
                    note="В текущих ветках нет подтверждённых исходных карт для этой позиции."
                self.case(variant_id,"kaplun_beauty",ref,[path,base+"gate_ledger.json"], manifest["source"],
                    case.get("source_pages") or ([case["source_page"]] if case.get("source_page") else []),
                    case["migration_status"],note,fixture=fixture,expected={k:case[k] for k in ("root_assertions","tactical_assertions")})
        self.case("AK-SHREWDNESS-SOURCE","kaplun_shrewdness",ref,[base+"README.md",path],
                  "А. Каплун · Преферанс и…",[],"source_gap",
                  "Найдена ссылка на главу в атрибуции. Отдельный подтверждённый набор позиций для этой главы отсутствует в проверенных деревьях.")

    def other(self):
        for ident, program, first, dec, mode in (("LIT-001","vienna.cpp",1,0,0),("LIT-003","gambit.cpp",1,2,2)):
            note=f"tests/literature/{ident}.md"
            prose=text(BASE,note)
            hands=[re.search(rf"^{seat}: (.+)$",prose,re.M)[1] for seat in "WES"]
            source=source_line(prose,r"(https://game-wiki\.guru/\S+?\.html)")
            fixture=playable(hands,mode,first,dec)
            if ident=="LIT-003":
                fixture["level"]=6
                fixture["recorded"]=card_list("S7")
                fixture["cursor"]=fixture["recorded"]
            self.case(ident,"lesnoy","baseline",[note,f"tests/literature/{program}"],source,[],
                      "baseline_native_case","Позиция из исходной транскрипции. Полный расклад доступен для открытой оценки.",fixture=fixture)
        ref="research/lesnoy-raspas-ablation"
        self.case("LESNOY-RASPAS-PILOT","lesnoy",ref,["research/lesnoy/README.md","research/lesnoy/raspas_ablation.cpp"],
                  "Д. Лесной · Русский преферанс",["5–7","14"],"historical_pilot",
                  "Опубликован числовой пример расчёта. Полного записанного розыгрыша для него нет.")
        ref="research/hybrid-contract-order"
        for number in (2,4,9):
            path=f"tests/literature/erik/table{number}.tsv"
            repeat=Counter()
            for row in text(self.refs[ref],path).splitlines():
                if not row or row.startswith("#"):
                    continue
                page, holding, *_=row.split("|")
                key=f"ERIK-T{number}-{page}-{holding}"
                repeat[key]+=1
                self.case(f"{key}-{repeat[key]:02d}","erik_tables",ref,[path,"docs/research/erik-p0-suit-audit.md"],
                  "Э. М. Александров и Э. И. Эрик · Современный преферанс",[page],"historical_suit_audit",
                  "Одномастная модель. Данные не задают полный расклад.",expected=row)
        for ident, target, title in (("GLOSSARY-SQUEEZE","LIT-001","Сквиз · Венский удар"),
            ("GLOSSARY-RUFF","LIT-003","Козырной гамбит"),
            ("GLOSSARY-MISERE","ETUDE-002","Мизер · проверка свободного выхода"),
            ("GLOSSARY-RASPAS","AK-R-001","Распасы · прикуп определяет масть")):
            original=next(item for item in self.library if item["id"]==target)
            self.library.append(dict(original,id=ident,title=title,source="glossary",origin=target))
        for ident, target, title in (("EXPERIMENT-R014a","AK-R-014a","AK-R-014a · ранний выбор"),
            ("EXPERIMENT-VIENNA","LIT-001","Л.001 · тест точного решателя")):
            original=next(item for item in self.library if item["id"]==target)
            self.library.append(dict(original,id=ident,title=title,source="experiment",origin=target))

    def recovered(self):
        path = RECOVERY / "recovered-cases.json"
        transcription = json.loads(path.read_text(encoding="utf-8"))
        manifest_path = RECOVERY / "handoff-manifest.json"
        photos = {row["path"]: row for row in json.loads(manifest_path.read_text(encoding="utf-8"))["files"]}
        require(set(photos) == PHOTOS, "recovery manifest has missing or unrelated photos")
        cases = transcription["cases"]
        require(transcription["schema_version"] == 1 and [case["id"] for case in cases] == list(PHOTO_NUMBERS),
                "recovery transcription must include Beauty 006 and all nine ordered CALC cases")
        expected_hands = ((7, 7, 7), (10,), (10,), (10,), (12, 10, 10), (12,), (10,), (10,), (4,), (10, 10, 10))
        first_pages = (172, 220, 221, 223, 225, 226, 227, 228, 229, 231)
        playable_ids = {"AK-BEAUTY-006", "AK-CALC-009"}
        source = transcription["source"]
        for case, sizes, first_page in zip(cases, expected_hands, first_pages, strict=True):
            ident = case["id"]
            beauty = ident == "AK-BEAUTY-006"
            require(case["chapter"] == ("Красота" if beauty else "Расчётливость"), f"wrong chapter: {ident}")
            members = case["photos"]
            require(set(map(int, members)) == set(PHOTO_NUMBERS[ident]) and
                    min(members.values()) == first_page and
                    set(members.values()) == set(range(first_page, max(members.values())+1)), f"photo coverage: {ident}")
            references = [dict(photos[f"{ident}/01_source/100001{number}.webp"], page=members[str(number)])
                          for number in PHOTO_NUMBERS[ident]]
            diagram = case["diagram"]
            require(set(diagram) <= set("WES"), f"unrecognized seat: {ident}")
            cards = [checked_cards(diagram[seat]) for seat in "WES" if seat in diagram]
            assigned = set().union(*cards)
            require(tuple(map(len, cards)) == sizes and len(assigned) == sum(sizes), f"invalid source holding: {ident}")
            if "public_talon" in case.get("at_decision", {}):
                talon = checked_cards(case["at_decision"]["public_talon"])
                require(len(talon) == 2 and not assigned.intersection(talon), f"invalid public talon: {ident}")
            fixture = None
            if ident in playable_ids:
                lines = case["legal_lines"]
                require(len(lines) == (2 if beauty else 1), f"missing legal continuation: {ident}")
                for line in lines:
                    require(checked_cards(line["cards"]) == assigned, f"incomplete continuation: {ident}")
                require(len({line["cards"] for line in lines}) == len(lines), f"duplicate continuations: {ident}")
                level, suit = case["contract"][:1], case["contract"][1:]
                fixture = playable([diagram[seat] for seat in "WES"], SUITS[suit], "WES".index(case["leader"]),
                    "WES".index(case["declarer"]), level=int(level), recorded=lines[0]["cards"], profile=0 if beauty else 2)
                if beauty:
                    printed, corrected = case["printed_line"].split(), lines[0]["cards"].split()
                    require(len(printed) == len(corrected) == 21 and printed.count("D8") == 2 and
                            [i for i,(before,after) in enumerate(zip(printed,corrected)) if before != after] == [12] and
                            printed[12] == "D8" and corrected[12] == "D9", "Beauty 006 printed discrepancy changed")
                    fixture["lines"] = [card_list(lines[1]["cards"])]
                else:
                    require(mask(case["discard"]) == fixture["discard"] and fixture["discard"].bit_count() == 2,
                            f"printed discard does not match the hands: {ident}")
                fixture["revealed"] = True
            else:
                require("legal_lines" not in case, f"recorded line would assign unpublished cards: {ident}")

            evidence = dict(archive=ARCHIVE_NAME, archive_sha256=ARCHIVE_SHA256, photos=references,
                transcription=path.relative_to(ROOT).as_posix(), handoff_manifest=manifest_path.relative_to(ROOT).as_posix())
            note = case["limits"]
            title = f"{ident} · {case['chapter']} · {case['title']}"
            if fixture:
                summary = " ".join((case["author_analysis"], note, "Варианты в Учебном столе восстановлены по описанию."))
            else:
                seat_labels = {"W": "Запад", "E": "Восток", "S": "Юг"}
                suit_labels = dict(zip("SHDC", "♠♥♦♣"))
                holdings = [seat_labels[seat] + " — " + " ".join(card[1] + suit_labels[card[0]] for card in hand.split())
                            for seat, hand in diagram.items()]
                summary = " · ".join((case["question"], *holdings, case["author_analysis"], note))
            row = next((row for row in self.inventory if row["id"] == ident), None)
            if row is None:
                row = dict(id=ident, category="kaplun_calculation", previous_validation="source_gap")
                self.inventory.append(row)
            row.update(source=f"{source}. Глава «{case['chapter']}»", source_pages=sorted(set(members.values())),
                recovered_source=evidence, stage_ii_validation="engine_fixture" if fixture else "verified_source_transcription",
                information=case["information"], limitation=note)
            if fixture:
                row["playable_fixture_sha256"] = sha(json.dumps(fixture, sort_keys=True, separators=(",", ":")).encode())
            if beauty:
                row["recovered_exact"] = case["exact"]
            library = dict(id=ident, source="literature", title=title, note=summary,
                provenance=f"{ident} · с. {', '.join(map(str,row['source_pages']))} · SHA-256 {ARCHIVE_SHA256}", **(fixture or {}))
            if beauty:
                index = next(i for i, item in enumerate(self.library) if item["id"] == ident)
                self.library[index] = library
            else:
                self.library.append(library)

        alias = "AK-SHREWDNESS-SOURCE"
        row = next(row for row in self.inventory if row["id"] == alias)
        row.update(stage_ii_validation="resolved_source_locator", resolved_by=list(PHOTO_NUMBERS)[1:],
                   limitation="Источники главы «Расчётливость» восстановлены в AK-CALC-001–009.")
        item = next(item for item in self.library if item["id"] == alias)
        item.update(title="Расчётливость · указатель", note=row["limitation"])


def checked_cards(source):
    cards = source.split()
    require(len(card_list(source)) == len(cards) and all(CARDS.fullmatch(card) for card in cards),
            f"invalid source cards: {source}")
    return set(cards)


def bidding_fixture(number, prose, cpp):
    def literal(name):
        return " ".join(CARDS.findall(re.search(rf"\b{name}\s*=\s*hand\(\{{([^}}]+)\}}\)",cpp)[1]))

    def prose_hands():
        return re.search(r": ([SHDC][AKQJT987] [SHDC][AKQJT987] [SHDC][AKQJT987][SHDCAKQJT987 /]+)\.",prose)[1].split(" / ")

    def before(hands,talon):
        masks=[mask(hand) for hand in hands]
        assert len(masks)==3 and all(m.bit_count()==10 for m in masks)
        assert sum(masks)==(masks[0]|masks[1]|masks[2]) and mask(talon)==DECK ^ sum(masks)
        return dict(auction=dict(hands=masks,talon=card_list(talon),first=0))

    pre="Исходный расклад перед торговлей. Можно провести свой аукцион по действующим правилам. Исторический протокол и отличия правил описаны в источнике."
    post="Запись после сноса. Исходный прикуп или полный протокол торговли отсутствует. Исторические результаты и условия в исходном тесте."
    if number==1:
        return before([literal("own"),"ST S8 CQ C8 C7 DJ DT HK HJ H7","S9 CK CJ C9 DA DK DQ D8 HA H8"],"S7 D7"),pre
    if number==2:
        return playable([literal("first"),literal("second"),literal("third")],3,0,2,level=7,
            recorded="SA S8 ST S9 SJ SK CT C8 CJ H7 HA H8 C9 CK CA H9"),post
    if number==3:
        hands=[literal("hfirst"),literal("hsecond"),literal("hero")]
        fixture=before(hands,"ST DJ")
        hands[2]=hands[2].replace("HQ HT","ST DJ")
        fixture.update(playable(hands,0,0,2,level=6,recorded="HK H7 S9 CA C7 CJ"))
        return fixture,pre
    if number in (8,13,14,15):
        talon=re.search(r"Talon ([SHDC][AKQJT987] [SHDC][AKQJT987])",prose)[1]
        return before(prose_hands(),talon),pre
    if number in (5,6,12):
        mode, dec, level, history={
            5:(3,0,6,""),6:(3,1,7,"S7 SA ST CA C7 CT CJ C9 CK"),12:(2,2,7,"S7 SJ SA DA D9 D7 DK C9 DJ"),
        }[number]
        return playable(prose_hands(),mode,0,dec,level=level,recorded=history),post
    if number==10:
        hands=re.search(r"post-discard: first ([^.]+); second ([^.]+); third ([^.]+)",prose).groups()
        return playable(hands,2,0,1,level=8),post
    if number in (9,11):
        talon=re.search(r"Talon ([SHDC][AKQJT987] [SHDC][AKQJT987])",prose)[1]
        return playable(prose_hands(),-1,0,0,talon=talon,profile=2),(
            "Расклад для распасов по правилам Ленинграда. Исторический счёт и порядок ходов хранятся в исходном тесте.")
    if number==7:
        return None,"Исторические распасы и расчёт на четверых. Отдельная исследовательская конвенция Питер-Скака здесь недоступна."
    return None,"Исходно задана только рука разыгрывающего. Варианты скрытых рук образуют расчётную выборку."


def cpp_position(cpp, alt=None, allow_modified=False):
    """Extract literal initial positions. Parameterized constructions need explicit mappings."""
    root=re.search(r"(?:Position|auto) root\([^)]*\)\s*\{(.*?)\bvalidate\(p\)",cpp,re.S)
    if not root:
        return None
    data=root[1]
    match=re.search(r"p\.hand\s*=\s*\{(.*?)\};",data,re.S)
    if not match:
        return None
    hands=[]
    found=re.findall(r'hand\(([^()]*)\)',match[1])
    for hand in found:
        if "?" in hand:
            if alt is None:
                return None
            hands.append(re.findall(r'"([^"]+)"',hand)[alt])
        else:
            hands.append(" ".join(re.findall(r'"([^"]+)"',hand)))
    if len(hands)!=3 or (not allow_modified and "p.hand[1]=" in data.replace(" ","") and "if(!discard)" not in data):
        return None
    declarer=source_line(data,r"p\.declarer\s*=\s*([0-2]);")
    first=source_line(data,r"p\.leader\s*=\s*([0-2]);")
    mode=source_line(data,r"p\.trump\s*=\s*([0-4]|no_trump);")
    if None in (declarer,first,mode):
        return None
    mode=5 if "p.misere=true" in data.replace(" ","") else 4 if mode=="no_trump" else int(mode)
    printed=source_line(cpp,r'\bprinted\s*=\s*seq\("([^"]+)"\)') or ""
    if alt is not None and mode==5:
        printed="HJ HK" if alt==1 else ""
    return playable(hands,mode,int(first),int(declarer),recorded=printed)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare regenerated data with tracked artifacts")
    args=parser.parse_args()
    refs={"baseline":BASE}
    for ref in (STAGE/"research-refs.tsv").read_text().splitlines():
        revision, branch=ref.split("\t")
        assert re.fullmatch(r"[a-f0-9]{40}",revision)
        branch=branch.removeprefix("refs/heads/")
        assert branch.startswith("research/") and branch not in refs
        refs[branch]=revision
    assert len(refs)==BRANCH_COUNT+1
    artifacts,counts=tree_index(refs)
    sealed=json.loads((STAGE.parent/"stage-i/baseline/inventory.json").read_text())
    preserve=next(value for value in sealed.values() if isinstance(value,dict) and
        any(isinstance(item,dict) and item.get("scope")=="corpus" for item in value.values()))
    expected={p:row["sha256"] for p,row in preserve.items() if row.get("scope")=="corpus"}
    assert len(expected)==37
    for path,digest in expected.items():
        assert sha((ROOT/path).read_bytes())==digest,path
    catalog=Catalogue(refs)
    catalog.etudes()
    catalog.kaplun_play()
    catalog.raspas()
    catalog.beauty()
    catalog.other()
    history = dict(schema_version=1, baseline_path_digests=expected, branches=refs,
        branch_source_counts=counts, source_artifacts=artifacts, cases=catalog.inventory)
    require(history == json.loads(text(REVIEWED, str((STAGE/"corpus.json").relative_to(ROOT)))),
            "previous Stage II corpus changed before applying recoveries")
    require(catalog.library == json.loads(text(REVIEWED, str(LIBRARY.relative_to(ROOT)))),
            "previous Stage II catalogue changed before applying recoveries")
    catalog.recovered()
    ids=[case["id"] for case in catalog.inventory]
    assert len(ids)==len(set(ids))
    assert set(item["id"] for item in catalog.library if item["source"]=="literature") <= set(ids)
    assert len({item["id"] for item in catalog.library})==len(catalog.library)
    history.update(schema_version=2, previous_inventory=f"{STAGE.relative_to(ROOT)}/corpus.json@{REVIEWED}")
    output(INVENTORY,history,args.check)
    output(LIBRARY,catalog.library,args.check,compact=True)
    print(f"verified {len(expected)} baseline paths, {len(refs)-1} research refs, {len(artifacts)} path/blob pairs, "
          f"{len(ids)} cases, {sum('hands' in item or 'auction' in item for item in catalog.library)} playable catalogue entries")


if __name__=="__main__":
    main()
