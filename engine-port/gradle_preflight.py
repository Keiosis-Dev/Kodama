#!/usr/bin/env python3
"""Run a Gradle preflight task with at most one retry for transient network errors."""
import argparse
import pathlib
import re
import subprocess
import time

# Restrict retries to transport errors, not compiler errors, missing artifacts or bad credentials.
TRANSIENT = re.compile(r'(?:received status code|HTTP(?: error| status)?|status code)\s*[:=]?\s*(?:429|502|503|504)\b|(?:read|connect|connection) timed out|connection reset(?: by peer)?|temporary failure in name resolution', re.I)

def retryable(log):
    return bool(TRANSIENT.search(log))

def run(project, log, task, delay=20):
    cmd = ['bash', './gradlew', '--no-daemon', '--stacktrace', '--console=plain', task]
    for attempt in (1, 2):
        with log.open('a', encoding='utf-8') as out:
            header = f'\n=== {task}: attempt {attempt} ===\n'
            print(header, flush=True); out.write(header)
            p = subprocess.Popen(cmd, cwd=project, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
            transient = False
            for line in p.stdout:
                print(line, end='', flush=True); out.write(line)
                transient |= retryable(line)
            p.stdout.close()
            code = p.wait()
        if code == 0: return 0
        if attempt == 2 or not transient: return code
        print('Transient dependency transport failure; retrying once.', flush=True)
        time.sleep(delay)
    return code

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('project', type=pathlib.Path)
    p.add_argument('log', type=pathlib.Path)
    p.add_argument('task')
    a = p.parse_args()
    a.log.write_text('')
    raise SystemExit(run(a.project, a.log, a.task))
