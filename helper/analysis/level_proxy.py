"""Stand-in for "pflege_sim.exe --console" that lets testkind play on the level Leicht: every line of testkind is passed to
the real exe unchanged, except that "start ... stufe=0 ..." gets the level name instead of the number (the console
accepts "leicht" by name only, testkind only knows the numbers 0-3). Started by testkind through a generated .cmd file
(see profile_grades.py); configured by environment variables:

  LEVEL_PROXY_TARGET  path of pflege_sim.exe
  LEVEL_PROXY_LEVEL   level name to put into "start" (empty = pass through unchanged)
  LEVEL_PROXY_STATS   JSON file with the counters written at the end (starts, rewritten starts, reported levels, errors)

After every "start" the proxy asks "get schwierigkeit" itself (read only, not forwarded) and counts what the console reports.
The protocol is one reply line ("> ...") per command, so the proxy works strictly command by command.
"""
import json
import os
import subprocess
import sys


def main():
    target = os.environ['LEVEL_PROXY_TARGET']
    level = os.environ.get('LEVEL_PROXY_LEVEL', '')
    stats_file = os.environ.get('LEVEL_PROXY_STATS', '')
    child = subprocess.Popen([target] + sys.argv[1:], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    stats = {'commands': 0, 'starts': 0, 'rewritten': 0, 'errors': 0, 'reported': {}}
    inp = sys.stdin.buffer
    out = sys.stdout.buffer

    def exchange(line, forward):
        child.stdin.write(line)
        child.stdin.flush()
        while True:
            reply = child.stdout.readline()
            if not reply:
                raise SystemExit(3)
            if forward:
                out.write(reply)
            if reply.startswith(b'> '):
                return reply

    try:
        while True:
            line = inp.readline()
            if not line:
                break
            stats['commands'] += 1
            is_start = line.startswith(b'start ')
            if is_start:
                stats['starts'] += 1
                if level:
                    new = line.replace(b' stufe=0 ', b' stufe=' + level.encode('ascii') + b' ', 1)
                    if new != line:
                        stats['rewritten'] += 1
                    line = new
            reply = exchange(line, True)
            if reply.startswith(b'> err'):
                stats['errors'] += 1
            if is_start:
                got = exchange(b'get schwierigkeit\n', False).decode('utf-8', errors='replace').strip()
                stats['reported'][got] = stats['reported'].get(got, 0) + 1
            out.flush()
    finally:
        child.stdin.close()
        child.wait()
        if stats_file:
            with open(stats_file, 'w', encoding='utf-8', newline='') as f:
                f.write(json.dumps(stats))


if __name__ == '__main__':
    main()
