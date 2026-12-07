#!/usr/bin/env node
// photoderive.js: a player's photos from one full-colour picture. The ONE way a roster set's three photos are made, used
// by the set tools and (a copy, checked by its test) by the Studio league editor, so the game reads what they write.
//
// A set's art/photos/ holds, for a photo NAME (pictures.csv's picture):
//   full/NAME.png    the full-colour master: square, FULL x FULL (96: twice the card), RGB, head and shoulders framed like the
//                    cartridge's cards, on the cards' dark background. The Full colour player photos setting shows it.
//   colour/NAME.png  48 x 48, at most 15 colours, each on the Genesis grid (3 bits a component: 0, 36, 73 ... 255).
//                    The Genesis colour setting shows it; the cartridge colour-card mod builds its palette line from it
//                    (its k-means gives back these same 15 colours).
//   NAME.png         48 x 48, the game's 8 greys: indexed, palette indexes 5 to 12 (the photos' palette, below).
//
// The steps (everything is integer or plain double maths, so another copy gives the same bytes):
//   import  any picture (RGBA) -> full: a square crop (given, or the middle of the picture, top-aligned when taller
//           than wide), area-averaged to FULL x FULL, transparent parts over the card background (background()).
//   down    full -> 48 x 48: each output pixel the area average of the source pixels it covers (exact coverage weights).
//   grey    luma Y = .299 R + .587 G + .114 B; stretched so the 1st percentile is black and the 99.5th white (linear
//           interpolation between sorted values, numpy's default); + a 4 x 4 Bayer offset (x 0.9); rounded to 8 levels.
//   colour  15 colours by k-means: seeded by the pixels sorted by brightness (R*3 + G*6 + B, stable), the (k + 0.5) / 15
//           quantiles, 30 rounds, distance .30 dR^2 + .59 dG^2 + .11 dB^2; each snapped to the grid; each pixel, plus the
//           4 x 4 Bayer offset (x one grid step, the same on R, G and B), the nearest of them (first on ties).
//
// Command line:
//   photoderive.js import PICTURE.png PHOTOS_DIR NAME [x,y,size]   PICTURE -> full/NAME.png, colour/NAME.png, NAME.png
//   photoderive.js derive PHOTOS_DIR [NAME ...]                     full/NAME.png -> colour/NAME.png, NAME.png (all fulls without names)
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
const DITHER = 255 / 7;                                     // the colour photo's dither: one Genesis step, as the grey one's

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

const to8 = (v) => Math.max(0, Math.min(255, Math.round(v * 255)));

// any picture {w, h, rgba} -> the full-colour master, FULL x FULL RGB bytes. crop: [x, y, size] in the picture's pixels
function importPicture(pic, crop) {
    const { w, h, rgba } = pic;
    let [x0, y0, size] = crop || (w >= h ? [(w - h) / 2, 0, h] : [0, 0, w]);
    const pm = new Float64Array(w * h * 4);                  // premultiplied, so edges don't pick up hidden colour
    for (let i = 0; i < w * h; i++) {
        const a = rgba[4 * i + 3] / 255;
        pm[4 * i] = rgba[4 * i] / 255 * a; pm[4 * i + 1] = rgba[4 * i + 1] / 255 * a; pm[4 * i + 2] = rgba[4 * i + 2] / 255 * a; pm[4 * i + 3] = a;
    }
    const s = area(pm, w, h, 4, x0, y0, size, FULL), bg = background(FULL), out = new Uint8Array(FULL * FULL * 3);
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
function grey(c) {
    const N = CARD * CARD, Y = new Float64Array(N);
    for (let i = 0; i < N; i++) Y[i] = (0.299 * c[3 * i] + 0.587 * c[3 * i + 1] + 0.114 * c[3 * i + 2]) / 255;
    const s = Float64Array.from(Y).sort(), lo = percentile(s, 1), hi = percentile(s, 99.5), out = new Uint8Array(N);
    for (let y = 0; y < CARD; y++) for (let x = 0; x < CARD; x++) {
        const i = y * CARD + x, n = Math.max(0, Math.min(1, (Y[i] - lo) / (hi - lo + 1e-6)));
        const q = Math.max(0, Math.min(7, Math.round(n * 7 + (BAYER[y % 4][x % 4] / 16 - 0.47) * 0.9)));
        out[i] = IDX[q];
    }
    return out;
}

const level = (v) => Math.max(0, Math.min(7, Math.round(v / 255 * 7)));
const d2 = (a, b) => (a[0] - b[0]) ** 2 * 0.30 + (a[1] - b[1]) ** 2 * 0.59 + (a[2] - b[2]) ** 2 * 0.11;
// 48 x 48 RGB doubles -> the Genesis colour photo: { rgb: Uint8Array 48*48*3, colours: [[r, g, b] 0-255 ...] (<= 15) }
function colour(c) {
    const N = CARD * CARD, px = [];
    for (let i = 0; i < N; i++) px.push([c[3 * i], c[3 * i + 1], c[3 * i + 2]]);   // (as the full one is: no stretch, it ran faces hot)
    const order = px.map((p, i) => i).sort((a, b) => ((px[a][0] * 3 + px[a][1] * 6 + px[a][2]) - (px[b][0] * 3 + px[b][1] * 6 + px[b][2])) || a - b);
    let cs = [];
    for (let k = 0; k < 15; k++) cs.push(px[order[Math.floor((k + 0.5) * N / 15)]].slice());
    for (let it = 0; it < 30; it++) {
        const sum = cs.map(() => [0, 0, 0, 0]);
        for (const p of px) { let bi = 0, bd = Infinity; cs.forEach((q, i) => { const d = d2(p, q); if (d < bd) { bd = d; bi = i; } }); const t = sum[bi]; t[0] += p[0]; t[1] += p[1]; t[2] += p[2]; t[3]++; }
        cs = cs.map((q, i) => sum[i][3] ? [sum[i][0] / sum[i][3], sum[i][1] / sum[i][3], sum[i][2] / sum[i][3]] : q);
    }
    const seen = new Set(), cols = [];
    for (const q of cs) { const g = q.map(level), k = g.join(); if (!seen.has(k)) { seen.add(k); cols.push(g.map((l) => Math.round(l * 255 / 7))); } }
    const rgb = new Uint8Array(N * 3);
    for (let i = 0; i < N; i++) {
        const o = (BAYER[Math.floor(i / CARD) % 4][i % CARD % 4] / 16 - 0.47) * DITHER, p = [px[i][0] + o, px[i][1] + o, px[i][2] + o];
        let bi = 0, bd = Infinity;
        cols.forEach((q, k) => { const d = d2(p, q); if (d < bd) { bd = d; bi = k; } });
        rgb.set(cols[bi], 3 * i);
    }
    return { rgb, colours: cols };
}

// the full master (FULL x FULL or any n x n RGB bytes) -> { colour: PNG bytes, grey: PNG bytes }
function derive(full, n) {
    const c = down(full, n || FULL);
    return { colour: writePng(CARD, CARD, colour(c).rgb), grey: writePng(CARD, CARD, grey(c), PAL) };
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

function writeAll(dir, name, full, n) {
    fs.mkdirSync(path.join(dir, 'colour'), { recursive: true });
    const d = derive(full, n);
    fs.writeFileSync(path.join(dir, 'colour', name + '.png'), d.colour);
    fs.writeFileSync(path.join(dir, name + '.png'), d.grey);
}

module.exports = { FULL, CARD, PAL, readPng, writePng, background, importPicture, down, grey, colour, derive, readFull };

if (require.main === module) {
    const [cmd, ...a] = process.argv.slice(2);
    if (cmd === 'import' && a.length >= 3) {
        const [pic, dir, name, crop] = a;
        const full = importPicture(readPng(fs.readFileSync(pic)), crop && crop.split(',').map(Number));
        fs.mkdirSync(path.join(dir, 'full'), { recursive: true });
        fs.writeFileSync(path.join(dir, 'full', name + '.png'), writePng(FULL, FULL, full));
        writeAll(dir, name, full, FULL);
    } else if (cmd === 'derive' && a.length >= 1) {
        const [dir, ...names] = a;
        const list = names.length ? names : fs.readdirSync(path.join(dir, 'full')).filter((f) => /\.png$/i.test(f)).map((f) => f.slice(0, -4)).sort();
        let n = 0;
        for (const name of list) {
            const f = readFull(fs.readFileSync(path.join(dir, 'full', name + '.png')));
            writeAll(dir, name, f.rgb, f.n);
            if (++n % 100 === 0) console.log(`${n} / ${list.length}`);
        }
        console.log(`${n} photos made from full/`);
    } else {
        console.error('photoderive.js import PICTURE.png PHOTOS_DIR NAME [x,y,size] | derive PHOTOS_DIR [NAME ...]');
        process.exit(2);
    }
}
