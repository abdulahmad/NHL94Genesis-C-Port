// spriteTrim.js (pcsprites prebuild): with the PC sprites, every player frame is drawn from a template (PcsSetColors
// sets the home and visitor tables for every rink set up), so the cartridge's sprite tiles are read only for the other
// sort objects: the goal nets (frames 405, 406), the puck (395-404) and its shadow / the stars (394, 563-576); NHL 95
// PC's data keeps the same frames stock (gen7.py NONPLAYER: 384-406, 563-576). This writes output/obj/pcs-sprites/ with
// those frames' tiles only (in their order: a frame's pieces keep sharing tiles as addframe2 expects), the frame data's
// tile words renumbered (every other piece points at tile 0), the header's offsets moved, and points the build's
// graphics94.asm at them. src/ and Extracted/ are not touched.
'use strict';
const fs = require('fs'), path = require('path');
const ROOT = path.join(__dirname, '..', '..');
const MODSRC = path.join(ROOT, 'modsrc');
const OUT = path.join(ROOT, 'output', 'obj', 'pcs-sprites');
const KEEP = (f) => (f >= 384 && f <= 406) || (f >= 563 && f <= 576);
const gfx = path.join(MODSRC, 'graphics94.asm');
let asm = fs.readFileSync(gfx, 'latin1');
// the files the build includes after the label (another mod may have pointed one elsewhere)
const inc = (label) => {
    const r = new RegExp(`^${label}\\b[^\\n]*\\n(?:[ \\t]*;[^\\n]*\\n)*[ \\t]+incbin[ \\t]+([^\\s;]+)`, 'm').exec(asm);
    if (!r) throw new Error(`spriteTrim: no incbin after ${label} in modsrc/graphics94.asm`);
    return r[1];
};
const file = (p) => path.resolve(MODSRC, p.replace(/\\/g, '/'));
const names = { Sprites: inc('Sprites'), Spritetiles: inc('Spritetiles'), frameSprData: inc('frameSprData') };
const hdr = Buffer.from(fs.readFileSync(file(names.Sprites)));
const tiles = fs.readFileSync(file(names.Spritetiles));
const sd = Buffer.from(fs.readFileSync(file(names.frameSprData)));
if (hdr.length !== 10 || hdr.readUInt32BE(4) !== 10 + tiles.length) throw new Error('spriteTrim: the sprite header is not the cartridge\'s (jimdata past the tiles)');
const palAt = hdr.readUInt32BE(0) - 10;               // (the 4 sprite palettes, the tiles file's last 128 bytes)
if (palAt < 0 || palAt + 128 !== tiles.length) throw new Error('spriteTrim: the sprite palettes are not at the end of the tiles');
const SZ = (b) => ((b >> 2) & 3) + 1, SH = (b) => (b & 3) + 1;   // sizetab: width / height in tiles
const nfr = sd.readUInt16BE(2) / 2;
const used = new Uint8Array(palAt / 32);
const pieces = (f) => { const a = sd.readUInt16BE(f * 2), b = sd.readUInt16BE(f * 2 + 2), o = []; for (let p = a; p < b; p += 8) o.push(p); return o; };
for (let f = 1; f < nfr - 1; f++) if (KEEP(f)) for (const p of pieces(f)) {
    const t = sd.readUInt16BE(p + 4), n = SZ(sd[p + 7]) * SH(sd[p + 7]);
    if (t >= 0x4000) continue;                        // (not the cartridge's: the fight mod's NHLPA 93 tiles)
    for (let k = 0; k < n; k++) used[t + k] = 1;
}
const map = new Int32Array(used.length).fill(-1);
const kept = [];
for (let t = 0; t < used.length; t++) if (used[t]) { map[t] = kept.length; kept.push(tiles.subarray(t * 32, t * 32 + 32)); }
for (let f = 1; f < nfr - 1; f++) for (const p of pieces(f)) {
    const t = sd.readUInt16BE(p + 4);
    if (t >= 0x4000) continue;
    sd.writeUInt16BE(KEEP(f) ? map[t] : 0, p + 4);
}
const newTiles = Buffer.concat([...kept, tiles.subarray(palAt)]);
hdr.writeUInt32BE(10 + kept.length * 32, 0);
hdr.writeUInt32BE(10 + newTiles.length, 4);
fs.mkdirSync(OUT, { recursive: true });
fs.writeFileSync(path.join(OUT, 'Sprites.bin'), hdr);
fs.writeFileSync(path.join(OUT, 'Spritetiles.bin'), newTiles);
fs.writeFileSync(path.join(OUT, 'frameSprData.bin'), sd);
for (const [k, v] of Object.entries(names)) asm = asm.replace(v, `..\\output\\obj\\pcs-sprites\\${k}.bin`);
fs.writeFileSync(gfx, asm, 'latin1');
console.log(`pcsprites: the cartridge's sprite tiles cut to the nets' and the puck's (${kept.length} of ${used.length} tiles: ${Math.round((used.length - kept.length) * 32 / 1024)} KB dropped)`);
