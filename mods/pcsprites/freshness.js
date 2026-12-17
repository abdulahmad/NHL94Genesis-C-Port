// The PC sprite data's inputs (Abdul 2026-12-13: "this should be a turnkey solution": a build always uses the current
// map, palettes and roster sets with nothing to run by hand). makeData.js writes output/pcs-<SET>/INPUTS.json with the
// two fingerprints below; ensure() (pcsprites.js, before a build; ensureData.js, for the native port) remakes the data
// when it is missing or made from other inputs:
//   full  : the disc, Abdul's jersey fixes (pcpalfix.c), the set's roster files, every data tool but fo7.py
//   step5 : the face-off close-up's map, face, tool and crests (faceoff-map.json, faceoff-face.json, fo7.py, crest-engine.js, the crest pictures,
//           the crest picks and hand-made cells in <crests>/faceoff/): only step 5 (rom.py) runs again. Without the disc
//           the crests alone are remade (tools/focrest.py, from the jersey tables step 5 made: a new crest pick, hand-made
//           cell or rink colours reach the ROM); a new face-off map waits for the disc
const fs = require('fs'), path = require('path'), crypto = require('crypto');
const { spawnSync } = require('child_process');
const first = (l) => l.filter(Boolean).find((p) => fs.existsSync(p));
const ROOT = first([
    path.join(__dirname, '..', '..', '..', 'NHL94Genesis'),
    path.join(__dirname, '..', '..', '..', 'nhl94genesis'),
    path.join(__dirname, '..', '..'),
]);
const TOOLS = path.join(__dirname, 'tools');
const OUT = path.join(ROOT, 'output');
function inputs() {
    const iso = first([process.env.NHL95_ISO, path.join(ROOT, 'NHL95.iso'), path.join(ROOT, '..', 'NHL94Genesis-C-Port', 'build', 'NHL95.iso')]);
    const rosters = first([process.env.PCS_ROSTERS, ...['NHLClassic', 'nhl-classic'].map((d) => path.join(ROOT, '..', d, 'classic', 'rosters-modern'))]);
    const palfix = first([process.env.PCS_PALFIX, rosters && path.join(rosters, '..', 'draw', 'pcpalfix.c')]);
    return { iso, rosters, palfix };
}
const STEP5 = ['fo7.py', 'faceoff-map.json', 'faceoff-face.json', 'focrest.py', 'benchup.py'];
// other seasons' jerseys in a league's selector (PCS_ANY_SEASON, on unless 0; never for 93-94): the roster sets beside it
const anySeason = (set) => set !== '93-94' && process.env.PCS_ANY_SEASON !== '0';
const otherSets = (rosters, set) => {
    const d = rosters && path.join(rosters, 'sets');
    return d && fs.existsSync(d) ? fs.readdirSync(d).sort().filter((o) => o !== set && fs.existsSync(path.join(d, o, 'pcjerseys.csv'))) : [];
};
function fingerprint(set) {
    const { iso, rosters, palfix } = inputs();
    const h = () => crypto.createHash('sha1'), full = h(), s5 = h();
    const add = (hh, f) => { if (f && fs.existsSync(f)) { hh.update(path.basename(f) + '\0'); hh.update(fs.readFileSync(f)); } else hh.update('-\0'); };
    if (iso) full.update('iso ' + fs.statSync(iso).size + '\0');
    add(full, palfix);
    if (set !== '93-94' && rosters) for (const f of ['pcjerseys.csv', 'colours.csv', 'teams.csv', 'pcsprites.csv']) add(full, path.join(rosters, 'sets', set, f));
    const others = anySeason(set) ? otherSets(rosters, set) : [];   // (other seasons' jerseys: base.py other_seasons reads these)
    full.update('any season ' + others.length + '\0');
    for (const o of others) for (const f of ['pcjerseys.csv', 'colours.csv', 'rosters.ini']) add(full, path.join(rosters, 'sets', o, f));
    for (const f of fs.readdirSync(TOOLS).sort()) {
        if (!/\.(py|json)$/.test(f)) continue;
        add(STEP5.includes(f) ? s5 : full, path.join(TOOLS, f));
    }
    add(full, path.join(__dirname, 'makeData.js'));
    add(s5, path.join(__dirname, 'crest-engine.js'));   // (the crest's drawing: fo7.py runs it)
    // the face-off close-up's crests (fo7.py): the season crests for 93-94, else the league's logos
    const walk = (d) => (fs.existsSync(d) ? fs.readdirSync(d, { withFileTypes: true }).sort((a, b) => (a.name < b.name ? -1 : 1))
        .flatMap((e) => (e.isDirectory() ? walk(path.join(d, e.name)) : /\.(png|svg|csv)$/i.test(e.name) ? [path.join(d, e.name)] : [])) : []);
    if (rosters) for (const f of walk(set === '93-94' ? path.join(rosters, '..', 'look', 'art', 'crests') : path.join(rosters, 'sets', set, 'art', 'logos'))) add(s5, f);
    for (const o of others) for (const f of walk(path.join(rosters, 'sets', o, 'art', 'logos'))) add(s5, f);
    return { full: full.digest('hex'), step5: s5.digest('hex') };
}
const stampOf = (dir) => { try { return JSON.parse(fs.readFileSync(path.join(dir, 'INPUTS.json'), 'utf8')); } catch (_) { return null; } };
function writeStamp(dir, set, extra) {
    fs.writeFileSync(path.join(dir, 'INPUTS.json'), JSON.stringify({ set, ...fingerprint(set), ...extra, made: new Date().toISOString() }, null, 1) + '\n');
}
// what to do for output/pcs-<set>/: null (up to date), 'step5', 'full'
function staleness(set) {
    const dir = path.join(OUT, `pcs-${set}`), st = stampOf(dir), fp = fingerprint(set);
    if (!st || !fs.existsSync(path.join(dir, 'pcsteams.bin'))) return 'full';
    if (st.full !== fp.full) return 'full';
    if (st.step5 !== fp.step5) return 'step5';
    for (const sub of ['base4', ...fs.readdirSync(dir).filter((d) => /^ssf/.test(d))]) {
        const s2 = stampOf(path.join(dir, sub));
        if (fs.existsSync(path.join(dir, sub, 'pcsteams.bin')) && (!s2 || s2.full !== fp.full || s2.step5 !== fp.step5)) return 'step5';
    }
    return null;
}
// make output/pcs-<set>/ current (and its base4 / ssfN folders, plus `banks` when asked): runs makeData.js when needed.
// -> true when the data is there and current. Without the disc or the roster sets it says so and leaves what is there.
function ensure(set, { banks = [], quiet = false } = {}) {
    const dir = path.join(OUT, `pcs-${set}`);
    let why = staleness(set);
    const subs = fs.existsSync(dir) ? fs.readdirSync(dir).filter((d) => /^ssf/.test(d)).map((d) => d.slice(3)) : [];
    const want = [...new Set([...subs, ...banks.map(String)])].filter((n) => n !== '12');   // (12 banks: the set's own data)
    if (!why && want.some((n) => !fs.existsSync(path.join(dir, `ssf${n}`, 'pcsbanks.bin')))) why = 'step5';
    if (!why) { if (!quiet) console.log(`pcsprites: the ${set} PC sprite data is up to date`); return true; }
    const { iso, rosters } = inputs();
    const st0 = stampOf(dir) || {};
    if (!iso && rosters && fs.existsSync(path.join(ROOT, 'Extracted', 'NHL94', 'Graphics')) && fs.existsSync(path.join(dir, 'pcsteams.bin'))) {
        const fp = fingerprint(set), map = why === 'step5' ? 'the face-off map' : 'the rest';
        if (why === 'full') console.warn(`pcsprites: the ${set} PC sprite data is from other inputs and can't be made here (no NHL95.iso): only its crests are kept current`);
        if (st0.step5 === fp.step5 || st0.crestOnly === fp.step5) { if (!quiet) console.log(`pcsprites: the ${set} PC sprite data's crests are up to date (${map} waits for NHL95.iso)`); return true; }
        const dirs = [dir, ...fs.readdirSync(dir).map((d) => path.join(dir, d))].filter((d) => fs.existsSync(path.join(d, 'meta3.pkl')) && fs.existsSync(path.join(d, 'pcsfojt.bin')));
        if (dirs.length) {
            console.log(`pcsprites: the ${set} PC sprite data's crests are from older inputs and there is no NHL95.iso: remaking the crests only (tools/focrest.py)`);
            const py = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
            for (const d of dirs) {
                const r = spawnSync(py, [path.join(TOOLS, 'focrest.py')], { cwd: ROOT, stdio: 'inherit',
                    env: { ...process.env, PCS_OUT: d, PCS_SET: set === '93-94' ? '93-94' : 'current', PCS_ROSTERS: rosters, PCS_WORK: path.join(OUT, `pcs-work-${set}`),
                    ...(set !== '93-94' ? { PCS_LEAGUE: path.join(rosters, 'sets', set), PCS_ANY_SEASON: anySeason(set) ? '1' : '0' } : {}) } });
                if (r.status !== 0) { console.warn('pcsprites: focrest.py failed: the crests stay as they were'); return fs.existsSync(path.join(dir, 'pcsteams.bin')); }
            }
            fs.writeFileSync(path.join(dir, 'INPUTS.json'), JSON.stringify({ ...st0, crestOnly: fp.step5 }, null, 1) + '\n');
            return true;
        }
    }
    if (!iso || !rosters || !fs.existsSync(path.join(ROOT, 'Extracted', 'NHL94', 'Graphics'))) {
        console.warn(`pcsprites: the ${set} PC sprite data is ${fs.existsSync(dir) ? 'out of date' : 'not made'} and can't be made here ` +
            `(${!iso ? 'no NHL95.iso' : !rosters ? 'no roster sets' : 'no Extracted/: npm run build:retail'})`);
        return fs.existsSync(path.join(dir, 'pcsteams.bin'));
    }
    const st = stampOf(dir) || {};
    const args = [path.join(__dirname, 'makeData.js'), set];
    if (why === 'step5') args.push('--reuse', '--step5');
    if (want.length) args.push('--banks', want.join(','));
    const b4 = st.base4 || (fs.existsSync(path.join(dir, 'base4', 'pcsteams.bin')) ? Number((stampOf(path.join(dir, 'base4')) || {}).base4 || 0) : 0);
    if (b4) args.push('--base4', String(b4));
    console.log(`pcsprites: the ${set} PC sprite data is ${why === 'full' ? (fs.existsSync(dir) ? 'from older inputs' : 'not made yet') : 'from an older face-off map'}: making it (${why === 'full' ? 'about 10 minutes' : 'about a minute'})`);
    const r = spawnSync(process.execPath, args, { cwd: ROOT, stdio: 'inherit' });
    return r.status === 0;
}
module.exports = { fingerprint, writeStamp, staleness, ensure, inputs, ROOT };
