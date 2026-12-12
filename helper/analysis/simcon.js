// Interaktiver Treiber fuer pflege_sim.exe --console (Node, nur Standardbibliothek).
//
//   const { Con } = require('./simcon');
//   const c = new Con(exe, { sets: ['hp.mittel_unter=50'], log: 'datei.log' });   // sets: --set-Liste fuer den Prozess
//   await c.cmd('start seed=1 stufe=normal uhr=15:00');   // -> { ok, raw, <feld>: <wert>, _evt: [...] }
//   await c.close();
//
// Antworten: Zeile "> ok name=wert ..." wird zu einem Objekt (Zahlen als Number, sonst String), "> err ..." -> { ok: false, raw }.
// Zeilen vor der Antwort (#evt, #begin ... #end) landen in _evt. Das Protokoll steht in src/core/console/PROTOCOL.md.
'use strict';

const cp = require('child_process');
const fs = require('fs');
const readline = require('readline');

class Con {
  constructor(exe, opts) {
    opts = opts || {};
    const args = ['--console'];
    (opts.sets || []).forEach(s => args.push('--set', s));
    this.p = cp.spawn(exe, args, { stdio: ['pipe', 'pipe', 'pipe'] });
    this.p.stderr.on('data', d => { this.stderr = (this.stderr || '') + d; });
    this.rl = readline.createInterface({ input: this.p.stdout });
    this.queue = [];
    this.waiter = null;
    this.rl.on('line', l => { if (this.waiter) { const w = this.waiter; this.waiter = null; w(l); } else this.queue.push(l); });
    this.log = opts.log ? fs.openSync(opts.log, 'w') : null;
    this.n = 0;
  }
  nextLine() {
    if (this.queue.length) return Promise.resolve(this.queue.shift());
    return new Promise(res => { this.waiter = res; });
  }
  static parse(l) {
    const d = { ok: l.startsWith('> ok'), raw: l };
    if (d.ok) {
      l.slice(4).trim().split(/\s+/).forEach(f => {
        const i = f.indexOf('=');
        if (i < 0) return;
        const k = f.slice(0, i), v = f.slice(i + 1);
        d[k] = /^-?\d+(\.\d+)?$/.test(v) ? Number(v) : v;
      });
    }
    return d;
  }
  async cmd(line) {
    this.p.stdin.write(line + '\n');
    this.n++;
    const evt = [];
    for (;;) {
      const l = await this.nextLine();
      if (l.startsWith('> ')) {
        if (this.log !== null) fs.writeSync(this.log, '$ ' + line + '\n    ' + l + '\n');
        const d = Con.parse(l);
        d._evt = evt;
        return d;
      }
      evt.push(l);
    }
  }
  /** Befehl, dessen Fehlschlag ein Programmfehler waere. */
  async must(line) {
    const d = await this.cmd(line);
    if (!d.ok) throw new Error('Konsole: "' + line + '" -> ' + d.raw);
    return d;
  }
  async close() {
    this.p.stdin.end();
    await new Promise(res => this.p.on('close', res));
    if (this.log !== null) fs.closeSync(this.log);
  }
}

/** Minute des Tages aus "uhr=hh:mm". */
function mod(d) { const [h, m] = String(d.uhr).split(':').map(Number); return h * 60 + m; }

module.exports = { Con, mod };
