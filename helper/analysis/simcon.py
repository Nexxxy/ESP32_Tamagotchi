"""Interaktiver Treiber fuer pflege_sim.exe --console (Python, nur Standardbibliothek).

  from simcon import Con
  c = Con(exe, {'sets': ['hp.mittel_unter=50'], 'log': 'datei.log'})   # sets: --set-Liste fuer den Prozess
  c.cmd('start seed=1 stufe=normal uhr=15:00')   # -> Args { ok, raw, <feld>: <wert>, _evt: [...] }
  c.close()

Antworten: Zeile "> ok name=wert ..." wird zu einem Objekt (Zahlen als Zahl, sonst Text), "> err ..." -> { ok: False, raw }.
Zeilen vor der Antwort (#evt, #begin ... #end) landen in _evt. Das Protokoll steht in src/core/console/PROTOCOL.md.
Der Treiber arbeitet synchron (je Con ein Prozess); mehrere Con parallel gehen ueber Threads (siehe echt.py / runAll).
"""
import re
import subprocess
import threading

import common as C
from common import Args


class Con:
    def __init__(self, exe, opts=None):
        opts = opts or {}
        args = [exe, '--console']
        for s in (opts.get('sets') or []):
            args += ['--set', s]
        self.p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.stderr = ''
        self._errBuf = []
        self._errThread = threading.Thread(target=self._drainErr, daemon=True)
        self._errThread.start()
        self.log = open(opts['log'], 'w', encoding='utf-8', newline='') if opts.get('log') else None
        self.n = 0

    def _drainErr(self):
        for chunk in iter(lambda: self.p.stderr.read(4096), b''):
            self._errBuf.append(chunk.decode('utf-8', errors='replace'))
            self.stderr = ''.join(self._errBuf)

    def nextLine(self):
        b = self.p.stdout.readline()
        if b == b'':
            raise RuntimeError('Konsole beendet (kein Ausgabe mehr). stderr: ' + ''.join(self._errBuf).strip()[:300])
        s = b.decode('utf-8', errors='replace')
        if s.endswith('\n'):
            s = s[:-1]
        if s.endswith('\r'):
            s = s[:-1]
        return s

    @staticmethod
    def parse(l):
        d = Args(ok=l.startswith('> ok'), raw=l)
        if d['ok']:
            for f in l[4:].strip().split():
                i = f.find('=')
                if i < 0:
                    continue
                k, v = f[:i], f[i + 1:]
                d[k] = C.jsNumber(v) if re.fullmatch(r'-?\d+(\.\d+)?', v) else v
        return d

    def cmd(self, line):
        self.p.stdin.write((line + '\n').encode('utf-8'))
        self.p.stdin.flush()
        self.n += 1
        evt = []
        while True:
            l = self.nextLine()
            if l.startswith('> '):
                if self.log is not None:
                    self.log.write('$ ' + line + '\n    ' + l + '\n')
                d = Con.parse(l)
                d['_evt'] = evt
                return d
            evt.append(l)

    def must(self, line):
        """Befehl, dessen Fehlschlag ein Programmfehler waere."""
        d = self.cmd(line)
        if not d['ok']:
            raise RuntimeError('Konsole: "' + line + '" -> ' + d['raw'])
        return d

    def close(self):
        try:
            self.p.stdin.close()
        except OSError:
            pass
        self.p.wait()
        self._errThread.join(timeout=5)
        if self.log is not None:
            self.log.close()


def mod(d):
    """Minute des Tages aus "uhr=hh:mm"."""
    h, m = [C.jsNumber(x) for x in C.S(d['uhr']).split(':')]
    return h * 60 + m
