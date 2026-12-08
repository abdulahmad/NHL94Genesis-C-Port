#!/usr/bin/env node
// test.js: photoderive.js still makes the same pixels (a copy elsewhere, such as the Studio league editor's, runs this
// file against itself: node test.js PATH/TO/photoderive.js). The input is made here: a 130 x 150 RGBA picture of
// gradients and a soft-edged disc with transparent corners, so the crop, the studio backdrop (seeded and not), the area
// average, the greys and the colour are all used.
'use strict';
const path = require('path');
const crypto = require('crypto');
const P = require(process.argv[2] ? path.resolve(process.argv[2]) : path.join(__dirname, 'photoderive.js'));

const W = 130, H = 150, rgba = new Uint8Array(W * H * 4);
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const d = Math.hypot(x - 65, y - 60), a = Math.max(0, Math.min(255, Math.round((70 - d) * 12)));
    rgba.set([(x * 2 + y) & 255, (y * 3) & 255, (x * y) & 255, a], 4 * (y * W + x));
}
const pic = { w: W, h: H, rgba };
const sha = (b) => crypto.createHash('sha256').update(b[0] === 0x89 && b[1] === 0x50 ? P.readPng(b).rgba : b).digest('hex').slice(0, 16);   // (a PNG: its pixels, not its compression)
const full = P.importPicture(pic), fullPng = P.writePng(P.FULL, P.FULL, full);
const crop = P.importPicture(pic, [10, 20, 100]), seeded = P.importPicture(pic, null, 8479979);
const d = P.derive(full, P.FULL), ds = P.derive(seeded, P.FULL, 8479979), back = P.readFull(fullPng), d2 = P.derive(back.rgb, back.n);
const got = { full: sha(fullPng), crop: sha(Buffer.from(crop)), seeded: sha(Buffer.from(seeded)), colour: sha(d.colour), grey: sha(d.grey), again: sha(d2.colour) + sha(d2.grey), cart: sha(d.cart), cartSeeded: sha(ds.cart), full48: sha(d.full48) };
const want = require('./test.json');
let bad = 0;
for (const k of Object.keys(want)) if (got[k] !== want[k]) { console.error(`photoderive: ${k} is ${got[k]}, not ${want[k]}`); bad++; }
if (process.env.PHOTODERIVE_WRITE) { require('fs').writeFileSync(path.join(__dirname, 'test.json'), JSON.stringify(got, null, 1) + '\n'); console.log('wrote test.json'); }
else if (bad) process.exit(1);
else console.log('photoderive: the same bytes (' + Object.keys(want).length + ' checks)');
