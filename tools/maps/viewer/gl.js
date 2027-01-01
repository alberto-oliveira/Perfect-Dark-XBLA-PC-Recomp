// The drawing: the stage's textured triangles, and plain coloured triangles and lines on top
// (collision, paths, doors, marks). WebGL 2, no libraries.

const VS = `#version 300 es
in vec3 P; in vec2 U; in vec4 C; uniform mat4 M; out vec2 u; out vec4 c;
void main() { u = U; c = C; gl_Position = M * vec4(P, 1.0); }`;

// mode 0: texture x light, as the game; 1: the light alone; 2: the texture alone
const FS = `#version 300 es
precision mediump float; in vec2 u; in vec4 c; out vec4 o;
uniform sampler2D T; uniform int mode; uniform bool useTex, xlu, cut; uniform float dim;
void main() {
  if (!useTex) { o = c; return; }
  vec4 t = texture(T, u);
  if (cut && t.a < 0.5) discard;
  vec3 rgb = mode == 1 ? vec3(0.75) * c.rgb : mode == 2 ? t.rgb : t.rgb * c.rgb;
  o = vec4(rgb * dim, xlu ? t.a : 1.0);
}`;

export const bytes = s => Uint8Array.from(atob(s), ch => ch.charCodeAt(0)).buffer;

export class Renderer {
  constructor(canvas) {
    const g = this.g = canvas.getContext('webgl2', { antialias: true, preserveDrawingBuffer: true });
    if (!g) throw new Error('This browser has no WebGL 2.');
    const p = this.p = g.createProgram();
    for (const [type, src] of [[g.VERTEX_SHADER, VS], [g.FRAGMENT_SHADER, FS]]) {
      const s = g.createShader(type);
      g.shaderSource(s, src); g.compileShader(s);
      if (!g.getShaderParameter(s, g.COMPILE_STATUS)) throw new Error(g.getShaderInfoLog(s));
      g.attachShader(p, s);
    }
    ['P', 'U', 'C'].forEach((n, i) => g.bindAttribLocation(p, i, n));
    g.linkProgram(p); g.useProgram(p);
    this.loc = Object.fromEntries(['M', 'mode', 'useTex', 'xlu', 'cut', 'dim'].map(n => [n, g.getUniformLocation(p, n)]));
    this.textures = new Map();   // "0715|0|2" -> {t, ready}: kept between builds
    this.stage = null;
  }

  // a vertex array from a list of [attribute, typed array, size]
  _vao(parts) {
    const g = this.g, vao = g.createVertexArray(), buffers = [];
    g.bindVertexArray(vao);
    parts.forEach(([slot, data, size]) => {
      const b = g.createBuffer(); buffers.push(b);
      g.bindBuffer(g.ARRAY_BUFFER, b); g.bufferData(g.ARRAY_BUFFER, data, g.STATIC_DRAW);
      const isBytes = data instanceof Uint8Array;
      g.enableVertexAttribArray(slot);
      g.vertexAttribPointer(slot, size, isBytes ? g.UNSIGNED_BYTE : g.FLOAT, isBytes, 0, 0);
    });
    return { vao, buffers, count: parts[0][1].length / 3 };
  }

  _free(m) {
    if (!m) return;
    m.buffers.forEach(b => this.g.deleteBuffer(b)); this.g.deleteVertexArray(m.vao);
  }

  _texture(tex, wrap) {
    const key = [tex, ...wrap].join('|'), g = this.g;
    if (this.textures.has(key)) return this.textures.get(key);
    const entry = { t: g.createTexture(), ready: false };
    this.textures.set(key, entry);
    g.bindTexture(g.TEXTURE_2D, entry.t);
    g.texImage2D(g.TEXTURE_2D, 0, g.RGBA, 1, 1, 0, g.RGBA, g.UNSIGNED_BYTE, new Uint8Array([128, 128, 128, 255]));
    const done = () => { entry.ready = true; this.onTexture?.(); };
    const img = new Image();
    img.onerror = done;
    img.onload = () => {
      g.bindTexture(g.TEXTURE_2D, entry.t);
      g.texImage2D(g.TEXTURE_2D, 0, g.RGBA, g.RGBA, g.UNSIGNED_BYTE, img);
      g.generateMipmap(g.TEXTURE_2D);
      const modes = [g.REPEAT, g.CLAMP_TO_EDGE, g.MIRRORED_REPEAT, g.CLAMP_TO_EDGE];   // the game's: 0 wrap, 1 clamp, 2 mirror
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_WRAP_S, modes[wrap[0]]);
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_WRAP_T, modes[wrap[1]]);
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR);
      const aniso = g.getExtension('EXT_texture_filter_anisotropic');
      if (aniso) g.texParameterf(g.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT, 8);
      done();
    };
    img.src = `/tex/${tex}.png`;
    return entry;
  }

  ready() { return [...this.textures.values()].every(t => t.ready); }

  setStage(P, U, C, groups) {
    this._free(this.stage);
    this.stage = this._vao([[0, P, 3], [1, U, 2], [2, C, 4]]);
    this.groups = groups.map(gr => ({ ...gr, texture: this._texture(gr.tex, gr.wrap) }));
  }

  // Coloured shapes: quads and triangles as [x, y, z, ...] with one rgba (0-255) per vertex.
  mesh(P, C) { return this._vao([[0, new Float32Array(P), 3], [2, new Uint8Array(C), 4]]); }
  free(m) { this._free(m); }

  draw({ M, skyM, W, H, mode, dim, sky, cull, layers }) {
    const g = this.g, L = this.loc;
    g.viewport(0, 0, W, H);
    g.clearColor(0, 0, 0, 1); g.depthMask(true); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT);
    g.enable(g.DEPTH_TEST); g.depthFunc(g.LEQUAL);
    if (sky) {                                       // a dome round the eyes, behind everything
      g.disable(g.CULL_FACE); g.disable(g.BLEND); g.depthMask(false);
      g.uniformMatrix4fv(L.M, false, skyM); g.uniform1i(L.useTex, 0);
      g.bindVertexArray(sky.vao); g.drawArrays(g.TRIANGLES, 0, sky.count);
      g.depthMask(true);
    }
    g.uniformMatrix4fv(L.M, false, M);
    g.blendFunc(g.SRC_ALPHA, g.ONE_MINUS_SRC_ALPHA);
    if (this.stage && mode >= 0) {
      g.bindVertexArray(this.stage.vao);
      g.uniform1i(L.useTex, 1); g.uniform1i(L.mode, mode); g.uniform1f(L.dim, dim);
      cull ? g.enable(g.CULL_FACE) : g.disable(g.CULL_FACE);
      for (const gr of this.groups) {
        g.uniform1i(L.xlu, gr.xlu); g.uniform1i(L.cut, gr.cut);
        // see-through ones lie on the surface behind them: pulled a little to the front, no depth of their own
        if (gr.xlu) { g.enable(g.BLEND); g.depthMask(false); g.enable(g.POLYGON_OFFSET_FILL); g.polygonOffset(-1, -2); }
        else { g.disable(g.BLEND); g.depthMask(true); g.disable(g.POLYGON_OFFSET_FILL); }
        g.bindTexture(g.TEXTURE_2D, gr.texture.t);
        g.drawArrays(g.TRIANGLES, gr.first, gr.count);
      }
    }
    g.disable(g.CULL_FACE); g.uniform1i(L.useTex, 0); g.enable(g.BLEND);
    g.enable(g.POLYGON_OFFSET_FILL); g.polygonOffset(-1, -2);
    for (const { mesh, lines, solid, onTop } of layers) {
      if (!mesh || !mesh.count) continue;
      g.depthMask(!!solid);
      onTop ? g.disable(g.DEPTH_TEST) : g.enable(g.DEPTH_TEST);
      g.bindVertexArray(mesh.vao);
      g.drawArrays(lines ? g.LINES : g.TRIANGLES, 0, mesh.count);
    }
    g.depthMask(true); g.enable(g.DEPTH_TEST); g.disable(g.POLYGON_OFFSET_FILL);
  }
}

// The nearest triangle a ray hits: {t, i} or null. P: xyz per corner, 9 numbers a triangle.
// front: only triangles facing the ray. keep(i): leave some out.
export function rayHit(P, o, d, { far = Infinity, front = false, keep = null } = {}) {
  let best = null, [ox, oy, oz] = o, [dx, dy, dz] = d;
  for (let i = 0, k = 0; k < P.length; i++, k += 9) {
    const ax = P[k], ay = P[k + 1], az = P[k + 2];
    const e1x = P[k + 3] - ax, e1y = P[k + 4] - ay, e1z = P[k + 5] - az;
    const e2x = P[k + 6] - ax, e2y = P[k + 7] - ay, e2z = P[k + 8] - az;
    const px = dy * e2z - dz * e2y, py = dz * e2x - dx * e2z, pz = dx * e2y - dy * e2x;
    const det = e1x * px + e1y * py + e1z * pz;
    if (front ? det < 1e-9 : Math.abs(det) < 1e-9) continue;
    const inv = 1 / det, tx = ox - ax, ty = oy - ay, tz = oz - az;
    const u = (tx * px + ty * py + tz * pz) * inv;
    if (u < -1e-6 || u > 1 + 1e-6) continue;
    const qx = ty * e1z - tz * e1y, qy = tz * e1x - tx * e1z, qz = tx * e1y - ty * e1x;
    const v = (dx * qx + dy * qy + dz * qz) * inv;
    if (v < -1e-6 || u + v > 1 + 1e-6) continue;
    const t = (e2x * qx + e2y * qy + e2z * qz) * inv;
    if (t > 1e-3 && t < far && (!keep || keep(i))) { far = t; best = { t, i }; }
  }
  return best;
}
