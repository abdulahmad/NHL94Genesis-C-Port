#!/usr/bin/env node
// node mods/pcsprites/ensureData.js [SET ...] [--into DIR]: make the PC sprite data current for each set (freshness.js:
// remade only when it is missing or older than its inputs). With --into DIR (a native port's or NHL Classic's build
// folder): the 93-94 data goes to DIR/pcs, and each league set that already has DIR/rosters/<set>/pcs is kept current
// there too, with the centre ice crest's tables (pcsilut.bin) from the set's colours and picks. The native port's and
// NHL Classic's builds run it, so the exe always has the current face-off map, jersey fixes and roster sets with nothing
// to run by hand (Abdul 2026-12-13).
const fs = require('fs'), path = require('path');
const { ensure, inputs, ROOT } = require('./freshness');
const argv = process.argv.slice(2), ci = argv.indexOf('--into');
const into = ci >= 0 ? argv[ci + 1] : null;
const sets = argv.filter((a, k) => !a.startsWith('--') && argv[k - 1] !== '--into');
const dest = {};
if (into) {
    dest['93-94'] = path.join(into, 'pcs');
    const { rosters } = inputs(), rd = path.join(into, 'rosters');
    if (rosters && fs.existsSync(rd))
        for (const s of fs.readdirSync(rd))
            if (fs.existsSync(path.join(rd, s, 'pcs')) && fs.existsSync(path.join(rosters, 'sets', s, 'pcjerseys.csv'))) dest[s] = path.join(rd, s, 'pcs');
}
const todo = [...new Set([...sets, ...Object.keys(dest)])];
if (!todo.length) todo.push('93-94');
let bad = 0;
for (const set of todo) {
    if (!ensure(set)) { bad++; continue; }
    const dst = dest[set];
    if (!dst) continue;
    const src = path.join(ROOT, 'output', `pcs-${set}`);
    fs.mkdirSync(dst, { recursive: true });
    let n = 0;
    for (const f of fs.readdirSync(src)) {
        const a = path.join(src, f), b = path.join(dst, f);
        if (!fs.statSync(a).isFile() || /\.pkl$/.test(f)) continue;   // (the pipeline's own work files stay)
        if (fs.existsSync(b) && fs.readFileSync(b).equals(fs.readFileSync(a))) continue;
        fs.copyFileSync(a, b); n++;
    }
    // the centre ice crest's own tables (iceLut.js), from the set the program plays with: its copy beside the program, else the
    // roster sets' own (a pick made on NHL9XStudio's Generated art page reaches the port with no ROM build)
    const { rosters } = inputs();
    const league = set === '93-94' ? null : [path.join(into, 'rosters', set), rosters && path.join(rosters, 'sets', set)]
        .find((d) => d && fs.existsSync(path.join(d, 'colours.csv')));
    if (set === '93-94' || league) {
        const ice = require('./iceLut').make(src, league || null), b = path.join(dst, 'pcsilut.bin');
        if (!fs.existsSync(b) || !fs.readFileSync(b).equals(ice.bytes)) { fs.writeFileSync(b, ice.bytes); n++; }
    }
    console.log(`pcsprites: ${set} data -> ${dst}${n ? ` (${n} files updated)` : ' (already current)'}`);
}
process.exit(bad ? 1 : 0);
