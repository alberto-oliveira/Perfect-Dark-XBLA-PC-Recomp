// The notes: pins on a surface, drawings over the view, and the conversation on each.
import { cameraNow, goTo, pick, refreshLabels, setFrozen, snapshot, wake } from '/viewer.js';

const $ = id => document.getElementById(id);
const INKS = ['#ff4d3d', '#ffd23d', '#4db8ff', '#ffffff'];
const WHO = { user: 'You', claude: 'Claude' };
const STATUS = { open: 'waiting for Claude', answered: 'answered', ok: 'OK' };
const post = (url, data) => fetch(url, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(data) });
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids); return e; };

export class Notes {
  constructor() {
    this.list = []; this.pending = null; this.strokes = []; this.colour = INKS[0];
    this.shown = null;                             // the note whose drawing is over the view
    this.open = null;                              // the note whose reply box is open
    const ink = this.ink = $('ink');
    $('draw').onclick = () => this.startDrawing();
    $('undo').onclick = () => { this.strokes.pop(); this.paint(); };
    $('penCancel').onclick = $('editorCancel').onclick = () => this.stop();
    $('penSave').onclick = () => this.write('drawing');
    $('showDone').onchange = () => { this.render(); refreshLabels(); };
    $('editor').onsubmit = e => { e.preventDefault(); this.save(); };
    $('editorText').onkeydown = e => { if (e.key === 'Enter' && e.ctrlKey) this.save(); if (e.key === 'Escape') this.stop(); };
    INKS.forEach(c => $('colours').append(el('button', { title: 'pen colour', onclick: () => { this.colour = c; this.inks(); } })));
    [...$('colours').children].forEach((b, i) => { b.style.background = INKS[i]; });
    this.inks();
    ink.onpointerdown = e => { ink.setPointerCapture(e.pointerId); this.strokes.push({ colour: this.colour, points: [this.point(e)] }); };
    ink.onpointermove = e => { if (e.buttons && this.strokes.length) { this.strokes.at(-1).points.push(this.point(e)); this.paint(); } };
  }
  inks() { [...$('colours').children].forEach((b, i) => b.classList.toggle('on', INKS[i] === this.colour)); }

  // Strokes are kept in view heights from the middle, so they fit any window size.
  point(e) { return [(e.clientX - innerWidth / 2) / innerHeight, (e.clientY - innerHeight / 2) / innerHeight].map(v => Math.round(v * 1e4) / 1e4); }
  paint(strokes = this.strokes) {
    const r = Math.min(2, devicePixelRatio || 1), c = this.ink, x = c.getContext('2d');
    c.width = innerWidth * r; c.height = innerHeight * r;
    x.scale(r, r); x.translate(innerWidth / 2, innerHeight / 2); x.scale(innerHeight, innerHeight);
    x.lineWidth = 4 / innerHeight; x.lineCap = x.lineJoin = 'round'; x.shadowColor = '#000'; x.shadowBlur = 3;
    for (const s of strokes) {
      x.strokeStyle = s.colour; x.beginPath();
      s.points.forEach((p, i) => i ? x.lineTo(...p) : x.moveTo(...p));
      if (s.points.length === 1) x.lineTo(s.points[0][0] + 1e-4, s.points[0][1]);
      x.stroke();
    }
  }

  // ---- making a note ----
  startPin(hit) {
    this.stop(); setFrozen(true); this.pending = { kind: 'pin', ...hit };
    this.openEditor(`Pin in ${hit.room}, texture ${hit.tex}`);
    refreshLabels();
  }
  startDrawing() {
    this.stop(); setFrozen(true); this.strokes = []; this.drawing = true;
    document.body.classList.add('drawing'); $('pen').hidden = false;
  }
  write() {                                        // after the drawing: what it is about
    if (!this.strokes.length) return this.stop();
    const all = this.strokes.flatMap(s => s.points), mid = i => all.reduce((a, p) => a + p[i], 0) / all.length;
    // where it is: what lies under its middle, or else under the line nearest to the middle
    const m = [mid(0), mid(1)], far = p => Math.hypot(p[0] - m[0], p[1] - m[1]);
    const tries = [m, ...all.sort((a, b) => far(a) - far(b)).filter((_, i) => i % 5 === 0)];
    let hit = null;
    for (const p of tries) if ((hit = pick(innerWidth / 2 + p[0] * innerHeight, innerHeight / 2 + p[1] * innerHeight))) break;
    hit ||= {};
    this.pending = { kind: 'drawing', strokes: this.strokes, ...hit };
    $('pen').hidden = true;
    this.openEditor(hit.room ? `Drawing in ${hit.room}, texture ${hit.tex}` : 'Drawing');
  }
  openEditor(about) { $('editorAbout').textContent = about; $('editorText').value = ''; $('editor').hidden = false; $('editorText').focus(); }
  stop() {
    this.pending = null; this.strokes = []; this.drawing = false; this.shown = null;
    $('pen').hidden = $('editor').hidden = true; document.body.classList.remove('drawing');
    this.paint(); setFrozen(false); refreshLabels();
  }
  async save() {
    const n = this.pending, text = $('editorText').value.trim();
    if (!n || (!text && n.kind === 'pin')) return;
    await post('/notes', { ...n, text, camera: cameraNow(), picture: snapshot(n.kind === 'drawing' ? this.ink : null) });
    this.stop(); await this.load();
  }

  // ---- the list ----
  async load() { this.list = await (await fetch('/notes')).json(); this.render(); refreshLabels(); }
  visible() { return this.list.filter(n => n.status !== 'ok' || $('showDone').checked); }
  async change(n, data) { await post(`/notes/${n.id}`, data); await this.load(); }
  go(n) {
    this.stop(); if (n.camera) goTo(n.camera);
    if (n.strokes) { this.shown = { n, at: JSON.stringify(cameraNow()) }; this.paint(n.strokes); }
    this.open = n.id; this.render();
  }
  frame() {                                        // a shown drawing goes away when you move
    if (this.shown && this.shown.at !== JSON.stringify(cameraNow())) { this.shown = null; this.paint([]); }
  }
  render() {
    const typed = $('notes').querySelector('textarea')?.value || '';      // keep a half-written reply
    const list = this.visible();
    $('hint').textContent = list.length ? '' : 'Click the view to look around, then click again to pin a note on what the ring is over. Or press Draw.';
    $('notes').replaceChildren(...list.map(n => {
      const li = el('li', { className: n.status });
      li.append(el('div', { className: 'head', onclick: () => this.go(n), title: 'Go there' },
        el('b', { textContent: `#${n.id}` }), el('span', { textContent: STATUS[n.status] }),
        el('span', { className: 'where', textContent: [n.room, n.tex && `texture ${n.tex}`].filter(Boolean).join(', ') })));
      for (const m of n.thread) if (m.text) li.append(el('p', { className: 'msg ' + m.who, textContent: `${WHO[m.who]}: ${m.text}` }));
      if (this.open === n.id) {
        const reply = el('textarea', { rows: 2, placeholder: 'Reply…', value: typed });
        li.append(reply, el('div', { className: 'row' },
          el('button', { textContent: 'Reply', onclick: () => { const t = reply.value.trim(); if (t) { reply.value = ''; this.change(n, { text: t }); } } }),
          n.status === 'ok' ? el('button', { textContent: 'Reopen', onclick: () => this.change(n, { status: 'open' }) })
                            : el('button', { textContent: 'Mark OK', onclick: () => { this.open = null; this.change(n, { status: 'ok' }); } }),
          el('button', { textContent: 'Delete', onclick: () => { if (confirm(`Delete note #${n.id}?`)) this.change(n, { delete: true }); } })));
      }
      return li;
    }));
  }
  labels(add) {
    for (const n of this.visible()) if (n.at) add(n.at, `#${n.id}`, 'note ' + n.status, () => this.go(n));
    for (const n of window.viewer?.stage()?.mapnotes || []) add(n.at, n.text, 'note');
    if (this.pending?.at) add(this.pending.at, 'new', 'note');
  }
}
