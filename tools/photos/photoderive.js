#!/usr/bin/env node
// photoderive.js: a player's photos from one full-colour picture. The ONE way a roster set's three photos are made, used
// by the set tools and (a copy, checked by its test) by the Studio league editor, so the game reads what they write.
//
// A set's art/photos/ holds, for a photo NAME (pictures.csv's picture):
//   full/NAME.png    the full-colour master: square, FULL x FULL (96: twice the card), RGB, head and shoulders framed like the
//                    cartridge's cards, on the 1990s studio backdrop (backdrop()). The Full colour player photos setting shows it.
//   full48/NAME.png  48 x 48: the full-colour master at the game's size (down, below), every colour kept: what the Full colour
//                    setting shows, ready made.
//   colour/NAME.png  48 x 48: the grey photo's 8 Genesis greys with the full photo's colour on them (as the cartridge's 144
//                    colour faces). The Genesis colours setting shows it; the cartridge colour-card mod reduces it to 15.
//   cart/NAME.png    48 x 48, at most 15 colours on the 9-bit Genesis grid (one palette line, as a real cartridge shows):
//                    3 for the backdrop, 12 for the player, ordered dither. The Cartridge colours setting shows it.
//   NAME.png         48 x 48, the game's 8 greys: indexed, palette indexes 5 to 12 (the photos' palette, below).
//
// The steps (everything is integer or plain double maths, so another copy gives the same bytes):
//   import  any picture (RGBA) -> full: a square crop (given, or the middle of the picture, top-aligned when taller
//           than wide), area-averaged to FULL x FULL, transparent parts over the studio backdrop (seed: the player's id
//           picks its clouds and tint; slate mostly, now and then charcoal).
//   down    full -> 48 x 48: each output pixel the area average of the source pixels it covers (exact coverage weights).
//   grey    luma Y = .299 R + .587 G + .114 B; stretched so the 1st percentile is black and the 99.5th white (linear
//           interpolation between sorted values, numpy's default); + a 4 x 4 Bayer offset (x 0.9); rounded to 8 levels.
//   colour  each pixel's grey level G (0, 2/14 ... 14/14) with its Cb = .564 (B - Y) and Cr = .713 (R - Y) put back on:
//           R = G + 1.403 Cr, B = G + 1.773 Cb, G' = (G - .299 R - .114 B) / .587.
//   cart    backdrop pixels = full pixels within 12 (summed |R|+|G|+|B|) of backdrop(n, seed), seed = the id in P<id>;
//           a 48 x 48 pixel is backdrop when over half of it is. Backdrop 8% or more of the photo: k-means 3 colours on
//           the backdrop, then 15 minus those on the player; else 15 on the whole photo. k-means: start colours = the
//           pixels at (i + .5) / k along the order by 3R + 6G + B, 30 rounds, distance weights .30 .59 .11, then each
//           colour rounded to the grid (round(v / 255 * 7) * 255 / 7) and repeats dropped. Each pixel + the Bayer
//           offset (b / 16 - .47) * 255 / 7 on all three channels takes the nearest colour of its own part.
//
// Command line:
//   photoderive.js import PICTURE.png PHOTOS_DIR NAME [x,y,size] [--seed N] [--full-only]
//                                       PICTURE -> full/NAME.png (and full48/, colour/, cart/, NAME.png unless --full-only)
//   photoderive.js derive PHOTOS_DIR [NAME ...]   full/NAME.png -> full48/, colour/, cart/NAME.png, NAME.png (every full without names)
'use strict';
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

const FULL = 96, CARD = 48;
// the photos' palette (index: RGB): 5 white ... 12 black, as the cartridge's grey photos come out; the rest unused
const PAL = [[144, 255, 255], [144, 255, 255], [144, 255, 255], [144, 255, 255], [144, 255, 255], [255, 255, 255], [0, 0, 0],
    [206, 206, 206], [172, 172, 172], [144, 144, 144], [116, 116, 116], [87, 87, 87], [52, 52, 52], [0, 0, 0], [0, 0, 0], [0, 0, 0]];
const IDX = [6, 12, 11, 10, 9, 8, 7, 5];                     // grey level 0 (black) .. 7 (white): its palette index
const BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];

// ---- PNG ----
function crcTable() { const t = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; t.push(c >>> 0); } return t; }
const CRC = crcTable();
function crc32(b) { let c = 0xFFFFFFFF; for (const v of b) c = CRC[(c ^ v) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; }

// a non-interlaced 8 bit PNG (grey, RGB, palette, grey+alpha, RGBA) -> {w, h, rgba: Uint8Array}
function readPng(buf) {
    if (buf.readUInt32BE(0) !== 0x89504E47) throw new Error('not a PNG');
    let p = 8, w, h, bd, ct, il, plte = null, trns = null;
    const idat = [];
    while (p < buf.length) {
        const len = buf.readUInt32BE(p), type = buf.toString('latin1', p + 4, p + 8), d = buf.subarray(p + 8, p + 8 + len);
        if (type === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); bd = d[8]; ct = d[9]; il = d[12]; }
        else if (type === 'PLTE') plte = d;
        else if (type === 'tRNS') trns = d;
        else if (type === 'IDAT') idat.push(d);
        p += 12 + len;
    }
    if (bd !== 8 || il) throw new Error('only 8 bit, non-interlaced PNGs');
    const bpp = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[ct];
    if (!bpp) throw new Error('unknown PNG colour type ' + ct);
    const raw = zlib.inflateSync(Buffer.concat(idat)), stride = w * bpp, out = Buffer.alloc(h * stride);
    for (let y = 0; y < h; y++) {
        const f = raw[y * (stride + 1)], src = raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1));
        for (let x = 0; x < stride; x++) {
            const a = x >= bpp ? out[y * stride + x - bpp] : 0, up = y ? out[(y - 1) * stride + x] : 0, c = x >= bpp && y ? out[(y - 1) * stride + x - bpp] : 0;
            let v = src[x];
            if (f === 1) v += a; else if (f === 2) v += up; else if (f === 3) v += (a + up) >> 1;
            else if (f === 4) { const pp = a + up - c, pa = Math.abs(pp - a), pb = Math.abs(pp - up), pc = Math.abs(pp - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? up : c; }
            out[y * stride + x] = v & 255;
        }
    }
    const rgba = new Uint8Array(w * h * 4);
    for (let i = 0; i < w * h; i++) {
        let r, g, b, al = 255;
        if (ct === 0) r = g = b = out[i];
        else if (ct === 4) { r = g = b = out[2 * i]; al = out[2 * i + 1]; }
        else if (ct === 2) { r = out[3 * i]; g = out[3 * i + 1]; b = out[3 * i + 2]; }
        else if (ct === 6) { r = out[4 * i]; g = out[4 * i + 1]; b = out[4 * i + 2]; al = out[4 * i + 3]; }
        else { const k = out[i]; r = plte[3 * k]; g = plte[3 * k + 1]; b = plte[3 * k + 2]; if (trns && k < trns.length) al = trns[k]; }
        rgba.set([r, g, b, al], 4 * i);
    }
    return { w, h, rgba };
}

function chunk(type, data) {
    const b = Buffer.alloc(12 + data.length);
    b.writeUInt32BE(data.length, 0); b.write(type, 4, 'latin1'); data.copy(b, 8);
    b.writeUInt32BE(crc32(b.subarray(4, 8 + data.length)), 8 + data.length);
    return b;
}
// RGB (3 bytes a pixel) or, with pal, indexed (1 byte a pixel) -> PNG bytes
function writePng(w, h, px, pal) {
    const bpp = pal ? 1 : 3, raw = Buffer.alloc(h * (w * bpp + 1));
    for (let y = 0; y < h; y++) Buffer.from(px.subarray(y * w * bpp, (y + 1) * w * bpp)).copy(raw, y * (w * bpp + 1) + 1);
    const ihdr = Buffer.alloc(13);
    ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = pal ? 3 : 2;
    const parts = [Buffer.from([0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A]), chunk('IHDR', ihdr)];
    if (pal) parts.push(chunk('PLTE', Buffer.from(pal.flat())));
    parts.push(chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0)));
    return Buffer.concat(parts);
}

// ---- the steps ----
// the cards' dark warm background, S x S RGB (0-1 doubles): a soft halo behind the head
function background(S) {
    const out = new Float64Array(S * S * 3);
    for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
        const xx = (x + 0.5) / S * 48, yy = (y + 0.5) / S * 48;
        const Y = 0.17 + 0.09 * Math.exp(-(((xx - 24) / 22) ** 2 + ((yy - 18) / 20) ** 2));
        const R = Y + 1.403 * 0.022, B = Y + 1.773 * -0.016, G = (Y - 0.299 * R - 0.114 * B) / 0.587;
        out.set([R, G, B], 3 * (y * S + x));
    }
    return out;
}

// area average: src (sw x sh, ch channels, doubles) region (x0, y0, size) -> n x n
function area(src, sw, sh, ch, x0, y0, size, n) {
    const out = new Float64Array(n * n * ch), step = size / n;
    for (let oy = 0; oy < n; oy++) for (let ox = 0; ox < n; ox++) {
        const ax = x0 + ox * step, bx = ax + step, ay = y0 + oy * step, by = ay + step, acc = new Float64Array(ch);
        let wsum = 0;
        for (let y = Math.floor(ay); y < Math.ceil(by); y++) {
            const wy = Math.min(by, y + 1) - Math.max(ay, y);
            if (wy <= 0) continue;
            const cy = Math.min(sh - 1, Math.max(0, y));
            for (let x = Math.floor(ax); x < Math.ceil(bx); x++) {
                const wx = Math.min(bx, x + 1) - Math.max(ax, x);
                if (wx <= 0) continue;
                const cx = Math.min(sw - 1, Math.max(0, x)), wgt = wx * wy, i = (cy * sw + cx) * ch;
                for (let c = 0; c < ch; c++) acc[c] += src[i + c] * wgt;
                wsum += wgt;
            }
        }
        for (let c = 0; c < ch; c++) out[(oy * n + ox) * ch + c] = acc[c] / wsum;
    }
    return out;
}

// the studio backdrop of the 1990s portraits (a mottled painted canvas: lighter up and to the left, darker to the right),
// S x S RGB (0-1 doubles), the same at any S. seed (an integer: the player's id) picks its clouds and its tint, between
// slate (cool grey-green) and charcoal (warm purple-grey). Value noise from an integer hash, so every copy makes the same.
function hash(x, y, s) {
    let h = (Math.imul(x | 0, 374761393) + Math.imul(y | 0, 668265263) + Math.imul(s | 0, 2246822519)) | 0;
    h = Math.imul(h ^ (h >>> 13), 1274126177);
    return ((h ^ (h >>> 16)) >>> 0) / 4294967296;
}
function noise(x, y, s) {
    const ix = Math.floor(x), iy = Math.floor(y), fx = x - ix, fy = y - iy, sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const a = hash(ix, iy, s), b = hash(ix + 1, iy, s), c = hash(ix, iy + 1, s), d = hash(ix + 1, iy + 1, s);
    return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
}
function fbm(x, y, s, oct) {
    let v = 0, amp = 1, tot = 0;
    for (let o = 0; o < oct; o++) { v += amp * (noise(x, y, s + o * 101) - 0.5); tot += amp; x *= 2.03; y *= 2.03; amp *= 0.55; }
    return v / tot * 2;                                     // (about -1 .. 1)
}
function backdrop(S, seed) {
    seed = seed | 0;
    const t = hash(seed, 7, 99) ** 1.6, ox = hash(seed, 1, 5) * 50, oy = hash(seed, 2, 5) * 50;
    const tint = [0.94 + 0.12 * t, 1.04 - 0.10 * t, 1.03 + 0.04 * t];   // (slate mostly, now and then charcoal)
    const out = new Float64Array(S * S * 3);
    for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
        const u = (x + 0.5) / S, v = (y + 0.5) / S;
        const clouds = fbm(u * 2.4 + ox, v * 2.4 + oy, seed, 5);
        const crumple = 0.5 - Math.abs(fbm(u * 5 + oy, v * 5 + ox, seed + 17, 4));   // (the canvas's folds: light ridges)
        const streak = fbm((u + v) * 7 + ox, (u - v) * 2.5 + oy, seed + 31, 3);   // (the brush's diagonal strokes)
        const light = 0.70 + 0.50 * Math.exp(-(((u - 0.28) / 0.50) ** 2 + ((v - 0.20) / 0.45) ** 2)) - 0.30 * u;
        const L = (70 * light + 22 * clouds + 16 * crumple + 6 * streak) / 255;
        for (let c = 0; c < 3; c++) out[3 * (y * S + x) + c] = Math.max(0, Math.min(1, L * tint[c]));
    }
    return out;
}

const to8 = (v) => Math.max(0, Math.min(255, Math.round(v * 255)));

// any picture {w, h, rgba} -> the full-colour master, FULL x FULL RGB bytes. crop: [x, y, size] in the picture's pixels
function importPicture(pic, crop, seed) {
    const { w, h, rgba } = pic;
    let [x0, y0, size] = crop || (w >= h ? [(w - h) / 2, 0, h] : [0, 0, w]);
    const pm = new Float64Array(w * h * 4);                  // premultiplied, so edges don't pick up hidden colour
    for (let i = 0; i < w * h; i++) {
        const a = rgba[4 * i + 3] / 255;
        pm[4 * i] = rgba[4 * i] / 255 * a; pm[4 * i + 1] = rgba[4 * i + 1] / 255 * a; pm[4 * i + 2] = rgba[4 * i + 2] / 255 * a; pm[4 * i + 3] = a;
    }
    const s = area(pm, w, h, 4, x0, y0, size, FULL), bg = backdrop(FULL, seed), out = new Uint8Array(FULL * FULL * 3);
    for (let i = 0; i < FULL * FULL; i++)
        for (let c = 0; c < 3; c++) out[3 * i + c] = to8(s[4 * i + c] + bg[3 * i + c] * (1 - s[4 * i + 3]));
    return out;
}

// a square RGB picture (bytes, n x n) -> 48 x 48 RGB doubles 0-255
function down(rgb, n) {
    const d = Float64Array.from(rgb);
    return n === CARD ? d : area(d, n, n, 3, 0, 0, n, CARD);
}

function percentile(sorted, q) {
    const pos = q / 100 * (sorted.length - 1), lo = Math.floor(pos), hi = Math.min(sorted.length - 1, lo + 1);
    return sorted[lo] + (sorted[hi] - sorted[lo]) * (pos - lo);
}

// 48 x 48 RGB doubles -> the grey photo's palette indexes (Uint8Array, 5..12)
// 48 x 48 RGB doubles -> each pixel's grey level 0 (black) .. 7 (white): the luma stretched and dithered
function levels(c) {
    const N = CARD * CARD, Y = new Float64Array(N);
    for (let i = 0; i < N; i++) Y[i] = (0.299 * c[3 * i] + 0.587 * c[3 * i + 1] + 0.114 * c[3 * i + 2]) / 255;
    const s = Float64Array.from(Y).sort(), lo = percentile(s, 1), hi = percentile(s, 99.5), q = new Uint8Array(N);
    for (let y = 0; y < CARD; y++) for (let x = 0; x < CARD; x++) {
        const i = y * CARD + x, n = Math.max(0, Math.min(1, (Y[i] - lo) / (hi - lo + 1e-6)));
        q[i] = Math.max(0, Math.min(7, Math.round(n * 7 + (BAYER[y % 4][x % 4] / 16 - 0.47) * 0.9)));
    }
    return { q, Y };
}

// 48 x 48 RGB doubles -> the grey photo's palette indexes (Uint8Array, 5..12)
function grey(c) { return levels(c).q.map((q) => IDX[q]); }

// 48 x 48 RGB doubles -> the Genesis colour photo (Uint8Array 48*48*3): the grey photo's own 8 Genesis greys (its light,
// pixel for pixel) with the full photo's colour put on them (its Cb and Cr), the way the cartridge's 144 faces were
// coloured (Abdul 2026-11-25: "go back to genesis greys"; 2026-12-07: not the 15-colour reduction)
function colour(c) {
    const { q, Y } = levels(c), N = CARD * CARD, rgb = new Uint8Array(N * 3);
    for (let i = 0; i < N; i++) {
        const G = (2 * q[i]) / 14, cb = (c[3 * i + 2] / 255 - Y[i]) * 0.564, cr = (c[3 * i] / 255 - Y[i]) * 0.713;
        const R = G + 1.403 * cr, B = G + 1.773 * cb, Gg = (G - 0.299 * R - 0.114 * B) / 0.587;
        [R, Gg, B].forEach((v, ch) => { rgb[3 * i + ch] = Math.floor(Math.max(0, Math.min(1, v)) * 255 + 0.5); });
    }
    return rgb;
}


// ---- the cartridge photo: what one Genesis palette line can really show (15 colours + transparent) ----
// Abdul 2026-12-07 picked this one: 12 colours for the player and 3 for the studio backdrop (so the backdrop stays flat and
// the face gets the colours), ordered dither, each on the 9-bit Genesis grid. The backdrop is found by comparing the full
// photo with the backdrop it was made on (backdrop(n, seed), seed = the player id); an action shot that hides it gets all 15.
const W8 = [0.30, 0.59, 0.11];
const grid = (v) => Math.round(Math.max(0, Math.min(255, v)) / 255 * 7) * 255 / 7;
function dist(a, i, c) { let d = 0; for (let ch = 0; ch < 3; ch++) d += (a[3 * i + ch] - c[ch]) ** 2 * W8[ch]; return d; }
function kmeans(px, idx, k) {                              // px: RGB doubles; idx: the pixels to use -> up to k grid colours
    const order = idx.slice().sort((a, b) => (3 * px[3 * a] + 6 * px[3 * a + 1] + px[3 * a + 2]) - (3 * px[3 * b] + 6 * px[3 * b + 1] + px[3 * b + 2]) || a - b);
    const cs = []; for (let i = 0; i < k; i++) { const j = order[Math.floor((i + 0.5) * order.length / k)]; cs.push([px[3 * j], px[3 * j + 1], px[3 * j + 2]]); }
    for (let r = 0; r < 30; r++) {
        const sum = cs.map(() => [0, 0, 0, 0]);
        for (const i of idx) {
            let b = 0, bd = Infinity;
            for (let c = 0; c < k; c++) { const d = dist(px, i, cs[c]); if (d < bd) { bd = d; b = c; } }
            sum[b][0] += px[3 * i]; sum[b][1] += px[3 * i + 1]; sum[b][2] += px[3 * i + 2]; sum[b][3]++;
        }
        for (let c = 0; c < k; c++) if (sum[c][3]) cs[c] = [sum[c][0] / sum[c][3], sum[c][1] / sum[c][3], sum[c][2] / sum[c][3]];
    }
    const seen = new Set(), out = [];
    for (const c of cs.map((c) => c.map(grid))) { const key = c.join(); if (!seen.has(key)) { seen.add(key); out.push(c); } }
    return out;
}
// the full master (n x n RGB bytes) and its backdrop seed -> 48 x 48 RGB bytes, at most 15 colours
function cart(full, n, seed) {
    n = n || FULL;
    const c = down(full, n), N = CARD * CARD, bd = backdrop(n, seed), m = new Float64Array(n * n);
    for (let i = 0; i < n * n; i++) {
        let d = 0; for (let ch = 0; ch < 3; ch++) d += Math.abs(full[3 * i + ch] - bd[3 * i + ch] * 255);
        m[i] = d < 12 ? 1 : 0;
    }
    const share = n === CARD ? m : area(m, n, n, 1, 0, 0, n, CARD), bg = [], pl = [];
    for (let i = 0; i < N; i++) (share[i] > 0.5 ? bg : pl).push(i);
    const parts = bg.length >= N * 0.08 ? [bg, pl] : [[], bg.concat(pl)];
    const rgb = new Uint8Array(N * 3);
    let left = 15;
    parts.forEach((idx, p) => {
        if (!idx.length) return;
        const cs = kmeans(c, idx, p === 0 ? 3 : left); if (p === 0) left -= cs.length;
        for (const i of idx) {
            const o = (BAYER[Math.floor(i / CARD) % 4][i % 4] / 16 - 0.47) * 255 / 7, q = [c[3 * i] + o, c[3 * i + 1] + o, c[3 * i + 2] + o];
            let b = 0, bdist = Infinity;
            for (let k = 0; k < cs.length; k++) { const d = dist(q, 0, cs[k]); if (d < bdist) { bdist = d; b = k; } }
            for (let ch = 0; ch < 3; ch++) rgb[3 * i + ch] = Math.round(cs[b][ch]);
        }
    });
    return rgb;
}

// the full master (FULL x FULL or any n x n RGB bytes) and its backdrop seed -> { full48, colour, grey, cart: PNG bytes }
function derive(full, n, seed) {
    const c = down(full, n || FULL);
    return { full48: writePng(CARD, CARD, Uint8Array.from(c, (v) => Math.max(0, Math.min(255, Math.round(v))))), colour: writePng(CARD, CARD, colour(c)),
        grey: writePng(CARD, CARD, grey(c), PAL), cart: writePng(CARD, CARD, cart(full, n || FULL, seed | 0)) };
}

// a full/NAME.png's bytes -> its RGB bytes and size (any square picture; alpha over the background)
function readFull(buf) {
    const p = readPng(buf);
    if (p.w !== p.h || p.w < CARD) throw new Error(`a full-colour photo is square and at least ${CARD} x ${CARD} (this one is ${p.w} x ${p.h})`);
    const bg = background(p.w), rgb = new Uint8Array(p.w * p.w * 3);
    for (let i = 0; i < p.w * p.w; i++) {
        const a = p.rgba[4 * i + 3] / 255;
        for (let ch = 0; ch < 3; ch++) rgb[3 * i + ch] = to8(p.rgba[4 * i + ch] / 255 * a + bg[3 * i + ch] * (1 - a));
    }
    return { rgb, n: p.w };
}

// a photo's backdrop seed: the given one, else the player id in its name (P1234 -> 1234), else 0
const seedOf = (name, seed) => (seed !== null && seed !== undefined ? Number(seed) : /^P\d+$/.test(name) ? Number(name.slice(1)) : 0);

function writeAll(dir, name, full, n, seed) {
    for (const d of ['full48', 'colour', 'cart']) fs.mkdirSync(path.join(dir, d), { recursive: true });
    const d = derive(full, n, seedOf(name, seed));
    fs.writeFileSync(path.join(dir, 'full48', name + '.png'), d.full48);
    fs.writeFileSync(path.join(dir, 'colour', name + '.png'), d.colour);
    fs.writeFileSync(path.join(dir, 'cart', name + '.png'), d.cart);
    fs.writeFileSync(path.join(dir, name + '.png'), d.grey);
}

module.exports = { FULL, CARD, PAL, readPng, writePng, background, backdrop, importPicture, down, levels, grey, colour, cart, derive, readFull, seedOf };

if (require.main === module) {
    const [cmd, ...a] = process.argv.slice(2);
    const flag = (f) => { const i = a.indexOf(f); if (i < 0) return null; const v = a[i + 1]; a.splice(i, f === '--seed' ? 2 : 1); return v === undefined ? '' : v; };
    const seed = flag('--seed'), fullOnly = flag('--full-only') !== null;
    if (cmd === 'import' && a.length >= 3) {
        const [pic, dir, name, crop] = a;
        const full = importPicture(readPng(fs.readFileSync(pic)), crop && crop.split(',').map(Number), seed === null ? 0 : Number(seed));
        fs.mkdirSync(path.join(dir, 'full'), { recursive: true });
        fs.writeFileSync(path.join(dir, 'full', name + '.png'), writePng(FULL, FULL, full));
        if (!fullOnly) writeAll(dir, name, full, FULL, seed);
    } else if (cmd === 'derive' && a.length >= 1) {
        const [dir, ...names] = a;
        const list = names.length ? names : fs.readdirSync(path.join(dir, 'full')).filter((f) => /\.png$/i.test(f)).map((f) => f.slice(0, -4)).sort();
        let n = 0;
        for (const name of list) {
            const f = readFull(fs.readFileSync(path.join(dir, 'full', name + '.png')));
            writeAll(dir, name, f.rgb, f.n, seed);
            if (++n % 100 === 0) console.log(`${n} / ${list.length}`);
        }
        console.log(`${n} photos made from full/`);
    } else {
        console.error('photoderive.js import PICTURE.png PHOTOS_DIR NAME [x,y,size] [--seed N] [--full-only] | derive PHOTOS_DIR [NAME ...]');
        process.exit(2);
    }
}
