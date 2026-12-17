// pcsprites prebuild: the data is made outside the repo (it comes from NHL 95 PC's pictures and the cartridge's
// sprites, so it is never committed). It is made per league (the jerseys differ): output/pcs-93-94/ for the
// cartridge's and the Sega CD's rosters, output/pcs-<league folder>/ for a league built with the expansion mod
// (LEAGUE_SET), e.g. output/pcs-current/. npm run pcs:data makes them (docs/PIPELINE.md). The build reads output/pcs/:
// this copies the league's set there (output/pcs/SET.txt names it). Data made by hand straight into output/pcs/
// (no SET.txt) is used as it is when no set for the league is there.
const fs = require('fs'), path = require('path');
const out = path.join(__dirname, '..', '..', 'output');
const dir = path.join(out, 'pcs');
const need = ['pcspool.bin', 'pcsteams.bin', 'pcstpl.bin', 'pcslut.bin', 'pcsgeom.bin', 'pcslst.bin', 'pcsclut.bin', 'pcscrest.bin', 'pcsfolut.bin', 'pcsnum.inc', 'pcsalts.bin', 'pcsjname.bin', 'pcsalut.bin', 'pcsanthem.bin', 'pcsacrest.bin'];
const set = process.env.LEAGUE_SET && (process.env.NHL94_MODS || 'expansion').split(',').includes('expansion') ? path.basename(path.resolve(process.env.LEAGUE_SET.split(';')[0].trim())) : '93-94';
// PCS_SIZE (tools/build.js, a ROM size in MB past 4): the data made for that many SSF2 banks ((size - 4) x 2, one
// template a bank), output/pcs-<set>/ssf<banks>/ (npm run pcs:data -- <set> --banks <banks>), unless the set's own data
// has that many; its jersey tables pick from those templates only
const size = Number(process.env.PCS_SIZE || 0), want = size >= 999 ? 'max' : size > 4 ? (size - 4) * 2 : 0;   // (999: unlimited, every template)
const bankCount = (d) => { const f = path.join(d, 'pcsbanks.bin'); return fs.existsSync(f) ? fs.statSync(f).size / 0x80000 : 0; };
// Abdul 2026-12-13 (turnkey): the data is made, or made again, here when it is missing or older than its inputs (the
// face-off map, his jersey fixes, the roster sets, the data tools: freshness.js)
require('./freshness').ensure(set, { banks: want ? [want] : [] });
let src = path.join(out, `pcs-${set}`);
// PCS_SIZE 4: the 4 MB file's own data, more base templates and no banks (npm run pcs:data -- <set> --base4 N)
if (size === 4) src = path.join(src, 'base4');
else if (want && bankCount(src) !== want) {
    const s2 = path.join(src, `ssf${want}`);
    if (!fs.existsSync(path.join(s2, 'pcsbanks.bin'))) {
        console.error(`pcsprites: no PC sprite data for a${want === 'max' ? 'n unlimited' : ` ${size} MB`} ROM (${want === 'max' ? 'every template' : want + ' SSF2 banks'}) of the ${set} league: make it with npm run pcs:data -- ${set} --banks ${want} (mods/pcsprites/docs/PIPELINE.md)`);
        process.exit(1);
    }
    src = s2;
}
const miss = (d) => need.filter((f) => !fs.existsSync(path.join(d, f)));
if (fs.existsSync(src) && !miss(src).length) {
    fs.rmSync(dir, { recursive: true, force: true });
    fs.mkdirSync(dir, { recursive: true });
    for (const f of fs.readdirSync(src)) if (fs.statSync(path.join(src, f)).isFile()) fs.copyFileSync(path.join(src, f), path.join(dir, f));
    fs.writeFileSync(path.join(dir, 'SET.txt'), set + '\n');
    console.log(`pcsprites: the ${set} data (${path.relative(path.join(out, '..'), src).replace(/\\/g, '/')}/)`);
} else if (!fs.existsSync(path.join(dir, 'SET.txt')) && fs.existsSync(dir) && !miss(dir).length) {
    console.log('warning pcsprites: no output/pcs-' + set + '/: using output/pcs/ as it is (made by hand; it must be the ' + set + ' data)');
} else {
    console.error(`pcsprites: no PC sprite data for the ${set} league: output/pcs-${set}/ is ${fs.existsSync(src) ? 'missing ' + miss(src).join(', ') : 'not there'}. ` +
        `Make it with npm run pcs:data${set === '93-94' ? '' : ` -- ${set}`} (mods/pcsprites/docs/PIPELINE.md).`);
    process.exit(1);
}
// PcsNumExtra: the SSF2 templates in this data (one a 512 KB bank)
fs.writeFileSync(path.join(dir, 'pcsextra.inc'), `PcsNumExtra\tequ\t${bankCount(dir)}\t\t\t\t\t;SSF2 templates (pcsprites.js: output/pcs/pcsbanks.bin's 512 KB banks)\r\n`);
// past 6 SSF2 banks (a 15 MB, 32 MB or unlimited ROM) the jersey tables go with the pool (PcsTabHigh) in the 93-94 data too:
// their anthem skaters and face-off crests grow with the templates, and in the low area they pushed the 1.7 MB pool (6 base
// templates) from $140000 to $160000, past $300000 (2026-12-15). The 4 and 7 MB ROMs keep them low, as made.
if (bankCount(dir) > 6) {
    const f = path.join(dir, 'pcsnum.inc'), t = fs.readFileSync(f, 'latin1');
    if (/^PcsTabHigh\s+equ\s+0/m.test(t)) {
        fs.writeFileSync(f, t.replace(/^(PcsTabHigh\s+equ\s+)0/m, '$11'), 'latin1');
        console.log(`pcsprites: ${bankCount(dir)} SSF2 banks: the jersey tables go with the pool (PcsTabHigh 1)`);
    }
}
// the centre ice crest's own slot tables per jersey (iceLut.js: the jersey's colours, or the league's art/ice/jersey/maps.csv
// pick, NHL9XStudio's Generated art page), only where they differ from PcsLut's
{
    const league = set === '93-94' ? null : path.resolve(process.env.LEAGUE_SET.split(';')[0].trim());   // (null: the cartridge's)
    const ice = require('./iceLut').make(dir, league);
    fs.writeFileSync(path.join(dir, 'pcsilut.bin'), ice.bytes);
    if (ice.entries) console.log(`pcsprites: centre ice: ${ice.entries} jerseys with their own crest colours (${ice.picks} picked in art/ice/jersey/maps.csv)`);
}
// the crest maps, sparse (pcs94.asm .crest): a word offset per map from the table's start, then per map its tile's non-clear
// bytes (2 pixels each) as (byte 0-31, left pixel's cell + 1, right pixel's cell + 1), and $FF. A frame's crest is built
// in RAM at each frame change: this way only its few pixels are looked up (a crest has 11 of 64 on average)
{
    const m = fs.readFileSync(path.join(dir, 'pcscrest.bin')), n = m.length / 64, body = [];
    const head = Buffer.alloc(2 * n);
    for (let k = 0; k < n; k++) {
        head.writeUInt16BE(2 * n + body.length, 2 * k);
        for (let b = 0; b < 32; b++) { const l = m[64 * k + 2 * b], r = m[64 * k + 2 * b + 1]; if (l || r) body.push(b, l, r); }
        body.push(0xFF);
    }
    fs.writeFileSync(path.join(dir, 'pcscrestsp.bin'), Buffer.concat([head, Buffer.from(body)]));
}
// the face-off close-up's joint slot tables, indexed (pcs94.asm PcsFoTab): a byte per home/visitor pair (padded even) naming
// one of the distinct 32-byte groups (its 4 SSF2/base x SSF2/base 8-byte nibble tables), then the groups. A league has only
// a few distinct groups (2026-27 Current: 9 of 1,369 pairs), so 43,808 bytes become about 1.7 KB
{
    const t = fs.readFileSync(path.join(dir, 'pcsfolut.bin')), groups = [], keys = new Map(), idx = [];
    for (let o = 0; o < t.length; o += 32) {
        const k = t.subarray(o, o + 32).toString('hex');
        if (!keys.has(k)) { keys.set(k, groups.length); groups.push(t.subarray(o, o + 32)); }
        idx.push(keys.get(k));
    }
    if (groups.length > 256) { console.error(`pcsprites: ${groups.length} distinct face-off tables (a byte index holds 256)`); process.exit(1); }
    if (idx.length & 1) idx.push(0);
    fs.writeFileSync(path.join(dir, 'pcsfoix.bin'), Buffer.concat([Buffer.from(idx), ...groups]));
}
// the jersey tables of a league cartridge (PcsTabHigh), split so that the ones that fit go into the room the pool's 128 KB
// alignment leaves before it (pcspool.asm): pcstabs1.asm before the cnop, pcstabs2.asm (the rest) after the pool. Each
// table group (a label and its incbins, from pcstables.asm) is tested against the room left by the assembler itself, with
// its size from here (rounded up even), so a group either fits whole or goes after the pool
{
    const src = fs.readFileSync(path.join(__dirname, 'src', 'pcsprites', 'pcstables.asm'), 'latin1').split(/\r?\n/);
    const groups = []; let g = null;
    for (const l of src) {
        const lab = l.match(/^([A-Za-z_]\w*)(\s|$)/);
        if (lab && !/\bequ\b/i.test(l) && !/End$/.test(lab[1])) { g = { lines: [], size: 0 }; groups.push(g); }
        if (!g) continue;
        g.lines.push(l);
        const inc = l.match(/^\s+incbin\s+\.\.\\output\\pcs\\(\S+)/i);
        if (inc) g.size += fs.statSync(path.join(dir, inc[1])).size;
    }
    let one = ['PcsGapAt', 'PcsGapTop\tequ\t((PcsGapAt+$1FFFF)>>17)<<17\t;the 128 KB block the pool starts at'], two = [];
    groups.forEach((x, k) => {
        const sz = x.size + 2;
        one.push(`\tif\t(PcsGapTop-*)>=${sz}`, `PcsLow${k}\tequ\t1`, ...x.lines, '\teven', '\telse', `PcsLow${k}\tequ\t0`, '\tendif');
        two.push(`\tif\tPcsLow${k}=0`, ...x.lines, '\teven', '\tendif');
    });
    fs.writeFileSync(path.join(dir, 'pcstabs1.asm'), ';\t(pcsprites.js) the jersey tables that fit before the pool\r\n' + one.join('\r\n') + '\r\n', 'latin1');
    fs.writeFileSync(path.join(dir, 'pcstabs2.asm'), ';\t(pcsprites.js) the jersey tables that did not fit before the pool\r\n' + two.join('\r\n') + '\r\n', 'latin1');
}
// the cartridge's player sprite tiles: drawn from the templates instead, so the build leaves them out (spriteTrim.js)
require('./spriteTrim.js');
