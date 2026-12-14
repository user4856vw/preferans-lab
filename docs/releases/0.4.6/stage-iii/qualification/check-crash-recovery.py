#!/usr/bin/env python3
"""Kill separate host VMs at durable journal boundaries and inspect them in fresh VMs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import time

cli=argparse.ArgumentParser()
for name in ('classes','deps','output'):
    cli.add_argument(name,type=Path)
opts=cli.parse_args()
out=opts.output.resolve()
out.mkdir(parents=True)
fixtures=out/'fixtures'
fixtures.mkdir()
probe=Path(__file__).with_name('CrashJournalVerification.java')
deps=opts.deps.resolve()
classes=opts.classes.resolve()
jars=':'.join(str(p) for p in sorted(deps.glob('host-deps/*.jar'))+sorted(deps.glob('downloads/*.jar')))
build=['java','com.sun.tools.javac.Main','-cp',f'{classes}:{jars}','-d',str(out),str(probe)]
result=subprocess.run(build,capture_output=True,encoding='utf-8',timeout=30)
(out/'compile.json').write_text(json.dumps({'argv':build,'exit':result.returncode,'stdout':result.stdout,'stderr':result.stderr})+'\n')
result.check_returncode()
command=['java','--add-opens=java.base/java.io=ALL-UNNAMED',f'-Djava.library.path={classes.parent}',
         '-Drobolectric.offline=true',f'-Drobolectric.dependency.dir={deps}/host-sdk',
         '-cp',f'{out}:{classes}:{jars}','org.preferanslab.HostTestRunner','org.preferanslab.CrashJournalVerification']
observations=[]
for boundary in ('committed-before-header','record-temporary','manifest-temporary','recover','recover'):
    marker=fixtures/'ready'
    marker.unlink(missing_ok=True)
    label=f'{len(observations)}-{boundary}'
    stdout=out/(label+'.stdout')
    stderr=out/(label+'.stderr')
    start=time.monotonic_ns()
    env=dict(os.environ,QUALIFICATION_CRASH_FIXTURE=str(fixtures),QUALIFICATION_CRASH_MODE=boundary)
    with stdout.open('w') as log, stderr.open('w') as errors:
        p=subprocess.Popen(command,env=env,stdout=log,stderr=errors,start_new_session=True)
        killed=False
        try:
            if boundary!='recover':
                while p.poll() is None and not marker.exists() and time.monotonic_ns()-start<20_000_000_000:
                    time.sleep(.025)
                assert p.poll() is None and marker.read_text()==boundary,boundary
                killed=True
                os.killpg(p.pid,signal.SIGKILL)
            status=p.wait(timeout=20)
        finally:
            if p.poll() is None:
                os.killpg(p.pid,signal.SIGKILL)
                p.wait(timeout=5)
    assert status==(-9 if killed else 0),(label,status,stdout.read_text(),stderr.read_text())
    row=dict(mode=boundary,argv=command,pid=p.pid,process_killed=killed,exit=status,elapsed_ns=time.monotonic_ns()-start,
             stdout=stdout.name,stderr=stderr.name,fd_journal_verified=True)
    if boundary=='recover':
        row['manifest_sha256']=hashlib.sha256((fixtures/'recovery-result.json').read_bytes()).hexdigest()
    else:
        row['message']=boundary
    observations.append(row)
    (out/'crash-observations.json').write_text(json.dumps(observations,indent=2)+'\n')
    print(json.dumps(row),flush=True)
assert observations[-2]['manifest_sha256']==observations[-1]['manifest_sha256']
