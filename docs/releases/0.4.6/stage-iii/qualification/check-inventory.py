#!/usr/bin/env python3
"""Compare test and corpus identities independently of reported passing counts."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET


def load(path):
    return json.loads(path.read_text())


def set_unique(values):
    assert len(set(values))==len(values), 'duplicate test or case identity'
    return set(values)


def verify(start, source, full, reverse, research):
    native=ET.parse(full/'native/ctest.xml').getroot()
    native_rows=native.findall('.//testcase')
    assert all(not list(n) or all(c.tag in ('properties','system-out','system-err') for c in n) for n in native_rows)
    native_ids=set_unique([n.attrib['name'] for n in native_rows])
    additions=native_ids-set(start['prior_native'])
    assert set(start['prior_native'])<=native_ids
    assert additions=={'paired_independent_streams','paired_worker_record_identity','paired_solver_cancellation_recovery'}
    host=load(full/'migration-local/test-inventory.json')
    reversed_host=load(reverse/'test-inventory.json')
    assert host.keys()==reversed_host.keys()==start['prior_host'].keys()
    extra=[]
    for group in host:
        current=set_unique(host[group])
        assert current==set_unique(reversed_host[group]) and set(start['prior_host'][group])<=current
        extra.extend(current-set(start['prior_host'][group]))
    assert len(extra)==14 and all(i.startswith('StageThreeQualificationVerification#') for i in extra)
    android=(full/'migration-local/discovery.txt').read_text().splitlines()
    assert set_unique(android)==set(start['prior_android'])
    faults=load(full/'fault/results.json')['tests']
    assert set(faults)==set(start['prior_faults']) and all(r['status']=='pass' for r in faults.values())
    corpus_path='docs/releases/0.4.6/stage-ii/corrections/corpus/index.json'
    catalogue_path='app/src/main/assets/training-library.json'
    for name in (corpus_path,catalogue_path):
        by_file=hashlib.sha256((source/name).read_bytes()).hexdigest()
        assert by_file==start['source_review_inputs'][name]
        by_baseline=subprocess.check_output(['git','-C',str(source),'show',f'{start["accepted_stage_ii"]}:{name}'])
        assert hashlib.sha256(by_baseline).hexdigest()==by_file
    stored=load(source/corpus_path)
    cases={r['id']:r for r in stored['cases']}
    catalogue=[r['id'] for r in load(source/catalogue_path) if 'hands' in r or 'auction' in r]
    assert set_unique(list(cases))==set(start['case_ids']) and len(cases)==331
    assert set_unique(catalogue)==set(start['playable_ids']) and len(catalogue)==164
    beauty_ids={f'AK-BEAUTY-{i:03d}' for i in range(1,19) if i!=9}
    beauty_ids.update({'AK-BEAUTY-009/A','AK-BEAUTY-009/B'})
    assert beauty_ids=={r['id'] for r in cases.values() if r['category']=='kaplun_beauty'}
    assert {'AK-BEAUTY-006','AK-CALC-009'}<=set(catalogue)
    for i in range(1,9):
        key=f'AK-CALC-{i:03d}'
        assert key in cases and key not in catalogue and 'playable_fixture_sha256' not in cases[key]
        expected='complete_before_unknown_discard' if i==4 else 'partial_decision'
        assert cases[key]['information']==expected
        assert cases[key]['stage_ii_validation']=='verified_source_transcription'
    results=load(research/'results.json')['cases']
    assert len(results)==59 and all(row['exit_status']==0 for row in results)
    executed=[r for r in results if not r['id'].endswith(('-compile','-configure','-build'))]
    assert len(executed)==30
    print(json.dumps(dict(baseline=start['accepted_stage_ii'],native=len(native_ids),native_added=sorted(additions),
        host={k:len(v) for k,v in host.items()},host_added=sorted(extra),faults=len(faults),
        android_compiled_and_discovered=len(android),android_executed=0,case_ids=len(cases),playable_ids=len(catalogue),
        case_categories=sorted({str(r.get('category')) for r in cases.values()}),
        research=len(executed), research_build_steps=len(results)-len(executed),unchanged_corpus_digests=start['source_review_inputs'],
        stage_ii_research_refs=len(stored['branches'])-1),indent=2))


if __name__=='__main__':
    cli=argparse.ArgumentParser()
    for arg in ('initial_inventory','source','full','reverse','research'):
        cli.add_argument(arg,type=Path)
    opt=cli.parse_args()
    verify(load(opt.initial_inventory),opt.source,opt.full,opt.reverse,opt.research)
