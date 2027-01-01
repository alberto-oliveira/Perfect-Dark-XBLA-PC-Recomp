// The page: camera, modes, the jump list, and the refresh when the map is built again.
// gl.js draws, notes.js does the notes.
import { Renderer, rayHit, bytes } from '/gl.js';
import { Notes } from '/notes.js';

const $ = id => document.getElementById(id);
const canvas = $('view'), gl = new Renderer(canvas);
const EYE = 160;                                   // a standing player's eyes over the floor
const MODES = [['Look', 'as in the game'], ['Light', 'the baked light alone'], ['Textures', 'without the light'],
               ['Collision', 'what stops people and shots'], ['Paths', 'the simulants’ routes'], ['Problems', 'what the checks found']];
const TILE_COLOURS = [[70, 150, 90], [120, 130, 150], [210, 60, 50], [230, 190, 60], [90, 150, 230]];   // stage.py pack_tiles
const OBJECT_COLOURS = { door: [150, 110, 70, 255], glass: [120, 190, 230, 90], lift: [240, 200, 70, 130], laser: [255, 60, 60, 150] };

// pos = the eyes. yaw 0 looks along +z, 90 degrees along +x; the game's x axis runs to the LEFT of north.
const cam = { pos: [0, 200, 0], yaw: 0, pitch: 0 };
const startAt = location.hash.slice(1).split(',').map(Number);   // where the page was before a reload
let S = null;                                      // the stage as sent by the server, unpacked
let mode = 0, walking = false, fall = 0, rev = -1, layers = {}, keys = {}, frozen = false;

// ---- the camera's axes, and points to and from the screen -----------------------------

function axes() {
  const sy = Math.sin(cam.yaw), cy = Math.cos(cam.yaw), sp = Math.sin(cam.pitch), cp = Math.cos(cam.pitch);
  return { F: [sy * cp, sp, cy * cp], R: [-cy, 0, sy], U: [-sy * sp, cp, -cy * sp] };
}
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const FY = 1 / Math.tan(Math.PI / 6);              // 60 degrees from top to bottom, as the game

function matrix(W, H, pos = cam.pos) {
  const { F, R, U } = axes(), fx = FY * H / W, n = 4, z = 60000, A = (z + n) / (z - n), B = -2 * z * n / (z - n), m = [];
  for (let i = 0; i < 3; i++) m.push(R[i] * fx, U[i] * FY, F[i] * A, F[i]);
  m.push(-dot(R, pos) * fx, -dot(U, pos) * FY, -dot(F, pos) * A + B, -dot(F, pos));
  return m;
}
// a screen point -> the direction it looks in
export function screenRay(x, y) {
  const { F, R, U } = axes(), a = (x - innerWidth / 2) / (innerHeight / 2) / FY, b = -(y - innerHeight / 2) / (innerHeight / 2) / FY;
  const d = F.map((f, i) => f + R[i] * a + U[i] * b), l = Math.hypot(...d);
  return d.map(v => v / l);
}
// a point in the map -> the screen, or null behind the camera
export function toScreen(p) {
  const { F, R, U } = axes(), v = p.map((c, i) => c - cam.pos[i]), depth = dot(v, F);
  if (depth < 5) return null;
  return [innerWidth / 2 + dot(v, R) / depth * FY * innerHeight / 2, innerHeight / 2 - dot(v, U) / depth * FY * innerHeight / 2, depth];
}
// What is at this screen point: the spot, its room and texture.
export function pick(x, y) {
  const d = screenRay(x, y), h = S && rayHit(S.P, cam.pos, d, { front: true });
  const o = S && rayHit(S.solidObjects, cam.pos, d, { far: h ? h.t : Infinity });
  if (o) {                                         // a glass floor, a lift... in front of it
    const at = cam.pos.map((c, i) => c + d[i] * o.t);
    return { at, normal: d.map(c => -c), room: roomAt(at), tex: 'of a glass or lift' };
  }
  if (!h) return null;
  const k = h.i * 9, P = S.P, e1 = [0, 1, 2].map(i => P[k + 3 + i] - P[k + i]), e2 = [0, 1, 2].map(i => P[k + 6 + i] - P[k + i]);
  const n = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]], l = Math.hypot(...n);
  const group = S.draw.groups.find(g => h.i * 3 >= g.first && h.i * 3 < g.first + g.count);
  return { at: cam.pos.map((c, i) => c + d[i] * h.t), normal: n.map(c => c / l), room: S.roomName(S.draw.room[h.i]), tex: group.tex };
}
export function hidden(p) {                        // is something drawn between the eyes and p?
  const v = p.map((c, i) => c - cam.pos[i]), l = Math.hypot(...v);
  return !!rayHit(S.P, cam.pos, v.map(c => c / l), { far: l - 8 });
}
export const cameraNow = () => [...cam.pos, cam.yaw, cam.pitch].map(v => Math.round(v * 1000) / 1000);
export function goTo([x, y, z, yaw, pitch]) { cam.pos = [x, y, z]; cam.yaw = yaw; cam.pitch = pitch; fall = 0; wake(); }
// Writing a note or drawing: the camera stands still and the mouse is free. Afterwards the mouse
// looks around again, if it did before.
let lookAfter = false;
const looking = () => !!document.pointerLockElement;
const startLooking = () => canvas.requestPointerLock()?.catch?.(() => {});   // refused just after Esc: click again
export function setFrozen(on) {
  frozen = on; keys = {};
  if (on) { lookAfter = looking(); document.exitPointerLock(); }
  else if (lookAfter) { lookAfter = false; startLooking(); }
}
export function snapshot(ink) {                    // the view (and the drawing on it) as a PNG
  render();
  const c = document.createElement('canvas'), k = Math.min(1, 1280 / canvas.width);
  c.width = canvas.width * k; c.height = canvas.height * k;
  const x = c.getContext('2d'); x.drawImage(canvas, 0, 0, c.width, c.height);
  if (ink) x.drawImage(ink, 0, 0, c.width, c.height);
  return c.toDataURL('image/png');
}

// ---- walking ------------------------------------------------------------------------
// As a person would: floors hold you up (also glass ones and lifts), walls stop you, and
// stepping off an edge drops you.

const stepUp = 45;
function floorUnder(x, feet, z) {
  const o = [x, feet + stepUp, z], h = rayHit(S.T, o, [0, -1, 0], { keep: i => [0, 2].includes(S.tiles.kind[i]) });
  const g = rayHit(S.solidObjects, o, [0, -1, 0]), t = Math.min(h ? h.t : Infinity, g ? g.t : Infinity);
  return t === Infinity ? null : { y: o[1] - t, deadly: !!h && h.t <= (g ? g.t : Infinity) && S.tiles.kind[h.i] === 2 };
}
function blocked(x, feet, z, dx, dz) {
  const l = Math.hypot(dx, dz); if (!l) return false;
  return [stepUp + 5, 110].some(up => rayHit(S.T, [x, feet + up, z], [dx / l, 0, dz / l],
    { far: l + 30, keep: i => [1, 3, 4].includes(S.tiles.kind[i]) }));
}
function walk(dx, dz, dt) {
  let [x, y, z] = cam.pos, feet = y - EYE;
  if (!blocked(x, feet, z, dx, 0)) x += dx;        // each direction on its own: you slide along walls
  if (!blocked(x, feet, z, 0, dz)) z += dz;
  const f = floorUnder(x, feet, z);
  if (!f) { if (floorUnder(cam.pos[0], feet, cam.pos[2])) return; fall = 0; }   // the edge of the map: stay
  else if (feet > f.y + 2) { fall += 1600 * dt; feet = Math.max(f.y, feet - fall * dt); }
  else { feet = feet + (f.y - feet) * Math.min(1, dt * 15); fall = 0; }
  deadly = !!f && f.deadly && feet < f.y + 2;
  cam.pos = [x, feet + EYE, z];
}
let deadly = false;

// ---- input --------------------------------------------------------------------------

const typing = () => /^(INPUT|TEXTAREA)$/.test(document.activeElement?.tagName) && document.activeElement.type !== 'checkbox';
addEventListener('keydown', e => {
  if (typing() || e.ctrlKey || e.altKey) return;
  if (e.code.startsWith('Arrow') || e.code === 'Space') e.preventDefault();
  if (frozen) return;
  keys[e.code] = true;
  if (e.repeat) return;
  const n = e.code.match(/^Digit([1-6])$/);
  if (n) setMode(n[1] - 1);
  if (e.code === 'KeyF') setWalking(!walking);
  if (e.code === 'KeyP') notes.startDrawing();
  if (e.code === 'KeyH') document.body.classList.toggle('clean');
  wake();
});
addEventListener('keyup', e => { keys[e.code] = false; });
addEventListener('blur', () => { keys = {}; });
document.addEventListener('pointerlockchange', () => { document.body.classList.toggle('locked', looking()); wake(); });

// The mouse works as in the game: a click on the view takes it, moving it looks around (up is up),
// Esc gives it back. While looking, a click pins a note on what the ring in the middle is over.
canvas.addEventListener('mousemove', e => {
  if (frozen || !looking()) return;
  cam.yaw -= e.movementX * 0.0025;
  cam.pitch = Math.max(-1.55, Math.min(1.55, cam.pitch - e.movementY * 0.0025)); wake();
});
canvas.addEventListener('click', () => {
  document.activeElement?.blur();                  // the keys go to the view, not to the search box
  if (frozen) return;
  if (!looking()) return startLooking();
  const hit = pick(innerWidth / 2, innerHeight / 2);
  if (hit) notes.startPin(hit);
});
addEventListener('resize', () => wake());

// ---- what is drawn over the stage ------------------------------------------------------

function buildLayers() {
  Object.values(layers).forEach(m => gl.free(m));
  const make = () => ({ P: [], C: [] }), q = (b, pts, c) => { for (const i of [0, 1, 2, 0, 2, 3]) { b.P.push(...pts[i]); b.C.push(...c); } };
  const line = (b, a, z, c) => { b.P.push(...a, ...z); b.C.push(...c, ...c); };
  const solid = make(), clear = make(), edges = make(), tiles = make(), tileEdges = make(), paths = make(), marks = make();
  for (const o of S.objects) for (const quad of o.quads) {
    q(o.solid ? solid : clear, quad, o.solid ? [...OBJECT_COLOURS[o.kind].slice(0, 3), 255] : OBJECT_COLOURS[o.kind]);
    quad.forEach((p, i) => line(edges, p, quad[(i + 1) % 4], [255, 255, 255, 110]));
  }
  S.tiles.kind.forEach((kind, i) => {
    const t = S.T.subarray(i * 9, i * 9 + 9), a = [...t.subarray(0, 3)], b = [...t.subarray(3, 6)], c = [...t.subarray(6, 9)];
    const e1 = b.map((v, k) => v - a[k]), e2 = c.map((v, k) => v - a[k]);
    const nx = e1[1] * e2[2] - e1[2] * e2[1], ny = e1[2] * e2[0] - e1[0] * e2[2], nz = e1[0] * e2[1] - e1[1] * e2[0], l = Math.hypot(nx, ny, nz) || 1;
    const shade = 0.6 + 0.3 * Math.abs(ny / l) + 0.15 * Math.abs(nx / l);     // so that corners show
    for (const p of [a, b, c]) { tiles.P.push(...p); tiles.C.push(...TILE_COLOURS[kind].map(v => Math.min(255, v * shade)), kind === 4 ? 45 : 255); }
    for (const [p, r] of [[a, b], [b, c], [c, a]]) line(tileEdges, p, r, [0, 0, 0, 90]);
  });
  // the sky: rings of colour from straight up over the horizon to straight down
  const hex = c => [1, 3, 5].map(i => parseInt(c.slice(i, i + 2), 16)), [top, rim, low] = S.sky.map(hex), sky = make();
  const mix = e => (e > 0 ? rim.map((c, i) => c + (top[i] - c) * Math.min(1, e / 50)) : rim.map((c, i) => c + (low[i] - c) * Math.min(1, -e / 25))).concat(255);
  const on = (e, a) => [Math.cos(e) * Math.sin(a), Math.sin(e), Math.cos(e) * Math.cos(a)].map(c => c * 1000), rad = Math.PI / 180;
  const rings = [-90, -25, 0, 15, 50, 90];
  for (let r = 0; r + 1 < rings.length; r++) for (let a = 0; a < 360; a += 15) {
    const c = [[rings[r], a], [rings[r], a + 15], [rings[r + 1], a + 15], [rings[r + 1], a]];
    for (const i of [0, 1, 2, 0, 2, 3]) { sky.P.push(...on(c[i][0] * rad, c[i][1] * rad)); sky.C.push(...mix(c[i][0])); }
  }
  const up = p => [p[0], p[1] - 40, p[2]];         // waypoints hang 63 over the floor
  S.paths.links.forEach(([i, j, oneWay]) => line(paths, up(S.paths.points[i]), up(S.paths.points[j]), oneWay ? [255, 140, 40, 255] : [80, 230, 130, 255]));
  for (const s of S.spawns) {
    const [x, y, z] = s.at, a = s.facing * Math.PI / 180, tip = [x + 90 * Math.sin(a), y + 20, z + 90 * Math.cos(a)], c = [90, 230, 130, 255];
    line(marks, [x, y + 20, z], tip, c); line(marks, [x, y, z], [x, y + EYE, z], c);
    for (const w of [2.6, -2.6]) line(marks, tip, [tip[0] + 35 * Math.sin(a + w), tip[1], tip[2] + 35 * Math.cos(a + w)], c);
  }
  for (const w of S.weapons) line(marks, w.at, [w.at[0], w.at[1] + 60, w.at[2]], [255, 215, 90, 255]);
  for (const m of S.moves) {                       // a jump's arc, a teleporter's straight line
    let last = m.at; const n = m.apex ? 16 : 1, top = Math.max(m.at[1], m.to[1]) + (m.apex || 0), h0 = top - m.at[1], h1 = top - m.to[1];
    for (let i = 1; i <= n; i++) {
      const s = i / n, split = Math.sqrt(h0) / ((Math.sqrt(h0) + Math.sqrt(h1)) || 1), k = s < split ? (split - s) / split : (s - split) / (1 - split);
      const y = m.apex ? top - (s < split ? h0 : h1) * k * k : m.to[1];
      const p = [m.at[0] + (m.to[0] - m.at[0]) * s, y, m.at[2] + (m.to[2] - m.at[2]) * s];
      line(marks, last, p, m.apex ? [90, 200, 255, 255] : [220, 120, 255, 255]); last = p;
    }
  }
  layers = Object.fromEntries(Object.entries({ sky, solid, clear, edges, tiles, tileEdges, paths, marks }).map(([k, b]) => [k, gl.mesh(b.P, b.C)]));
}

function render() {
  const r = Math.min(2, devicePixelRatio || 1), W = canvas.width = Math.round(innerWidth * r), H = canvas.height = Math.round(innerHeight * r);
  const L = layers, list = [];
  if (S) {
    if (mode === 3) list.push({ mesh: L.tiles, solid: true }, { mesh: L.tileEdges, lines: true });
    if ($('showObjects').checked && mode !== 1) list.push({ mesh: L.solid, solid: true }, { mesh: L.edges, lines: true }, { mesh: L.clear });
    if (mode === 4) list.push({ mesh: L.paths, lines: true });
    if ($('showMarks').checked) list.push({ mesh: L.marks, lines: true });
  }
  gl.draw({ M: matrix(W, H), skyM: matrix(W, H, [0, 0, 0]), W, H, sky: L.sky, cull: mode !== 5, mode: mode === 3 ? -1 : mode < 3 ? mode : 0, dim: mode === 4 ? 0.45 : mode === 5 ? 0.6 : 1, layers: list });
}

// ---- labels (HTML over the picture) -----------------------------------------------------

let labels = [];                                   // [{el, at}]
export function refreshLabels() {
  const box = $('labels'); box.replaceChildren(); labels = [];
  const add = (at, text, cls, click) => {
    const el = Object.assign(document.createElement('div'), { className: 'label ' + cls, textContent: text });
    if (click) el.onclick = click;
    box.append(el); labels.push({ el, at });
  };
  if (!S) return;
  if ($('showMarks').checked) {
    S.spawns.forEach((s, i) => add([s.at[0], s.at[1] + EYE + 20, s.at[2]], `spawn ${i + 1}`, 'spawn'));
    S.weapons.forEach((w, i) => add([w.at[0], w.at[1] + 80, w.at[2]], `weapon ${i + 1}`, 'weapon'));
  }
  if (mode === 5) S.problems.forEach((p, i) => p.at && add(p.at, `${i + 1}`, 'problem'));
  notes.labels(add);
  wake();
}
let slow = 0;
function placeLabels() {
  const check = ++slow % 12 === 1;                 // what is behind a wall: looked up now and then
  for (const l of labels) {
    const p = toScreen(l.at);
    l.el.style.display = p ? '' : 'none';
    if (!p) continue;
    l.el.style.left = p[0] + 'px'; l.el.style.top = p[1] + 'px';
    if (check) l.el.classList.toggle('behind', hidden(l.at));
  }
}

// ---- the frame loop: only runs while something moves ---------------------------------------

let last = 0, awake = 0, running = false;
export function wake() { awake = performance.now() + 400; if (!running) { running = true; last = performance.now(); requestAnimationFrame(frame); } }
function frame(now) {
  const dt = Math.max(0, Math.min(0.05, (now - last) / 1000)); last = now;
  const k = c => keys[c] ? 1 : 0, { F, R } = axes();
  const ahead = k('KeyW') + k('ArrowUp') - k('KeyS') - k('ArrowDown'), side = k('KeyD') - k('KeyA'), up = k('KeyE') + k('Space') - k('KeyQ');
  const spin = k('ArrowLeft') - k('ArrowRight'), fast = k('ShiftLeft') + k('ShiftRight') ? 1 : 0;
  if (ahead || side || up || spin) awake = now + 400;
  cam.yaw += spin * 1.8 * dt;
  if (walking && S) {
    const v = (fast ? 1000 : 500) * dt, a = [Math.sin(cam.yaw), Math.cos(cam.yaw)];
    walk((a[0] * ahead + R[0] * side) * v, (a[1] * ahead + R[2] * side) * v, dt);
    if (fall) awake = now + 400;
  } else {
    const v = (fast ? 1800 : 600) * dt;
    cam.pos = cam.pos.map((c, i) => c + (F[i] * ahead + R[i] * side + (i === 1 ? up : 0)) * v);
  }
  render(); placeLabels(); notes.frame(); hud();
  if (now < awake) requestAnimationFrame(frame);
  else { running = false; slow = 0; placeLabels(); if (S) history.replaceState(null, '', '#' + [...cameraNow(), mode, walking ? 1 : 0].join(',')); }
}

function roomAt(p) {
  const inside = S.rooms.filter(r => p.every((c, i) => c >= r.lo[i] && c <= r.hi[i]));
  const size = r => (r.hi[0] - r.lo[0]) * (r.hi[1] - r.lo[1]) * (r.hi[2] - r.lo[2]);
  return inside.sort((a, b) => size(a) - size(b))[0]?.name || 'outside every room';
}
function hud() {
  if (!S) return;
  const [x, y, z] = cam.pos.map(Math.round), deg = Math.round(((cam.yaw * 180 / Math.PI) % 360 + 360) % 360);
  $('hud').innerHTML = `<b></b><span>x ${x}  y ${y - EYE} (feet)  z ${z}  facing ${deg}°</span>` +
    `<span>${looking() ? 'click: note, Esc: free the mouse' : '<b>click the view to look around</b>'}, ${walking ? 'WASD walk' : 'WASD fly, Q/E down/up'}, Shift fast, P: draw, F: walk/fly, 1-6: modes, H: hide panels</span>`;
  $('hud').firstChild.textContent = roomAt(cam.pos) + (walking && deadly ? ' (deadly floor)' : '');
}

// ---- the panels --------------------------------------------------------------------------

MODES.forEach(([name, tip], i) => {
  const b = Object.assign(document.createElement('button'), { textContent: name, title: `${tip} (${i + 1})`, onclick: () => setMode(i) });
  $('modes').append(b);
});
export function setMode(i) { mode = i; [...$('modes').children].forEach((b, k) => b.classList.toggle('on', k === i)); listPlaces(); refreshLabels(); wake(); }
function setWalking(on) { walking = on; fall = 0; $('walk').classList.toggle('on', on); $('walk').textContent = on ? 'Walking' : 'Flying'; wake(); }
$('walk').onclick = () => setWalking(!walking);
$('showObjects').onchange = () => wake();
$('showMarks').onchange = () => refreshLabels();
$('filter').oninput = () => listPlaces();

// Look at a point from a few metres away: from a waypoint near it with a free view, if there is one.
function lookAt(at, face) {
  const eyes = S.paths.points.map(p => [p[0], p[1] - 63 + EYE, p[2]]), far = p => Math.hypot(...p.map((c, i) => c - at[i]));
  const out = face ? at.map((c, i) => c + face[i] * 250) : null;
  const from = [...(out ? [out] : []), ...eyes.filter(p => far(p) > 150 && far(p) < 900).sort((a, b) => Math.abs(far(a) - 350) - Math.abs(far(b) - 350)).slice(0, 40)]
    .find(p => { const v = at.map((c, i) => c - p[i]), l = Math.hypot(...v); const h = rayHit(S.P, p, v.map(c => c / l), { far: l - 15 }); return !h; }) || [at[0] + 250, at[1] + 200, at[2] + 250];
  const v = at.map((c, i) => c - from[i]);
  goTo([...from, Math.atan2(v[0], v[2]), Math.atan2(v[1], Math.hypot(v[0], v[2]))]);
}
function enterRoom(r) {                            // stand on a waypoint near its middle, facing its longer side
  const mid = r.lo.map((c, i) => (c + r.hi[i]) / 2);
  const inside = S.paths.points.filter(p => p.every((c, i) => c >= r.lo[i] && c <= r.hi[i]));
  const p = inside.sort((a, b) => Math.hypot(a[0] - mid[0], a[2] - mid[2]) - Math.hypot(b[0] - mid[0], b[2] - mid[2]))[0];
  const at = p ? [p[0], p[1] - 63 + EYE, p[2]] : [mid[0], Math.min(r.lo[1] + EYE, mid[1]), mid[2]];
  goTo([...at, r.hi[0] - r.lo[0] > r.hi[2] - r.lo[2] ? Math.PI / 2 : 0, 0]);
}
function listPlaces() {
  if (!S) return;
  const want = $('filter').value.toLowerCase(), ul = $('places'), items = [];
  if (mode === 5) S.problems.forEach((p, i) => items.push([`${i + 1}. ${p.text}`, p.room || '', () => p.at && lookAt(p.at, p.normal), 'problem']));
  else {
    S.rooms.forEach(r => items.push([r.name, `y ${Math.round(r.lo[1])}`, () => enterRoom(r)]));
    S.spawns.forEach((s, i) => items.push([`spawn ${i + 1}`, 'spawn', () => goTo([s.at[0], s.at[1] + EYE, s.at[2], s.facing * Math.PI / 180, 0])]));
    S.weapons.forEach((w, i) => items.push([`weapon ${i + 1}`, `slot ${i % 6 + 1}`, () => lookAt([w.at[0], w.at[1] + 40, w.at[2]])]));
    S.moves.forEach((m, i) => items.push([`${m.kind} ${i + 1}`, '', () => lookAt(m.at)]));
  }
  ul.replaceChildren(...items.filter(([n, s]) => (n + ' ' + s).toLowerCase().includes(want)).map(([name, side, go, cls]) => {
    const li = Object.assign(document.createElement('li'), { onclick: go, className: cls || '', textContent: name });
    li.append(Object.assign(document.createElement('span'), { textContent: side }));
    return li;
  }));
}

// ---- loading, and loading again when the map changes -----------------------------------------

async function loadStage() {
  const d = await (await fetch('/stage')).json();
  $('error').hidden = !d.error;
  if (d.error) { $('error').textContent = 'The map could not be built:\n\n' + d.error; $('status').textContent = 'build failed: showing the last good one'; return; }
  const first = !S;
  d.P = new Float32Array(bytes(d.draw.P)); d.T = new Float32Array(bytes(d.tiles.P));
  // what a walker can stand on besides the floors: glass floors, a lift at its first stop
  d.solidObjects = new Float32Array(d.objects.flatMap(o => o.quads).filter(q => q.every(p => Math.abs(p[1] - q[0][1]) < 1))
    .flatMap(q => [0, 1, 2, 0, 2, 3].flatMap(i => q[i])));
  const names = new Map(d.rooms.map(r => [r.n, r.name]));
  d.roomName = n => names.get(n) || `room ${n}`;
  S = d;
  gl.setStage(d.P, new Float32Array(bytes(d.draw.U)), new Uint8Array(bytes(d.draw.C)), d.draw.groups);
  buildLayers();
  document.title = $('name').textContent = d.name;
  if (!d.quick) $('status').title = d.report.join('\n');
  $('status').textContent = `${d.draw.room.length.toLocaleString()} triangles, ${d.warnings.length} warnings, ${d.problems.length} problems` +
    (d.quick ? ' (quick look: shadows and paths follow)' : '');
  if (first) {
    const h = startAt;
    if (h.length === 7 && h.every(Number.isFinite)) { goTo(h); setWalking(!!h[6]); setMode(h[5]); }
    else { d.spawns.length ? goTo([d.spawns[0].at[0], d.spawns[0].at[1] + EYE, d.spawns[0].at[2], d.spawns[0].facing * Math.PI / 180, 0]) : enterRoom(d.rooms[0]); setMode(0); }
  }
  listPlaces(); refreshLabels(); wake();
}
let noteStamp = null, lastStatus = '';
async function poll() {
  try {
    const s = await (await fetch('/state')).json();
    if (s.rev !== rev) { if (s.rev > 0) await loadStage(); rev = s.rev; lastStatus = $('status').textContent; }
    if (s.building) $('status').textContent = S ? 'the map changed: building…' : 'building the map…';
    else if (lastStatus) $('status').textContent = lastStatus;
    if (s.notes !== noteStamp) { noteStamp = s.notes; await notes.load(); }
  } catch { $('status').textContent = 'the viewer’s window in the terminal is closed: run view.py again'; }
  setTimeout(poll, 1000);
}
const notes = new Notes();
gl.onTexture = () => wake();
setWalking(false);
poll();

// For the browser's console, and Claude's own tests of the page.
window.viewer = { cam, goTo, setMode, setWalking, pick, notes, wake, toScreen, walkTo: (x, z) => walk(x, z, 0.016), stage: () => S,
                  ready: () => !!S && gl.ready(), snapshot };
