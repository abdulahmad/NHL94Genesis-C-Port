// crest-engine.js: the face-off close-up's crest, from a logo picture to the 16 x 16 cell the build lands on the jersey.
// One engine for every place that draws it: the ROM build (tools/fo7.py runs `node crest-engine.js` on a batch), NHL9X Studio
// (lib/crest-engine.js is a copy: its test compares them) and the native port previews.
//
// The decided crest (Abdul 2026-12-12): the logo fit in 10 x 8, turned 40 degrees clockwise, in a 16 x 16 cell. How it is drawn
// in the jersey's colours (Abdul 2026-12-13, the centre ice methods on crests):
//   M6 point sample, small details win from 30 % (the default)   M3 Floyd-Steinberg   M1 snap   M4 ordered 2 x 2
//   M5 majority                                                  M7 2x render then 2 x 2 majority
//   now: coverage blended over the body, nearest colour (what was built before)      full: full colour (native port)
// Rink fallback (Abdul 2026-12-13, "pick the rink palette first, render jointly"): the logo's own colours (3 %+ of it) that
// the jersey can't show (nearest jersey colour dE 25+) may take a rink colour that is the same hue (or both grey) and clearly
// closer (60 % of that or less); the crest is then drawn ONCE with the jersey's and those rink colours together.
//
// render(logo, opts) -> { idx: Int16Array(256) (-1 clear, k < pal.length: jersey colour k, else rink colour
//   rinkUsed[k - pal.length]), rinkUsed: [[r,g,b]...], rgba: Uint8ClampedArray(1024) (the cell drawn on `under`, alpha 0 = clear) }
//   logo = { width, height, data: RGBA bytes }; opts = { method, pal: [[r,g,b]...] the jersey colours a crest may use,
//   under: [r,g,b] the body colour, rink: bool, rinkPal: [[r,g,b]...] (default: the cartridge rink's palette line 0) }
(function (root, factory) {
    if (typeof module === 'object' && module.exports) module.exports = factory();
    else root.CrestEngine = factory();
})(typeof self !== 'undefined' ? self : this, function () {
    'use strict';
    const N = 16, BIG = 16, M = N * BIG;                  // (the cell; 16 x 16 samples a pixel)
    const FIT_W = 10, FIT_H = 8, ANGLE = 40;
    const gen = (w) => [(w & 15) >> 1, (w >> 4 & 15) >> 1, (w >> 8 & 15) >> 1].map((v) => v * 36);
    // the cartridge rink's palette line 0 (Rinktilelist), colour 0 left out (clear)
    const RINK = [0x0EEE, 0x0EEC, 0x0CCC, 0x0000, 0x0AAA, 0x0666, 0x0444, 0x0AAC, 0x088E, 0x064C, 0x0C86, 0x02AC, 0x0EA8, 0x0222, 0x0EC8].map(gen);
    const METHODS = ['M6', 'M3', 'M1', 'M4', 'M5', 'M7', 'now', 'full'];

    function lab(c) {
        const f = (u) => { u /= 255; return u > 0.04045 ? Math.pow((u + 0.055) / 1.055, 2.4) : u / 12.92; };
        const r = f(c[0]), g = f(c[1]), b = f(c[2]);
        const X = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.9505, Y = 0.2126 * r + 0.7152 * g + 0.0722 * b, Z = (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.089;
        const h = (t) => (t > 0.008856 ? Math.cbrt(t) : 7.787 * t + 16 / 116);
        return [116 * h(Y) - 16, 500 * (h(X) - h(Y)), 200 * (h(Y) - h(Z))];
    }
    const d2 = (a, b) => (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2;
    function nearestOf(labs) { return (c) => { const l = lab(c); let k = 0, best = Infinity; for (let i = 0; i < labs.length; i++) { const d = d2(l, labs[i]); if (d < best) { best = d; k = i; } } return k; }; }

    // ---- the turned logo, sampled 16 x 16 a pixel: coverage An and colour Cn per sample (premultiplied all the way) ------
    function crop(logo) {
        const { width: w, height: h, data } = logo; let x0 = w, y0 = h, x1 = -1, y1 = -1;
        for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (data[(y * w + x) * 4 + 3]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        if (x1 < 0) return null;
        const cw = x1 - x0 + 1, ch = y1 - y0 + 1, p = new Float64Array(cw * ch * 4);   // premultiplied
        for (let y = 0; y < ch; y++) for (let x = 0; x < cw; x++) {
            const s = ((y + y0) * w + x + x0) * 4, a = data[s + 3] / 255, o = (y * cw + x) * 4;
            p[o] = data[s] * a; p[o + 1] = data[s + 1] * a; p[o + 2] = data[s + 2] * a; p[o + 3] = a;
        }
        return { w: cw, h: ch, p };
    }
    const lanczos = (x) => { if (x === 0) return 1; if (x <= -3 || x >= 3) return 0; const px = Math.PI * x; return 3 * Math.sin(px) * Math.sin(px / 3) / (px * px); };
    function resample1(src, sw, sh, dw, horiz) {          // one pass of a separable Lanczos 3 resize (premultiplied)
        const ow = horiz ? dw : sw, oh = horiz ? sh : dw, out = new Float64Array(ow * oh * 4), n = horiz ? sw : sh, scale = dw / n;
        const sup = scale < 1 ? 3 / scale : 3, fs = scale < 1 ? scale : 1;
        for (let i = 0; i < dw; i++) {
            const c = (i + 0.5) / scale - 0.5, lo = Math.max(0, Math.ceil(c - sup)), hi = Math.min(n - 1, Math.floor(c + sup));
            const ws = []; let t = 0;
            for (let j = lo; j <= hi; j++) { const v = lanczos((j - c) * fs); ws.push(v); t += v; }
            for (let k = 0; k < ws.length; k++) ws[k] /= t || 1;
            const lines = horiz ? sh : sw;
            for (let l = 0; l < lines; l++) {
                let r = 0, g = 0, b = 0, a = 0;
                for (let j = lo; j <= hi; j++) { const s = (horiz ? l * sw + j : j * sw + l) * 4, v = ws[j - lo]; r += src[s] * v; g += src[s + 1] * v; b += src[s + 2] * v; a += src[s + 3] * v; }
                const o = (horiz ? l * ow + i : i * ow + l) * 4;
                out[o] = r; out[o + 1] = g; out[o + 2] = b; out[o + 3] = a;
            }
        }
        return out;
    }
    function cubic(t) { t = Math.abs(t); return t < 1 ? 1.5 * t ** 3 - 2.5 * t ** 2 + 1 : t < 2 ? -0.5 * t ** 3 + 2.5 * t ** 2 - 4 * t + 2 : 0; }
    function samples(logo) {
        const c = crop(logo); if (!c) return null;
        const s = Math.min(FIT_W / c.w, FIT_H / c.h), W = Math.max(1, Math.round(c.w * s * BIG)), H = Math.max(1, Math.round(c.h * s * BIG));
        const fit = resample1(resample1(c.p, c.w, c.h, W, true), W, c.h, H, false);
        const cv = new Float64Array(M * M * 4), ox = (M - W) >> 1, oy = (M - H) >> 1;
        for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) for (let k = 0; k < 4; k++) cv[((y + oy) * M + x + ox) * 4 + k] = fit[(y * W + x) * 4 + k];
        const th = ANGLE * Math.PI / 180, co = Math.cos(th), si = Math.sin(th), cx = M / 2, cy = M / 2;
        const An = new Float64Array(M * M), Cn = new Float64Array(M * M * 3);
        for (let y = 0; y < M; y++) for (let x = 0; x < M; x++) {
            // (clockwise on screen: the source is the target turned back)
            const dx = x + 0.5 - cx, dy = y + 0.5 - cy, sx = co * dx + si * dy + cx - 0.5, sy = -si * dx + co * dy + cy - 0.5;
            const ix = Math.floor(sx), iy = Math.floor(sy); let r = 0, g = 0, b = 0, a = 0;
            for (let j = -1; j <= 2; j++) {
                const yy = iy + j; if (yy < 0 || yy >= M) continue; const wy = cubic(sy - yy);
                for (let i = -1; i <= 2; i++) {
                    const xx = ix + i; if (xx < 0 || xx >= M) continue; const w = wy * cubic(sx - xx), o = (yy * M + xx) * 4;
                    r += cv[o] * w; g += cv[o + 1] * w; b += cv[o + 2] * w; a += cv[o + 3] * w;
                }
            }
            a = Math.min(1, Math.max(0, a)); An[y * M + x] = a;
            if (a > 1e-6) { Cn[(y * M + x) * 3] = clamp(r / a); Cn[(y * M + x) * 3 + 1] = clamp(g / a); Cn[(y * M + x) * 3 + 2] = clamp(b / a); }
        }
        return { An, Cn };
    }
    const clamp = (v) => (v < 0 ? 0 : v > 255 ? 255 : v);
    function shrink(S, f) {                                // per block of f x f samples: coverage, colour
        const n = M / f, A = new Float64Array(n * n), C = new Float64Array(n * n * 3);
        for (let y = 0; y < M; y++) for (let x = 0; x < M; x++) {
            const q = Math.floor(y / f) * n + Math.floor(x / f), a = S.An[y * M + x]; A[q] += a;
            for (let k = 0; k < 3; k++) C[q * 3 + k] += a * S.Cn[(y * M + x) * 3 + k];
        }
        for (let q = 0; q < n * n; q++) { for (let k = 0; k < 3; k++) C[q * 3 + k] = A[q] > 0 ? C[q * 3 + k] / A[q] : 0; A[q] /= f * f; }
        return { A, C, n };
    }

    // ---- the methods: -> index per pixel into P (-1 = clear) -------------------------------------------------------------
    const BAY = [[0, 2], [3, 1]];
    function method(m, S, P, under) {
        const near = nearestOf(P.map(lab)), { A, C } = shrink(S, BIG), idx = new Int16Array(N * N).fill(-1);
        const T = (q) => [0, 1, 2].map((k) => A[q] * C[q * 3 + k] + (1 - A[q]) * under[k]);
        const K = P.length;
        if (m === 'now') { for (let q = 0; q < N * N; q++) if (A[q] > 24 / 255) idx[q] = near(T(q)); }
        else if (m === 'M1') { for (let q = 0; q < N * N; q++) if (A[q] >= 0.25) idx[q] = near([C[q * 3], C[q * 3 + 1], C[q * 3 + 2]]); }
        else if (m === 'M3') {
            const t = []; for (let q = 0; q < N * N; q++) t.push(T(q));
            for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
                const q = y * N + x; if (!(A[q] > 0.02)) continue;
                const v = t[q].map(clamp), k = near(v), e = v.map((u, i) => u - P[k][i]); idx[q] = k;
                for (const [dx, dy, w] of [[1, 0, 7], [-1, 1, 3], [0, 1, 5], [1, 1, 1]]) {
                    const X = x + dx, Y = y + dy; if (X < 0 || X >= N || Y >= N || !(A[Y * N + X] > 0.02)) continue;
                    for (let i = 0; i < 3; i++) t[Y * N + X][i] += e[i] * w / 16;
                }
            }
        } else if (m === 'M4') {
            for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
                const q = y * N + x; if (!(A[q] > 0.02)) continue; const off = ((BAY[y % 2][x % 2] + 0.5) / 4 - 0.5) * 64;
                idx[q] = near(T(q).map((v) => clamp(v + off)));
            }
        } else if (m === 'M5' || m === 'M6') {
            const cls = new Int16Array(M * M);                // (per sample: nearest jersey colour, clear under 50 %)
            const memo = new Map();
            for (let s = 0; s < M * M; s++) {
                if (S.An[s] < 0.5) { cls[s] = K; continue; }
                const c = [S.Cn[s * 3], S.Cn[s * 3 + 1], S.Cn[s * 3 + 2]], key = (Math.round(c[0]) << 16) | (Math.round(c[1]) << 8) | Math.round(c[2]);
                let v = memo.get(key); if (v === undefined) { v = near(c); memo.set(key, v); } cls[s] = v;
            }
            const area = new Float64Array(K); for (let s = 0; s < M * M; s++) if (cls[s] < K) area[cls[s]]++;
            const order = [...Array(K).keys()].filter((c) => area[c] > 0).sort((a, b) => area[a] - area[b]);   // (rare first)
            for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
                const cnt = new Float64Array(K + 1);
                for (let j = 0; j < BIG; j++) for (let i = 0; i < BIG; i++) cnt[cls[(y * BIG + j) * M + x * BIG + i]]++;
                let win;
                if (m === 'M5') { win = 0; for (let c = 1; c <= K; c++) if (cnt[c] > cnt[win]) win = c; }
                else {
                    win = cls[(y * BIG + BIG / 2) * M + x * BIG + BIG / 2];      // (point sample at the centre ...)
                    for (let r = order.length - 1; r >= 0; r--) if (cnt[order[r]] / (BIG * BIG) >= 0.3) win = order[r];   // (... a detail wins from 30 %)
                }
                idx[y * N + x] = win < K ? win : -1;
            }
        } else if (m === 'M7') {
            const h = BIG / 2, B = shrink(S, h), n2 = B.n, cls = new Int16Array(n2 * n2), Pe = P.concat([under]).map(lab);
            for (let q = 0; q < n2 * n2; q++) cls[q] = B.A[q] >= 0.25 ? near([B.C[q * 3], B.C[q * 3 + 1], B.C[q * 3 + 2]]) : K;
            for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) {
                const cnt = new Int16Array(K + 1); for (let j = 0; j < 2; j++) for (let i = 0; i < 2; i++) cnt[cls[(y * 2 + j) * n2 + x * 2 + i]]++;
                let mx = 0; for (let c = 0; c <= K; c++) mx = Math.max(mx, cnt[c]);
                const top = [...Array(K + 1).keys()].filter((c) => cnt[c] === mx);
                let w = top[0];
                if (top.length > 1) { const l = lab(T(y * N + x)); w = top.reduce((a, b) => (d2(Pe[b], l) < d2(Pe[a], l) ? b : a)); }
                idx[y * N + x] = w < K ? w : -1;
            }
        } else throw new Error('crest-engine: no method ' + m);
        return idx;
    }

    // ---- the logo's own colours (inks) and the rink colours it may take -----------------------------------------------
    function rng(seed) { let s = seed >>> 0; return () => { s = (s + 0x6D2B79F5) >>> 0; let t = s; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }; }
    function inks(S, kmax = 6) {
        const X = []; for (let s = 0; s < M * M; s++) if (S.An[s] >= 0.5) X.push([S.Cn[s * 3], S.Cn[s * 3 + 1], S.Cn[s * 3 + 2]]);
        if (!X.length) return { ink: [], share: [] };
        const XL = X.map(lab), step = Math.max(1, Math.floor(X.length / 3000)), Ls = XL.filter((_, i) => i % step === 0), r = rng(1994);
        let Cc = []; const used = new Set(); while (Cc.length < Math.min(kmax, Ls.length)) { const i = Math.floor(r() * Ls.length); if (!used.has(i)) { used.add(i); Cc.push(Ls[i].slice()); } }
        const assign = (L, C) => L.map((l) => { let k = 0, b = Infinity; C.forEach((c, i) => { const d = d2(l, c); if (d < b) { b = d; k = i; } }); return k; });
        for (let it = 0; it < 20; it++) {
            const a = assign(Ls, Cc);
            Cc = Cc.map((c, k) => { const m = Ls.filter((_, i) => a[i] === k); return m.length ? [0, 1, 2].map((j) => m.reduce((t, v) => t + v[j], 0) / m.length) : c; });
        }
        for (let merged = true; merged && Cc.length > 1;) {
            merged = false; let bi = 0, bj = 1, bd = Infinity;
            for (let i = 0; i < Cc.length; i++) for (let j = 0; j < Cc.length; j++) if (i !== j) { const d = Math.sqrt(d2(Cc[i], Cc[j])); if (d < bd) { bd = d; bi = i; bj = j; } }
            if (bd < 10) { Cc.splice(Math.max(bi, bj), 1); merged = true; }
        }
        let a = assign(XL, Cc); const frac = (k) => a.filter((v) => v === k).length / a.length;
        Cc = Cc.filter((_, k) => frac(k) >= 0.01); a = assign(XL, Cc);
        const between = (k) => {                              // (an anti-aliased edge colour: on the line between two others)
            for (let i = 0; i < Cc.length; i++) for (let j = 0; j < Cc.length; j++) {
                if (i === j || i === k || j === k) continue;
                const ab = [0, 1, 2].map((q) => Cc[j][q] - Cc[i][q]), ak = [0, 1, 2].map((q) => Cc[k][q] - Cc[i][q]);
                const t = Math.min(1, Math.max(0, (ak[0] * ab[0] + ak[1] * ab[1] + ak[2] * ab[2]) / Math.max(1e-9, ab[0] ** 2 + ab[1] ** 2 + ab[2] ** 2)));
                if (t > 0.15 && t < 0.85 && Math.sqrt(d2([0, 1, 2].map((q) => Cc[i][q] + t * ab[q]), Cc[k])) < 9) return true;
            }
            return false;
        };
        const keep = Cc.map((_, k) => !between(k) || a.filter((v) => v === k).length / a.length > 0.15);
        Cc = Cc.filter((_, k) => keep[k]); a = assign(XL, Cc);
        const ink = Cc.map((_, k) => { const m = X.filter((_, i) => a[i] === k); return [0, 1, 2].map((j) => m.reduce((t, v) => t + v[j], 0) / (m.length || 1)); });
        return { ink, share: Cc.map((_, k) => a.filter((v) => v === k).length / a.length) };
    }
    const same = (p, q) => p[0] === q[0] && p[1] === q[1] && p[2] === q[2];
    function rinkSet(S, pal, rinkPal) {
        const { ink, share } = inks(S); const rks = rinkPal.filter((c) => !pal.some((p) => same(p, c)));
        if (!ink.length || !rks.length) return [];
        const pl = pal.map(lab), rl = rks.map(lab), out = [];
        ink.forEach((c, i) => {
            if (share[i] < 0.03) return;
            const l = lab(c), dj = Math.sqrt(Math.min(...pl.map((p) => d2(p, l))));
            let k = 0; rl.forEach((q, j) => { if (d2(q, l) < d2(rl[k], l)) k = j; });
            const dr = Math.sqrt(d2(rl[k], l)), q = rl[k], ci = Math.hypot(l[1], l[2]), cq = Math.hypot(q[1], q[2]);
            const hg = Math.abs((((Math.atan2(l[2], l[1]) - Math.atan2(q[2], q[1])) * 180 / Math.PI + 180) % 360 + 360) % 360 - 180);
            const sameHue = (ci < 12 && cq < 12) || (ci >= 12 && cq >= 12 && hg < 30);      // (never grey for a blue)
            if (dj > 25 && dr < 0.6 * dj && sameHue && !out.some((o) => same(o, rks[k]))) out.push(rks[k]);
        });
        return out;
    }

    // ---- the whole crest ------------------------------------------------------------------------------------------------
    function render(logo, opts) {
        const m = opts.method || 'M6', pal = opts.pal || [], under = opts.under || [255, 255, 255];
        const S = opts.samples || samples(logo), out = { idx: new Int16Array(N * N).fill(-1), rinkUsed: [], rgba: new Uint8ClampedArray(N * N * 4) };
        if (!S) return out;
        if (m === 'full') {
            const { A, C } = shrink(S, BIG);
            for (let q = 0; q < N * N; q++) {
                if (!(A[q] > 0.02)) continue;
                for (let k = 0; k < 3; k++) out.rgba[q * 4 + k] = Math.round(A[q] * C[q * 3 + k] + (1 - A[q]) * under[k]);
                out.rgba[q * 4 + 3] = 255;
            }
            return out;
        }
        const rk = opts.rink ? rinkSet(S, pal, opts.rinkPal || RINK) : [], P = pal.concat(rk), idx = method(m, S, P, under);
        const used = new Map();                              // (rink colours the drawn crest really uses, in first-use order)
        for (let q = 0; q < N * N; q++) {
            let k = idx[q]; if (k < 0) continue;
            if (k >= pal.length) { const c = P[k]; if (!used.has(k)) used.set(k, out.rinkUsed.push(c) - 1); k = pal.length + used.get(k); }
            out.idx[q] = k; const c = P[idx[q]];
            out.rgba[q * 4] = c[0]; out.rgba[q * 4 + 1] = c[1]; out.rgba[q * 4 + 2] = c[2]; out.rgba[q * 4 + 3] = 255;
        }
        return out;
    }
    return { render, samples, inks, rinkSet, lab, METHODS, RINK, N, FIT_W, FIT_H, ANGLE };
});

// CLI (the ROM build): one JSON request a line on stdin -> one JSON answer a line on stdout
//   {"id":..., "logo":{"width","height","rgba": base64}, "method", "pal", "under", "rink"}  ->  {"id", "idx":[256], "rink":[[r,g,b]...], "rgba": base64}
if (typeof require !== 'undefined' && typeof module !== 'undefined' && require.main === module) {
    const E = module.exports, lines = require('fs').readFileSync(0, 'utf8').split('\n').filter((l) => l.trim());
    const cache = new Map();
    for (const l of lines) {
        const q = JSON.parse(l), key = q.logo.rgba;
        let S = cache.get(key);
        if (S === undefined) { S = E.samples({ width: q.logo.width, height: q.logo.height, data: Buffer.from(q.logo.rgba, 'base64') }); cache.set(key, S); }
        const r = E.render(null, { method: q.method, pal: q.pal, under: q.under, rink: !!q.rink, samples: S });
        process.stdout.write(JSON.stringify({ id: q.id, idx: Array.from(r.idx), rink: r.rinkUsed, rgba: Buffer.from(r.rgba).toString('base64') }) + '\n');
    }
}
