#pragma once
#include <Arduino.h>

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>NanoVNA</title>
<style>
body{margin:0;padding:8px;background:#111;color:#eee;font:14px sans-serif;max-width:600px}
canvas{width:100%;display:block;margin-top:8px;background:#000}
input,select,button{font-size:16px;padding:4px;margin:2px}
input{width:5.5em}
#term{height:91px;height:7lh;overflow:auto;background:#000;color:#6f6;font:11px monospace;white-space:pre-wrap;margin:4px 0;padding:4px}
#cross{color:#f8f;white-space:pre-line;margin-top:4px}
#bar{display:flex;align-items:center;gap:8px;padding:4px 8px;margin:-8px -8px 8px;background:#222;cursor:pointer}
#bar .more{margin-left:auto;color:#999}
#status{position:fixed;inset:0;overflow:auto;background:#111;padding:12px}
#status td{padding:3px 10px 3px 0;vertical-align:top}
#status pre{white-space:pre-wrap;background:#000;padding:6px;font-size:12px}
footer{text-align:center;color:#999;margin-top:12px}
#info{font-size:18px;margin-top:6px;white-space:pre-line}
</style></head><body>
<div id="bar" role="button" tabindex="0">
<svg width="34" height="18" viewBox="0 0 34 18"><rect id="shell" x="1" y="1" width="28" height="16" rx="2" fill="none" stroke="#ccc" stroke-width="2"/><rect x="30" y="5" width="3" height="8" fill="#ccc"/><g id="cells"></g></svg>
<span id="batt">NanoVNA battery --</span><span class="more">Status &#8250;</span>
</div>
<div id="status" hidden>
<button id="close">Close</button><button id="refresh">Refresh</button>
<h3>NanoVNA</h3><table id="vnaRows"></table><pre id="vnaInfo"></pre>
<h3>Bridge</h3><label>UART speed <select id="baud"></select></label><table id="bridgeRows"></table>
</div>
<select id="band"></select>
<input id="f1" type="number" step="any" min="0.01" max="1500"> - <input id="f2" type="number" step="any" min="0.01" max="1500"> MHz
<button id="go">Set</button><button id="ref">Ref</button>
<div id="info">waiting for NanoVNA...</div>
<div id="cross"></div>
<canvas id="swr" width="600" height="320"></canvas>
<canvas id="smith" width="600" height="600"></canvas>
<hr>
<div>UART <button id="pause">Pause</button><button id="clear">Clear</button><button id="export">Export</button></div>
<pre id="term"></pre>
<footer><hr>&copy; 2026 by YO3EDC.<br>Created with <span style="color:#e33">&#9829;</span></footer>
<script>
const $ = id => document.getElementById(id);
const BANDS = {'80m':[3.4,3.9],'40m':[6.9,7.3],'30m':[10,10.2],'20m':[13.9,14.45],
  '17m':[18,18.2],'15m':[20.9,21.55],'12m':[24.8,25.1],'10m':[28,29.7],'6m':[50,52],
  '2m':[144,146],'70cm':[430,440]};

class Sweep {
  constructor(d) { this.start = d.start; this.stop = d.stop; this.g = d.s11; }
  freq(i) { return this.start + (this.stop - this.start) * i / (this.g.length - 1); }
  swr(i) {
    const m = Math.min(Math.hypot(...this.g[i]), 0.999);
    return (1 + m) / (1 - m);
  }
  z(i) { return Sweep.impedance(this.g[i]); }
  static impedance([a, b]) {
    const d = (1 - a) ** 2 + b * b || 1e-9;
    return [50 * (1 - a * a - b * b) / d, 100 * b / d];
  }
  best() { return this.g.reduce((m, _, i) => this.swr(i) < this.swr(m) ? i : m, 0); }
  nearest(f) {
    const i = Math.round((f - this.start) / (this.stop - this.start) * (this.g.length - 1));
    return Math.max(0, Math.min(this.g.length - 1, i));
  }
  describe(i) {
    const [r, x] = this.z(i);
    return `${(this.freq(i) / 1e6).toFixed(3)} MHz  SWR ${this.swr(i).toFixed(2)}  ` +
      `${r.toFixed(1)} ${x < 0 ? '-' : '+'} j${Math.abs(x).toFixed(1)}`;
  }
}

// Points where the SWR crosses a limit, interpolated between sweep samples.
class Crossings {
  constructor(sweep, limit = 2) {
    this.limit = limit;
    this.mag = (limit - 1) / (limit + 1);          // |gamma| at the limit
    this.startsBelow = this.below(sweep.g[0]);
    this.points = [];
    for (let i = 1; i < sweep.g.length; i++)
      if (this.below(sweep.g[i - 1]) !== this.below(sweep.g[i])) this.points.push(this.between(sweep, i));
  }
  below(g) { return Math.hypot(...g) <= this.mag; }
  between(sweep, i) {
    const a = sweep.g[i - 1], b = sweep.g[i];
    const m = Math.hypot(...a), t = (this.mag - m) / (Math.hypot(...b) - m);
    const mix = (x, y) => x + (y - x) * t;
    return { freq: mix(sweep.freq(i - 1), sweep.freq(i)), down: this.below(b),
             g: [mix(a[0], b[0]), mix(a[1], b[1])] };
  }
  label(p) { return `${p.down ? '\u25bc' : '\u25b2'}${(p.freq / 1e6).toFixed(3)}`; }
  line(p) {
    const [r, x] = Sweep.impedance(p.g);
    return `${this.label(p)} MHz  ${r.toFixed(1)} ${x < 0 ? '-' : '+'} j${Math.abs(x).toFixed(1)}`;
  }
  // Frequency ranges at or below the limit; "open" = continues past the sweep edge.
  ranges(sweep) {
    const edges = this.points.map(p => ({ freq: p.freq, open: false }));
    if (this.startsBelow) edges.unshift({ freq: sweep.start, open: true });
    if (edges.length % 2) edges.push({ freq: sweep.stop, open: true });
    return edges.flatMap((e, i) => i % 2 ? [] : [this.width(e, edges[i + 1])]);
  }
  width(a, b) {
    const khz = ((b.freq - a.freq) / 1e3).toFixed(0);
    return `SWR\u2264${this.limit}: ${(a.freq / 1e6).toFixed(3)} - ${(b.freq / 1e6).toFixed(3)} MHz, ` +
      `${a.open || b.open ? 'at least ' : ''}${khz} kHz`;
  }
  report(sweep) {
    const ranges = this.ranges(sweep);
    if (!ranges.length) return [`SWR>${this.limit} across the whole sweep`];
    const lines = this.points.map(p => this.line(p)).concat(ranges);
    return lines.length > 12 ? lines.slice(0, 12).concat('...') : lines;
  }
}

class Chart {
  constructor(id) { this.el = $(id); this.c = this.el.getContext('2d'); }
  clear() { this.c.clearRect(0, 0, this.el.width, this.el.height); this.grid(); }
  line(pts, color, width = 3) {
    this.c.beginPath();
    pts.forEach((p, i) => i ? this.c.lineTo(...p) : this.c.moveTo(...p));
    this.c.strokeStyle = color; this.c.lineWidth = width; this.c.stroke();
  }
  circle(x, y, r, color) {
    this.c.beginPath(); this.c.arc(x, y, r, 0, 2 * Math.PI);
    this.c.strokeStyle = color; this.c.lineWidth = 1; this.c.stroke();
  }
  dot(p, color) {
    this.c.beginPath(); this.c.arc(...p, 7, 0, 2 * Math.PI);
    this.c.fillStyle = color; this.c.fill();
  }
  text(s, x, y) { this.c.fillStyle = '#999'; this.c.font = '18px sans-serif'; this.c.fillText(s, x, y); }
}

class SwrChart extends Chart {
  y(s) { return 310 - (Math.min(s, 5) - 1) / 4 * 300; }
  x(s, f) { return 40 + (f - s.start) / (s.stop - s.start) * 550; }
  point(s, i) { return [this.x(s, s.freq(i)), this.y(s.swr(i))]; }
  grid() {
    for (const v of [1, 1.5, 2, 3, 4, 5]) {
      this.line([[40, this.y(v)], [590, this.y(v)]], '#333', 1);
      this.text(v, 6, this.y(v) + 6);
    }
  }
  trace(s, color) { this.line(s.g.map((_, i) => this.point(s, i)), color); }
  crossings(s, cross) {
    this.line([[40, this.y(cross.limit)], [590, this.y(cross.limit)]], '#585', 1);
    cross.points.forEach((p, i) => this.flag(s, cross, p, i));
  }
  flag(s, cross, p, i) {
    const x = this.x(s, p.freq), y = this.y(cross.limit);
    this.line([[x, y], [x, 310]], '#f4f', 1);
    this.dot([x, y], '#f4f');
    this.text(cross.label(p), Math.max(40, Math.min(x - 35, 520)), i % 2 ? y + 26 : y - 12);
  }
}

class SmithChart extends Chart {
  point(s, i) { return [300 + 290 * s.g[i][0], 300 - 290 * s.g[i][1]]; }
  grid() {
    this.c.save();
    this.c.beginPath(); this.c.arc(300, 300, 290, 0, 2 * Math.PI); this.c.clip();
    for (const r of [0.2, 0.5, 1, 2, 5]) this.circle(300 + 290 * r / (r + 1), 300, 290 / (r + 1), '#444');
    for (const x of [0.2, 0.5, 1, 2, 5])
      for (const sign of [1, -1]) this.circle(590, 300 - sign * 290 / x, 290 / x, '#444');
    this.c.restore();
    this.circle(300, 300, 290, '#888');
    this.circle(300, 300, 290 / 3, '#585');   // SWR 2
    this.line([[10, 300], [590, 300]], '#444', 1);
  }
  crossings(s, cross) {
    for (const p of cross.points) this.dot([300 + 290 * p.g[0], 300 - 290 * p.g[1]], '#f4f');
  }
  trace(s, color) { this.line(s.g.map((_, i) => this.point(s, i)), color); }
}

// Everything received since page load (or Clear), kept for export.
class UartRecorder {
  constructor() { this.clear(); }
  clear() { this.chunks = []; this.size = 0; this.trimmed = false; }
  add(chunk) {
    this.chunks.push(chunk);
    this.size += chunk.length;
    while (this.size > 10e6) { this.size -= this.chunks.shift().length; this.trimmed = true; }
  }
  fileName() {
    const stamp = new Date().toISOString().slice(0, 19).replace(/[-:]/g, '').replace('T', '_');
    return `nanovna_uart_${stamp}Z.log`;
  }
  download() {
    const head = this.trimmed ? ['## oldest data trimmed (10 MB limit)\n'] : [];
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob(head.concat(this.chunks), { type: 'text/plain' }));
    a.download = this.fileName();
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
  }
}

class Terminal {
  constructor() {
    this.el = $('term'); this.pos = 0; this.text = ''; this.paused = false;
    this.recorder = new UartRecorder();
    $('export').onclick = () => this.recorder.download();
    $('pause').onclick = () => this.toggle();
    $('clear').onclick = () => this.clear();
  }
  clear() {
    this.text = this.el.textContent = '';
    this.recorder.clear();
  }
  toggle() {
    this.paused = !this.paused;
    $('pause').textContent = this.paused ? 'Resume' : 'Pause';
  }
  async poll() {
    const res = await fetch('/log?since=' + this.pos, { signal: AbortSignal.timeout(3000) });
    this.pos = Number(res.headers.get('X-Pos'));
    const chunk = await res.text();
    if (!chunk) return;
    this.recorder.add(chunk);              // records even while paused
    if (!this.paused) this.append(chunk);
  }
  append(chunk) {
    const atEnd = this.el.scrollHeight - this.el.scrollTop - this.el.clientHeight < 30;
    this.text = (this.text + chunk).slice(-20000);
    this.el.textContent = this.text;
    if (atEnd) this.el.scrollTop = this.el.scrollHeight;
  }
}

class Battery {
  // Approximate Li-ion discharge curve: [millivolts, percent]
  static CURVE = [[3300, 0], [3500, 5], [3700, 20], [3800, 45], [3900, 65], [4000, 78], [4100, 90], [4200, 100]];
  constructor(mv) { this.mv = mv; }
  percent() {
    const c = Battery.CURVE;
    if (this.mv <= c[0][0]) return 0;
    for (let i = 1; i < c.length; i++) {
      const [v0, p0] = c[i - 1], [v1, p1] = c[i];
      if (this.mv <= v1) return Math.round(p0 + (p1 - p0) * (this.mv - v0) / (v1 - v0));
    }
    return 100;
  }
  // [bars, colour]
  level() {
    const p = this.percent();
    if (p < 5) return [0, 'red'];
    if (p <= 20) return [1, 'yellow'];
    if (p <= 50) return [2, 'yellow'];
    if (p <= 75) return [3, 'limegreen'];
    return [4, 'darkgreen'];
  }
  volts() { return (this.mv / 1000).toFixed(2) + ' V'; }
}

class StatusView {
  static SPEEDS = [19200, 38400, 57600, 115200, 230400, 460800, 921600];
  constructor() {
    for (const v of StatusView.SPEEDS) $('baud').add(new Option(v, v));
    $('baud').onchange = () => this.setBaud();
    $('bar').onclick = () => this.open();
    $('bar').onkeydown = e => { if (e.key === 'Enter') this.open(); };
    $('close').onclick = () => { $('status').hidden = true; };
    $('refresh').onclick = () => this.poll(true);
    this.next = 0;
  }
  open() { $('status').hidden = false; this.poll(true); }
  async tick() { if (Date.now() >= this.next) await this.poll(false); }
  async poll(refresh) {
    this.next = Date.now() + ($('status').hidden ? 5000 : 2000);
    try {
      const res = await fetch('/status' + (refresh ? '?refresh=1' : ''), { signal: AbortSignal.timeout(3000) });
      this.show(await res.json());
    } catch (e) { this.showBar(null); }
  }
  // Null when the H4 has not answered recently.
  battery(d) {
    const mv = parseInt(d.vbat, 10);
    return d.age_vbat >= 0 && d.age_vbat < 45 && mv > 0 ? new Battery(mv) : null;
  }
  async setBaud() {
    $('baud').blur();
    const res = await fetch('/baud', { method: 'POST', body: new URLSearchParams({ baud: $('baud').value }) });
    if (!res.ok) alert('The bridge refused this speed');
  }
  // Leaves the list alone while the user has it open.
  showBaud(baud) {
    const list = $('baud');
    if (document.activeElement === list) return;
    if (![...list.options].some(o => o.value === String(baud))) list.add(new Option(baud, baud));
    list.value = baud;
  }
  // DipStick keeps the NanoVNA-D number in "version"; its own is only in "info".
  firmware(d) {
    const dt = /\b(DT-[\d.]+|Lite \d[\w.-]*)/.exec(d.info || '');
    return dt ? `DipStick ${dt[0]} (NanoVNA-D ${d.version || '?'})` : d.version || '--';
  }
  show(d) {
    const b = this.battery(d);
    this.showBar(b);
    this.rows('vnaRows', {
      'Battery voltage': b ? `${b.volts()} (${b.mv} mV)` : '--',
      'Charge (estimate)': b ? b.percent() + ' %' : '--',
      'Firmware': this.firmware(d), 'Calibration': d.cal || 'none reported',
      'Bandwidth': d.bandwidth || '--',
      'Last reply': d.age_vbat < 0 ? 'never' : d.age_vbat + ' s ago' });
    $('vnaInfo').textContent = d.info || 'no info received';
    this.showBaud(d.baud);
    this.rows('bridgeRows', d.bridge);
  }
  showBar(b) {
    const [bars, color] = b ? b.level() : [0, '#777'];
    $('shell').setAttribute('stroke', b && !bars ? 'red' : '#ccc');
    $('cells').innerHTML = Array.from({ length: bars },
      (_, i) => `<rect x="${4 + i * 6}" y="4" width="4" height="10" fill="${color}"/>`).join('');
    $('batt').textContent = b ? `${b.percent()}%  ${b.volts()}` : 'NanoVNA battery --';
  }
  rows(id, data) {
    $(id).replaceChildren(...Object.entries(data).map(([name, value]) => {
      const tr = document.createElement('tr');
      for (const text of [name, value]) tr.insertCell().textContent = text;
      return tr;
    }));
  }
}

class App {
  constructor() {
    this.charts = [new SwrChart('swr'), new SmithChart('smith')];
    this.seq = 0; this.live = null; this.ref = null; this.marker = null;
    this.terminal = new Terminal();
    this.status = new StatusView();
    this.initControls();
    this.loop();
  }
  initControls() {
    for (const name in BANDS) $('band').add(new Option(name, name));
    $('band').add(new Option('Custom', ''));
    $('band').value = '40m';
    this.fill();
    $('band').onchange = () => this.pickBand();
    for (const id of ['f1', 'f2']) {
      $(id).oninput = () => { $('band').value = ''; };
      $(id).onkeydown = e => { if (e.key === 'Enter') this.apply(); };
    }
    $('go').onclick = () => this.apply();
    $('ref').onclick = () => { this.ref = this.ref ? null : this.live; this.draw(); };
    $('swr').onclick = e => this.setMarker(e);
  }
  fill() { [$('f1').value, $('f2').value] = BANDS[$('band').value]; }
  pickBand() {
    if (!$('band').value) return $('f1').focus();
    this.fill();
    this.apply();
  }
  // Show the range the bridge is really sweeping (e.g. after a page reload).
  syncInputs(s) {
    $('f1').value = s.start / 1e6; $('f2').value = s.stop / 1e6;
    const match = Object.keys(BANDS).find(n => BANDS[n][0] * 1e6 === s.start && BANDS[n][1] * 1e6 === s.stop);
    $('band').value = match || '';
  }
  async apply() {
    const body = new URLSearchParams({ start: Math.round($('f1').value * 1e6),
      stop: Math.round($('f2').value * 1e6), n: 101 });
    this.ref = this.marker = null;
    const res = await fetch('/set', { method: 'POST', body });
    if (!res.ok) alert('Range must be within 0.01 - 1500 MHz, start below stop');
  }
  setMarker(e) {
    if (!this.live) return;
    const box = $('swr').getBoundingClientRect();
    const part = ((e.clientX - box.left) / box.width * 600 - 40) / 550;
    this.marker = this.live.start + part * (this.live.stop - this.live.start);
    this.draw();
  }
  async poll() {
    const res = await fetch('/data', { signal: AbortSignal.timeout(3000) });
    const d = await res.json();
    if (d.seq === this.seq || !d.s11) return;
    const now = Date.now();
    this.period = this.last ? (now - this.last) / 1000 : 0;
    this.seq = d.seq; this.live = new Sweep(d); this.last = now;
    if (!this.synced) { this.syncInputs(this.live); this.synced = true; }
    this.draw();
  }
  async loop() {
    try { await this.poll(); } catch (e) { $('info').textContent = 'bridge unreachable'; this.seq = 0; }
    try { await this.terminal.poll(); } catch (e) { /* retried next round */ }
    await this.status.tick();
    if (this.last && Date.now() - this.last > 10000) $('info').textContent = 'STALE: no new sweeps';
    setTimeout(() => this.loop(), 300);
  }
  draw() {
    if (!this.live) return;
    const s = this.live, best = s.best();
    const m = this.marker === null ? null : s.nearest(this.marker);
    const cross = new Crossings(s);
    $('cross').textContent = cross.report(s).join('\n');
    $('info').textContent = 'Min: ' + s.describe(best) + (m === null ? '' : '\nMkr: ' + s.describe(m)) +
      `\nSweep #${this.seq}  ${this.period.toFixed(1)} s`;
    for (const chart of this.charts) {
      chart.clear();
      if (this.ref) chart.trace(this.ref, '#666');
      chart.trace(s, '#fc0');
      chart.crossings(s, cross);
      chart.dot(chart.point(s, best), '#0f0');
      if (m !== null) chart.dot(chart.point(s, m), '#0cf');
    }
    this.charts[0].text((s.start / 1e6).toFixed(3), 44, 22);
    this.charts[0].text((s.stop / 1e6).toFixed(3), 515, 22);
  }
}
new App();
</script></body></html>)HTML";
