"""Lokaler Server des Pflege-Simulators (nur Python-Standardbibliothek).

Liefert die Seite aus und reicht Rechnungen an pflege_sim.exe weiter; gestartet von
pflege_sim.ps1 (das vorher baut und die Pfade ermittelt). Lauscht nur auf 127.0.0.1.

    python sim_server.py --exe <pflege_sim.exe> --schema <sim_schema.json>
                         [--root <ordner>] [--port 8765]

Endpunkte:
    GET  /<datei>              Dateien aus --root (Standard: Ordner dieses Skripts,
                               tools/html-helper), z. B. pflege_sim.html, sim-config.yml
    GET  /sim_schema.json      Parameter-Schema (Datei aus --schema, Bazel-Ausgabe)
    POST /run                  Rechnung; Anfrage als JSON (Content-Type application/json):
                                 { "config": <Objekt> | "<YAML- bzw. JSON-Text>",
                                   "runs": n, "seed": n, "level": 0-3 | "normal" ... "alle",
                                   "profile": "aktiv,normal" | ["aktiv", ...],
                                   "agg": false, "trace": true, "job": "<kennung>" }
                               alles ausser "config" optional; Konfiguration per stdin an
                               pflege_sim.exe (--config - --json -).
                               Antwort: JSON von pflege_sim.exe (format "pflege_sim"),
                               HTTP 200 bei Exit 0. Fehler immer als JSON
                               { "error": "<meldung>", "exit": <code>, "stderr": "...",
                                 "result": <JSON der exe, falls vorhanden> }:
                               400 Anfrage ungueltig bzw. Exit 1, 422 Konfig-Fehler (Exit 2),
                               500 Programmfehler (anderer Exit-Code, kein gueltiges JSON),
                               409 abgebrochen (POST /cancel), 503 zu viele Rechnungen.
    GET  /progress?job=<k>     Fortschritt { "job", "running", "pct" } (pct 0-100 bzw. null)
    POST /cancel?job=<k>       laufende Rechnung beenden { "job", "cancelled": true|false }

Schutz: nur 127.0.0.1; Host-Kopf muss 127.0.0.1/localhost mit dem eigenen Port sein
(gegen DNS-Rebinding); POST nur mit Content-Type application/json bzw. ohne Rumpf und
ohne fremden Origin (gegen Anfragen fremder Webseiten).

Beenden mit Strg+C; laufende Rechnungen werden dabei beendet.
"""

import argparse
import functools
import http.server
import json
import os
import re
import subprocess
import sys
import threading
import urllib.parse

BIND_HOST = '127.0.0.1'
MAX_BODY = 4 * 1024 * 1024
MAX_JOBS = 4
JOB_RE = re.compile(r'^[A-Za-z0-9_.-]{1,64}$')
PROGRESS_RE = re.compile(rb'^\s*(\d{1,3}) %$')
OPTION_RE = re.compile(r'^[A-Za-z0-9_,.+-]{1,64}$')


class Job:
    """Eine laufende Rechnung (ein Prozess pflege_sim.exe)."""

    def __init__(self, key):
        self.key = key
        self.proc = None
        self.pct = None
        self.cancelled = False
        self.stderr = []        # Meldungszeilen der exe (ohne Fortschritt)


class SimServer(http.server.ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = False

    def __init__(self, addr, handler, exe, schema, root):
        super().__init__(addr, handler)
        self.exe = exe
        self.schema = schema
        self.root = root
        self.jobs = {}
        self.lock = threading.Lock()
        self.counter = 0

    def handle_error(self, request, client_address):
        # Browser hat die Verbindung geschlossen (z. B. Abbrechen): kein Traceback
        exc = sys.exc_info()[1]
        if isinstance(exc, (ConnectionError, TimeoutError)):
            return
        super().handle_error(request, client_address)

    def stop_jobs(self):
        with self.lock:
            jobs = list(self.jobs.values())
        for job in jobs:
            job.cancelled = True
            kill(job.proc)


def kill(proc):
    if proc is None or proc.poll() is not None:
        return
    try:
        proc.kill()
    except OSError:
        pass


def read_stderr(job, stream):
    """stderr der exe lesen: Fortschritt ("\\r 42 %") nach job.pct, sonst Meldungszeilen."""
    buf = b''
    while True:
        chunk = stream.read1(4096) if hasattr(stream, 'read1') else stream.read(4096)
        if not chunk:
            break
        buf += chunk
        parts = re.split(rb'[\r\n]', buf)
        buf = parts.pop()
        for part in parts:
            handle_stderr_line(job, part)
    if buf:
        handle_stderr_line(job, buf)


def handle_stderr_line(job, raw):
    m = PROGRESS_RE.match(raw)
    if m:
        job.pct = min(100, int(m.group(1)))
        return
    text = raw.decode('utf-8', 'replace').strip()
    if text:
        job.stderr.append(text)


def option_args(req):
    """Optionen der Anfrage -> Kommandozeilen-Argumente (ValueError bei ungueltigem Wert)."""
    args = []

    def scalar(name):
        v = req.get(name)
        if v is None:
            return None
        if isinstance(v, bool) or not isinstance(v, (int, float, str)):
            raise ValueError('"%s" muss Zahl bzw. Text sein' % name)
        if isinstance(v, float) and v.is_integer():
            v = int(v)
        s = str(v).strip()
        if not OPTION_RE.match(s) or s.startswith('-'):
            raise ValueError('"%s": ungueltiger Wert' % name)
        return s

    for name, flag in (('runs', '--runs'), ('seed', '--seed'), ('level', '--level')):
        s = scalar(name)
        if s is not None:
            args += [flag, s]
    prof = req.get('profile')
    if prof is not None:
        if isinstance(prof, list):
            if not prof or not all(isinstance(p, str) for p in prof):
                raise ValueError('"profile": Liste von Profilnamen erwartet')
            prof = ','.join(prof)
        if not isinstance(prof, str) or not OPTION_RE.match(prof.strip()) or prof.strip().startswith('-'):
            raise ValueError('"profile": ungueltiger Wert')
        args += ['--profile', prof.strip()]
    for name in ('agg', 'trace'):
        if name in req and not isinstance(req[name], bool):
            raise ValueError('"%s" muss true oder false sein' % name)
    if req.get('agg'):
        args.append('--agg')
    if req.get('trace') is False:
        args.append('--no-trace')
    return args


class Handler(http.server.SimpleHTTPRequestHandler):
    server_version = 'PflegeSim/1'
    protocol_version = 'HTTP/1.1'

    # ------------------------------------------------------------ Hilfen
    def log_message(self, fmt, *args):
        if self.path.startswith('/progress'):
            return
        sys.stderr.write('[sim_server] %s\n' % (fmt % args))

    def end_headers(self):
        self.send_header('Cache-Control', 'no-store')
        super().end_headers()

    def send_json(self, status, obj=None, raw=None):
        body = raw if raw is not None else json.dumps(obj, ensure_ascii=False).encode('utf-8')
        self.send_response(status)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        if self.command != 'HEAD':
            self.wfile.write(body)

    def host_ok(self):
        port = self.server.server_address[1]
        host = (self.headers.get('Host') or '').strip().lower()
        return host in ('127.0.0.1:%d' % port, 'localhost:%d' % port)

    def origin_ok(self):
        origin = self.headers.get('Origin')
        if origin is None:
            return True
        port = self.server.server_address[1]
        return origin.lower() in ('http://127.0.0.1:%d' % port, 'http://localhost:%d' % port)

    def query(self):
        return urllib.parse.parse_qs(urllib.parse.urlsplit(self.path).query)

    def job_key(self):
        v = self.query().get('job', [''])[0]
        return v if JOB_RE.match(v) else None

    # ------------------------------------------------------------ GET/HEAD
    def do_GET(self):
        self.route_get()

    def do_HEAD(self):
        self.route_get()

    def route_get(self):
        if not self.host_ok():
            self.send_json(403, {'error': 'Host nicht erlaubt'})
            return
        path = urllib.parse.urlsplit(self.path).path
        if path == '/sim_schema.json':
            self.send_schema()
        elif path == '/progress':
            self.send_progress()
        elif path == '/':
            self.send_response(302)
            self.send_header('Location', '/pflege_sim.html')
            self.send_header('Content-Length', '0')
            self.end_headers()
        else:
            super().do_GET() if self.command == 'GET' else super().do_HEAD()

    def send_schema(self):
        try:
            with open(self.server.schema, 'rb') as f:
                body = f.read()
        except OSError as e:
            self.send_json(500, {'error': 'sim_schema.json nicht lesbar: %s' % e})
            return
        self.send_json(200, raw=body)

    def send_progress(self):
        key = self.job_key()
        with self.server.lock:
            job = self.server.jobs.get(key) if key else None
        if job is None:
            self.send_json(200, {'job': key, 'running': False, 'pct': None})
        else:
            self.send_json(200, {'job': key, 'running': True, 'pct': job.pct})

    # ------------------------------------------------------------ POST
    def do_POST(self):
        if not self.host_ok() or not self.origin_ok():
            self.close_connection = True      # Rumpf ungelesen: Verbindung nicht weiterverwenden
            self.send_json(403, {'error': 'Anfrage von fremder Herkunft abgelehnt'})
            return
        path = urllib.parse.urlsplit(self.path).path
        if path == '/run':
            self.post_run()
        elif path == '/cancel':
            self.drain()
            self.post_cancel()
        else:
            self.drain()
            self.send_json(404, {'error': 'Unbekannter Endpunkt: %s' % path})

    def drain(self):
        try:
            n = int(self.headers.get('Content-Length') or 0)
        except ValueError:
            n = -1
        if 0 < n <= MAX_BODY:
            self.rfile.read(n)
        elif n != 0:
            self.close_connection = True      # Rumpf nicht lesbar: Verbindung nicht weiterverwenden

    def post_cancel(self):
        key = self.job_key()
        with self.server.lock:
            job = self.server.jobs.get(key) if key else None
        if job is not None:
            job.cancelled = True
            kill(job.proc)
        self.send_json(200, {'job': key, 'cancelled': job is not None})

    def post_run(self):
        ctype = (self.headers.get('Content-Type') or '').split(';')[0].strip().lower()
        try:
            n = int(self.headers.get('Content-Length') or 0)
        except ValueError:
            n = -1
        if ctype != 'application/json':
            self.drain()
            self.send_json(400, {'error': 'POST /run erwartet Content-Type application/json'})
            return
        if n <= 0 or n > MAX_BODY:
            self.drain()
            self.send_json(400, {'error': 'Anfrage leer oder zu gross (hoechstens %d Bytes)' % MAX_BODY})
            return
        try:
            req = json.loads(self.rfile.read(n).decode('utf-8'))
            if not isinstance(req, dict):
                raise ValueError('JSON-Objekt erwartet')
            if 'config' not in req:
                raise ValueError('"config" fehlt')
            cfg = req['config']
            text = cfg if isinstance(cfg, str) else json.dumps(cfg, ensure_ascii=False)
            args = option_args(req)
            key = req.get('job')
            if key is not None and (not isinstance(key, str) or not JOB_RE.match(key)):
                raise ValueError('"job": ungueltige Kennung')
        except (ValueError, UnicodeDecodeError) as e:
            self.send_json(400, {'error': 'Anfrage ungueltig: %s' % e})
            return
        self.run_exe(text, args, key)

    def run_exe(self, text, args, key):
        srv = self.server
        with srv.lock:
            if len(srv.jobs) >= MAX_JOBS:
                self.send_json(503, {'error': 'Zu viele laufende Rechnungen (hoechstens %d)' % MAX_JOBS})
                return
            if key is None:
                srv.counter += 1
                key = 'auto-%d' % srv.counter
            old = srv.jobs.get(key)
            job = Job(key)
            srv.jobs[key] = job
        if old is not None:          # gleiche Kennung: alte Rechnung ersetzt
            old.cancelled = True
            kill(old.proc)
        cmd = [srv.exe, '--config', '-', '--json', '-', '--quiet', '--progress'] + args
        try:
            try:
                job.proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                            stderr=subprocess.PIPE)
            except OSError as e:
                self.send_json(500, {'error': 'pflege_sim.exe nicht startbar: %s' % e, 'exit': None})
                return
            if job.cancelled:
                kill(job.proc)
            reader = threading.Thread(target=read_stderr, args=(job, job.proc.stderr), daemon=True)
            reader.start()
            try:
                job.proc.stdin.write(text.encode('utf-8'))
                job.proc.stdin.close()
            except OSError:
                pass             # exe hat sich vor dem Lesen beendet (Aufruffehler) -> Exit-Code zaehlt
            out = job.proc.stdout.read()
            code = job.proc.wait()
            reader.join(5)
        finally:
            with srv.lock:
                if srv.jobs.get(key) is job:
                    del srv.jobs[key]
        self.answer(job, code, out)

    def answer(self, job, code, out):
        stderr = '\n'.join(job.stderr)
        if job.cancelled:
            self.send_json(409, {'error': 'Rechnung abgebrochen', 'exit': code, 'cancelled': True})
            return
        result = None
        if out.strip():
            try:
                result = json.loads(out.decode('utf-8'))
            except (ValueError, UnicodeDecodeError):
                result = None
        if code == 0 and result is not None:
            self.send_json(200, raw=out)
            return
        if code == 0:
            msg, status = 'pflege_sim.exe lieferte kein gueltiges JSON', 500
        elif code == 1:
            msg, status = 'Aufruf- bzw. Lesefehler', 400
        elif code == 2:
            msg, status = 'Fehler in der Konfiguration', 422
        else:
            msg, status = 'pflege_sim.exe beendet mit Exit-Code %s' % code, 500
        errors = result.get('errors') if isinstance(result, dict) else None
        if errors:
            msg += ': ' + '; '.join(str(e) for e in errors[:5])
        elif stderr and code != 2:
            msg += ': ' + stderr.splitlines()[-1]
        self.send_json(status, {'error': msg, 'exit': code, 'stderr': stderr, 'result': result})


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description='Lokaler Server des Pflege-Simulators (nur 127.0.0.1).')
    ap.add_argument('--exe', required=True, help='Pfad zu pflege_sim.exe')
    ap.add_argument('--schema', required=True, help='Pfad zu sim_schema.json')
    ap.add_argument('--root', default=here, help='ausgelieferter Ordner (Standard: Ordner dieses Skripts)')
    ap.add_argument('--port', type=int, default=8765, help='Port (Standard 8765)')
    a = ap.parse_args()
    for what, p, isdir in (('--exe', a.exe, False), ('--schema', a.schema, False), ('--root', a.root, True)):
        if not (os.path.isdir(p) if isdir else os.path.isfile(p)):
            sys.stderr.write('[sim_server] FEHLER: %s nicht gefunden: %s\n' % (what, p))
            return 1
    root = os.path.abspath(a.root)
    handler = functools.partial(Handler, directory=root)
    try:
        srv = SimServer((BIND_HOST, a.port), handler, os.path.abspath(a.exe), os.path.abspath(a.schema), root)
    except OSError as e:
        sys.stderr.write('[sim_server] FEHLER: Port %d auf %s nicht verfuegbar: %s\n' % (a.port, BIND_HOST, e))
        return 1
    sys.stderr.write('[sim_server] http://%s:%d/  exe=%s  schema=%s\n' % (BIND_HOST, a.port, srv.exe, srv.schema))
    try:
        srv.serve_forever(poll_interval=0.25)
    except KeyboardInterrupt:
        pass
    finally:
        srv.stop_jobs()
        srv.server_close()
    return 0


if __name__ == '__main__':
    sys.exit(main())
