#!/usr/bin/env python3
"""Measure completed work, explicit cancellation and timeouts using one process per workload."""
import argparse
import json
import math
import os
from pathlib import Path
import signal
import statistics
import subprocess
import time

VOTE, MEAN = 'voting@1', 'expected-tricks@1'


def execute(probe, command, folder, deadline):
    folder.mkdir()
    (folder/'stdin.txt').write_text(command+'\n')
    start = time.monotonic_ns()
    expired = False
    monitoring=[]
    with (folder/'stdin.txt').open() as stdin, (folder/'stdout.json').open('w') as stdout, (folder/'stderr.log').open('w') as stderr:
        worker=subprocess.Popen([str(probe.resolve())],stdin=stdin,stdout=stdout,stderr=stderr,start_new_session=True)
        birth=Path(f'/proc/{worker.pid}/stat').read_text().rsplit(')',1)[1].split()[19]
        identity=dict(pid=worker.pid,birth_ticks=birth,argv=worker.args,started_monotonic_ns=start,deadline_s=deadline)
        (folder/'process.json').write_text(json.dumps(identity)+'\n')
        observed=0
        while True:
            now=time.monotonic_ns()
            if now-observed>=250_000_000:
                proc=Path(f'/proc/{worker.pid}/stat')
                try:
                    fields=proc.read_text().rsplit(')',1)[1].split()
                    monitoring.append(dict(monotonic_ns=now,cpu_ticks=int(fields[11])+int(fields[12]),
                        rss_pages=int(fields[21]),state=fields[0]))
                except FileNotFoundError:
                    pass
                observed=now
            pid,status,usage=os.wait4(worker.pid,os.WNOHANG)
            if pid:
                worker.returncode=os.waitstatus_to_exitcode(status)
                break
            if (time.monotonic_ns()-start)/1e9>=deadline:
                expired=True
                os.killpg(worker.pid,signal.SIGKILL)
                _,status,usage=os.wait4(worker.pid,0)
                worker.returncode=os.waitstatus_to_exitcode(status)
                break
            time.sleep(.005)
    identity.update(exit=worker.returncode,deadline_exceeded=expired,elapsed_ns=time.monotonic_ns()-start,
                    user_s=usage.ru_utime,sys_s=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,
                    reaped=True,termination_monotonic_ns=time.monotonic_ns(),stdout='stdout.json',stderr='stderr.log')
    (folder/'process.json').write_text(json.dumps(identity)+'\n')
    (folder/'progress.json').write_text(json.dumps(monitoring,indent=2)+'\n')
    if expired or worker.returncode!=0:
        return {'state':'process-timeout' if expired else 'process-failed','resources':identity}
    try:
        row=json.loads((folder/'stdout.json').read_text())
    except (ValueError,TypeError):
        return {'state':'production-no-result','resources':identity}
    if row is None:
        return {'state':'production-no-result','resources':identity}
    summary={k:v for k,v in row.items() if k!='result'}
    summary['resources']=identity
    if row['result'] is None:
        summary.update(state='cancelled',latency_ms=(row['ack_ns']-row['request_ns'])/1e6,
                       terminated_after_request_ms=(identity['termination_monotonic_ns']-row['probe_origin_ns']-row['request_ns'])/1e6)
        assert row['request_ns']>0 and row['last_progress_ns']<=row['ack_ns'] and summary['latency_ms']>=0
        return summary
    steps=[step for pair in row['result']['seats'] for arm in ('a','b') for step in pair[arm]['decisions']]
    strategic=[step for step in steps if step['denominator']]
    actual=sum(step['denominator'] for step in steps)
    summary.update(state='complete',decisions=len(steps),strategic=len(strategic),
                   evaluated=actual,distinct_worlds=sum(step['unique'] for step in steps),
                   ms_per_evaluation=row['wall_ns']/1e6/actual if actual else None,
                   ms_per_strategic_decision=row['wall_ns']/1e6/len(strategic) if strategic else None,
                   phase_evaluations=[sum(s['denominator'] for pair in row['result']['seats'] for arm in ('a','b')
                                          for i,s in enumerate(pair[arm]['decisions'])
                                          if (i*3//len(pair[arm]['decisions']))==phase) for phase in range(3)],
                   raw_archive_bytes=len(json.dumps(row['result'],separators=(',',':'),ensure_ascii=False).encode()))
    return summary


def program(probe, out):
    out.mkdir(parents=True,exist_ok=True)
    performance=[
        ('short-ordinary-16',975,3,16,0,0,0,0,2),
        ('short-ordinary-64',975,4,64,3,0,1,0,4),
        ('short-misere-256',263,5,256,4,1,0,0,8),
        ('short-misere-1024',263,5,1024,4,1,1,0,8),
        ('full-spades-16',9025,10,16,0,0,0,0,0),
        ('full-nt-64',63428,10,64,4,0,1,0,0),
        ('full-misere-256',70201,10,256,4,1,0,0,0),
        ('full-misere-1024',70201,10,1024,4,1,1,0,0),
    ]
    cancel_seeds=(('misere',70201,4,1,0),('nt',63428,4,0,0),('trump-legacy',9025,0,0,1))
    cancel=[(f'cancel-{name}-{delay}ms',seed,10,1024,trump,misere,legacy,delay,0)
            for name,seed,trump,misere,legacy in cancel_seeds for delay in (1,5,12,20,50,100)]
    results=[]
    for name,*values in performance+cancel:
        cmd=' '.join(map(str,('deal',*values,VOTE,MEAN,VOTE)))
        result=execute(probe,cmd,out/name,8 if not values[-2] else 3)
        result.update(id=name,parameters=values)
        results.append(result)
        print(json.dumps({k:v for k,v in result.items() if k!='resources'}),flush=True)
    latencies=sorted(r['latency_ms'] for r in results if r['state']=='cancelled')
    report={'workloads':results,'timing':dict(samples=len(latencies),median_ms=statistics.median(latencies) if latencies else None,
                  p95_ms=latencies[math.ceil(.95*len(latencies))-1] if latencies else None,
                  max_ms=max(latencies,default=None),target_ms=250,cooperative=True)}
    (out/'measurements.json').write_text(json.dumps(report,indent=2)+'\n')
    assert len(latencies)==len(cancel) and max(latencies)<=250,report['timing']
    assert all(r['state'] in {'complete','process-timeout'} for r in results[:len(performance)])


if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('probe',type=Path)
    cli.add_argument('evidence',type=Path)
    args=cli.parse_args()
    program(args.probe,args.evidence)
