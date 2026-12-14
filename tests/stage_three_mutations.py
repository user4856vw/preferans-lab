#!/usr/bin/env python3
"""Build and run deliberately defective copies in external scratch space."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

from stage_three_records import check_record
from stage_three_oracle import Checker


def command(argv, folder, label, env=None, timeout=90):
    target=folder/f'{label}.json'
    start=time.monotonic_ns()
    run=subprocess.run([str(x) for x in argv],capture_output=True,encoding='utf-8',env=env,timeout=timeout)
    target.write_text(json.dumps({'argv':list(map(str,argv)),'elapsed_ns':time.monotonic_ns()-start,
                                  'exit':run.returncode,'stdout':run.stdout,'stderr':run.stderr},indent=2)+'\n')
    return run


def edited(path,old,new,folder):
    original=path.read_text()
    assert original.count(old)==1,(str(path),old)
    mutant=original.replace(old,new,1)
    dest=folder/path.name
    dest.write_text(mutant)
    (folder/'mutation.json').write_text(json.dumps({'path':str(path),'original_sha256':sha256(original.encode()).hexdigest(),
        'mutation_sha256':sha256(mutant.encode()).hexdigest(),'original':old,'mutated':new},indent=2)+'\n')
    return dest


def reversed_check(probe):
    duel='deal 6 4 7 4 1 0 0 5 voting@1 expected-tricks@1 expected-tricks@1'
    got,stderr=Checker(probe).call([duel])
    assert len(got)==1 and got[0]['result'] is not None,stderr
    try:
        check_record(got[0]['result'],dict(cards=4,trump=4,misere=True,budget=7,
                     a='voting@1',b='expected-tricks@1',opponents='expected-tricks@1',sampling='uniform-distinct@1'))
    except AssertionError as error:
        if 'reversed B-A' not in str(error):
            raise
        return str(error)
    return None


def native(root, build, probe, out):
    cases=[
        ('hidden-allocation','experiment.cpp','    return view;','''    if (auto hand=position.hand[(actor+2)%seats])
        view.forbidden[(actor+1)%seats] |= bit(std::countr_zero(hand));
    return view;''','isolation'),
        ('support-off-by-one','engine.cpp','return count[0][info.remaining[a]][info.remaining[b]];',
            'return count[0][info.remaining[a]][info.remaining[b]]+1;','allocations'),
        ('nonuniform-selection','experiment.cpp',
            'if (!selected.insert(bounded_random(rng, rank + 1)).second) selected.insert(rank);',
            'selected.insert(rank);','sampling'),
        ('incorrect-denominator','experiment.cpp','    ++result.denominator;','    result.denominator+=2;','sampling'),
        ('reversed-b-minus-a','experiment.cpp',
            'return ((tested == position.declarer) != position.misere) ? taken : -taken;',
            'return ((tested == position.declarer) != position.misere) ? -taken : taken;','signed'),
    ]
    tested=[]
    for name,file,old,new,group in cases:
        folder=out/name
        folder.mkdir()
        variant=edited(root/'src'/file,old,new,folder)
        compiler=['c++','-std=c++20','-O2','-pthread','-DCONSOLE','-DFINAL_RELEASE',
                  '-I',root/'src','-I',root/'vendor/solver']
        binary=folder/'probe'
        build_run=command([*compiler,root/'tests/stage_three_probe.cpp',variant,build/'libpref.a',build/'libupstream.a',
                           '-o',binary],folder,'build')
        assert build_run.returncode==0, build_run.stderr
        if group=='signed':
            assert reversed_check(probe) is None
            reason=reversed_check(binary)
            assert reason
            (folder/'comparison.json').write_text(json.dumps({'control':'pass','mutant_failure':reason})+'\n')
        else:
            check=[sys.executable,root/'tests/stage_three_oracle.py']
            for suffix,path,exitcode in (('control',probe,0),('mutant',binary,1)):
                result=command([*check,path,folder/f'{suffix}-raw.json','--groups',group],folder,suffix)
                assert result.returncode==exitcode,(name,result.stdout,result.stderr)
                if exitcode:
                    assert 'FAIL ' in result.stdout
        tested.append(name)
        print(f'{name} positive control passed, defective implementation detected',flush=True)
    return tested


def jvm(root, classes, deps, out):
    base=root/'app/src/main/java/org/preferanslab'
    cases=[
        ('independent-seat-variance','PairedExperiment.java',
         'double error=Math.sqrt((completed*squares-sum*sum)/(double)completed/(completed-1)/completed)/3;',
         'double error=Math.sqrt((completed*squares-sum*sum)/(double)completed/(completed-1)/completed)/Math.sqrt(27);',
         'smallSampleIntervalUsesIndependentDealClusters'),
        ('duplicate-recovered-record','PairedExperimentArchive.java',
         '            require(tally.completed>=previous.completed,"missing committed deal");',
         '''            if (tally.completed==1) {
                tally.completed*=2;tally.wins*=2;tally.ties*=2;tally.losses*=2;
                tally.sum*=2;tally.squares*=2;tally.differentLines*=2;
            }
            require(tally.completed>=previous.completed,"missing committed deal");''',
         'validRawCapsuleRecoversWhenManifestWasLost'),
        ('publish-partial-record','PairedExperimentArchive.java',
         '''                Replay incoming=new Replay(capsule(manifest,new JSONObject(payload)));
                require(incoming.index==ordinal,"invalid deal identity");
                byte[] bytes=incoming.document.toString().getBytes(StandardCharsets.UTF_8);''',
         '''                JSONObject incoming=capsule(manifest,new JSONObject(payload));
                require(DealArchive.integer(incoming.getJSONObject("deal"),"index")==ordinal,"invalid deal identity");
                byte[] bytes=incoming.toString().getBytes(StandardCharsets.UTF_8);''',
         'rejectsPublicationOfIncompleteArmsEvenWhenTotalsArePlausible'),
    ]
    jars=os.pathsep.join(map(str,sorted(deps.glob('host-deps/*.jar'))+sorted(deps.glob('downloads/*.jar'))))
    head=['java','--add-opens=java.base/java.io=ALL-UNNAMED',f'-Djava.library.path={classes.parent}',
          '-Drobolectric.offline=true',f'-Drobolectric.dependency.dir={deps}/host-sdk','-cp']
    future=['org.preferanslab.HostTestRunner','org.preferanslab.StageThreeQualificationVerification']
    control=out/'control-host'
    control.mkdir()
    baseline=command([*head,f'{classes}:{jars}',*future],control,'executed')
    assert baseline.returncode==0,(baseline.stdout,baseline.stderr)
    tested=[]
    for name,file,old,new,test in cases:
        folder=out/name
        folder.mkdir()
        variant=edited(base/file,old,new,folder)
        target=folder/'classes'
        target.mkdir()
        result=command(['java','com.sun.tools.javac.Main','-encoding','UTF-8',
                        '-cp',f'{classes}:{jars}','-d',target,variant],folder,'build')
        assert result.returncode==0,result.stderr
        result=command([*head,f'{target}:{classes}:{jars}',*future],folder,'executed')
        assert result.returncode==1 and f'HOST_FAILED org.preferanslab.StageThreeQualificationVerification#{test}' in result.stdout,(
            name,result.stdout,result.stderr)
        assert f'HOST_PASSED org.preferanslab.StageThreeQualificationVerification#{test}' in baseline.stdout
        tested.append(name)
        print(f'{name} positive control passed, defective implementation detected',flush=True)
    checks=out/'test-discovery'
    checks.mkdir()
    result=command(['java','com.sun.tools.javac.Main','-cp',f'{classes}:{jars}','-d',checks,
        root/'tests/host-verification/HostRunnerChecks.java'],checks,'build')
    assert result.returncode==0,result.stderr
    for name,expected,*names in (('pass',0,'Pass'),('skip',1,'Skip'),('abort',1,'Abort'),
                                 ('duplicate',2,'Pass','Pass'),('empty',1,'Empty')):
        argv=['java','-cp',f'{checks}:{classes}:{jars}','org.preferanslab.HostTestRunner',
              *(f'org.preferanslab.HostRunnerChecks${n}' for n in names)]
        result=command(argv,checks,name)
        assert result.returncode==expected,(name,result.stdout,result.stderr)
        required={'pass':'HOST_PASSED','skip':'HOST_SKIPPED','abort':'HOST_ABORTED',
                  'duplicate':'HOST_INVALID','empty':'HOST_FAILED'}[name]
        assert required in result.stdout+result.stderr
    print('strict discovery passed positive control and rejected ignored, aborted, duplicate and empty cases')
    return tested


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for arg in ('root','build','probe','classes','deps','evidence'):
        parser.add_argument(arg,type=Path)
    args=parser.parse_args()
    args.evidence.mkdir(parents=True,exist_ok=True)
    report={'native':native(args.root,args.build,args.probe,args.evidence),
            'jvm':jvm(args.root,args.classes,args.deps,args.evidence)}
    (args.evidence/'summary.json').write_text(json.dumps(report,indent=2)+'\n')
