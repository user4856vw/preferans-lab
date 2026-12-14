#!/usr/bin/env python3
"""Measure a local child process without requiring a system time executable."""
import json
import resource
import subprocess
import sys
import time

start = time.monotonic_ns()
child = subprocess.run(sys.argv[1:], check=False)
usage = resource.getrusage(resource.RUSAGE_CHILDREN)
report = {"argv": sys.argv[1:], "exit_status": child.returncode,
          "wall_ns": time.monotonic_ns() - start, "user_seconds": usage.ru_utime,
          "system_seconds": usage.ru_stime, "peak_rss_kib": usage.ru_maxrss}
print("WP10_MEASURE_RESOURCE " + json.dumps(report), flush=True)
sys.exit(child.returncode)
