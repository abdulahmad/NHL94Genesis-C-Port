// The centre ice crest per jersey (Abdul 2026-12-13; NHL9XStudio's Generated art page, lib/ice-jersey-map.js): output/pcs/
// pcsilut.bin, the tables PcsNib (pcs94.asm PcsILutOf) uses for the centre ice crest in place of PcsLut's. The crest's tiles
// are in the stock home order (colours.csv home, 0-15); the home team may wear any jersey (its away one, an alternate), and
// the crest is drawn in that jersey's colours: each home colour k becomes one of the jersey's 16 colours, map[k], drawn as
// the jersey template's palette slot nearest to it.
//   no pick (no row in the league's art/ice/jersey/maps.csv): map[k] = k's own colour (the nearest template slot to the
//     home colour itself, lut7.py's rule with the home palette; PcsLut's away tables come from the away palette, which is
//     right for the benches but not for the crest: those get an entry here)
//   a pick (team,jersey,method,map: 16 hex digits, design colour k -> the jersey's colour number): the nearest template
//     slot to the jersey's colour map[k] (a tie keeps the slot map[k])
// Layout: per jersey that differs from PcsLut, word jersey index, 16 bytes (SSF2 template), 16 bytes (base template);
// $FFFF ends it. Nothing differs: just $FFFF, and the crest is drawn as before. The cartridge's rosters have no picks; their
// away jerseys worn at home get entries (from the extracted Pals/TEAMh.pal).
const fs = require('fs'), path = require('path');

const gen = (w) => [(w & 15) >> 1, (w >> 4 & 15) >> 1, (w >> 8 & 15) >> 1].map((v) => v * 36);   // (lut7.py's rgb)
function lab(c) {
    const f = (u) => { u /= 255; return u > 0.04045 ? Math.pow((u + 0.055) / 1.055, 2.4) : u / 12.92; };
    const r = f(c[0]), g = f(c[1]), b = f(c[2]);
    const X = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.9505, Y = 0.2126 * r + 0.7152 * g + 0.0722 * b, Z = (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.089;
    const h = (t) => (t > 0.008856 ? Math.cbrt(t) : 7.787 * t + 16 / 116);
    return [116 * h(Y) - 16, 500 * (h(X) - h(Y)), 200 * (h(Y) - h(Z))];
}
const dist = (a, b) => { const p = lab(gen(a)), q = lab(gen(b)); return Math.hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]); };

function readMaps(file) {
    const out = new Map(); if (!fs.existsSync(file)) return out;
    const lines = fs.readFileSync(file, 'latin1').replace(/\r/g, '').split('\n').filter((l) => l.trim());
    const h = (lines.shift() || '').split(',').map((s) => s.trim());
    for (const l of lines) {
        const c = l.split(','), r = {}; h.forEach((k, i) => { r[k] = (c[i] || '').trim(); });
        if (r.team && r.jersey && /^[0-9a-fA-F]{16}$/.test(r.map || '')) out.set(r.team + ' ' + r.jersey, [...r.map].map((d) => parseInt(d, 16)));
    }
    return out;
}
function readColours(file) {
    const out = new Map();
    const lines = fs.readFileSync(file, 'latin1').replace(/\r/g, '').split('\n').filter((l) => l.trim());
    const h = lines.shift().split(','), ti = h.indexOf('team'), pi = h.indexOf('palette'), ci = h.indexOf('colours');
    for (const l of lines) {
        const c = l.split(','), w = String(c[ci] || '').trim().split(/\s+/).map((v) => parseInt(v, 16));
        if (w.length >= 16 && w.every((v) => !isNaN(v))) out.set(c[ti] + ' ' + (c[pi] || '').trim(), w.slice(0, 16));
    }
    return out;
}
/** one half's table: target colour of each home slot k (16 words, or null: k itself) -> 16 template slots */
function table(home, words, map, pal) {
    const t = [0];
    for (let k = 1; k < 15; k++) {
        const want = map ? words[map[k]] : home[k], keep = map ? map[k] : k;
        let best = 1, bd = Infinity;
        for (let q = 1; q < 15; q++) { const d = dist(want, pal[q]); if (d < bd - 1e-9 || (Math.abs(d - bd) <= 1e-9 && q === keep && best !== keep)) { bd = d; best = q; } }
        t.push(best);
    }
    t.push(15);
    return t;
}
// the cartridge's rosters (no league): the home palettes from the extracted graphics (Pals/TEAMh.pal, as setcfg.py reads them)
function cartColours(keys) {
    const g94 = process.env.G94 || path.join(__dirname, '..', '..', 'Extracted', 'NHL94', 'Graphics'), out = new Map();
    for (const [team] of keys) {
        const f = ['h.pal', 'h94.pal'].map((e) => path.join(g94, 'Pals', team + e)).find((x) => fs.existsSync(x)); if (!f) return null;
        const b = fs.readFileSync(f); out.set(team + ' home', Array.from({ length: 16 }, (_, i) => b.readUInt16BE(i * 2)));
    }
    return out;
}
/** dir: output/pcs (pcsteams.bin, pcslut.bin, pcsjkeys.json); league: the league folder or null (the cartridge's rosters)
 *  -> { bytes, entries, picks } */
function make(dir, league) {
    const end = Buffer.from([0xFF, 0xFF]);
    const keysFile = path.join(dir, 'pcsjkeys.json');
    if (!fs.existsSync(keysFile) || (league && !fs.existsSync(path.join(league, 'colours.csv')))) return { bytes: end, entries: 0, picks: 0 };
    const keys = JSON.parse(fs.readFileSync(keysFile, 'utf8')).map((l) => l.split(' = ')[0].split(' '));
    const teams = fs.readFileSync(path.join(dir, 'pcsteams.bin')), lut = fs.readFileSync(path.join(dir, 'pcslut.bin'));
    const cols = league ? readColours(path.join(league, 'colours.csv')) : cartColours(keys);
    if (!cols) return { bytes: end, entries: 0, picks: 0 };
    const maps = league ? readMaps(path.join(league, 'art', 'ice', 'jersey', 'maps.csv')) : new Map();
    const parts = []; let picks = 0;
    keys.forEach(([team, side], n) => {
        const home = cols.get(team + ' home'), words = cols.get(team + ' ' + side); if (!home || n * 68 + 68 > teams.length) return;
        const map = maps.get(team + ' ' + side) || null; if (map) picks++;
        if (map && !words) { console.log('warning pcsprites: art/ice/jersey/maps.csv: ' + team + ' ' + side + ' has no colours in colours.csv'); return; }
        const halves = [0, 34].map((o) => table(home, words, map, Array.from({ length: 16 }, (_, i) => teams.readUInt16BE(n * 68 + o + 2 + i * 2))));
        const mine = Buffer.from(halves.flat());
        if (mine.equals(lut.subarray(n * 32, n * 32 + 32))) return;
        const w = Buffer.alloc(2); w.writeUInt16BE(n); parts.push(w, mine);
    });
    for (const k of maps.keys()) if (!keys.some(([t, s]) => t + ' ' + s === k)) console.log('warning pcsprites: art/ice/jersey/maps.csv names ' + k + ', no jersey of this league');
    return { bytes: Buffer.concat([...parts, end]), entries: parts.length / 2, picks };
}
module.exports = { make, table, readMaps };
