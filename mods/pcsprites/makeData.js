#!/usr/bin/env node
// npm run pcs:data [-- SET ...]: make the pcsprites mod's data (docs/PIPELINE.md, steps 1-5) for each league it is built
// with: 93-94 (the cartridge's and the Sega CD's rosters; the default) and a roster set's folder name (current, ...)
// -> output/pcs-<SET>/, which the mod's prebuild copies to output/pcs/ for a build with that league.
//   Reads: your NHL 95 PC disc (NHL95_ISO, else NHL95.iso in this folder or ../NHL94Genesis-C-Port/build/), the roster
//   sets (PCS_ROSTERS, else ../NHLClassic or ../nhl-classic classic/rosters-modern), the native port (beside this repo:
//   its PC-style gap pictures, and build/romleague for a league's palettes), EA-NHL-Tools (beside this repo) and
//   Extracted/ (npm run build:retail first). Python 3 with numpy and pycdlib. About 10 minutes a set.
//   93-94: PCS_NBASE=6 (since mods/packpics, 2026-12-12: the menu pictures packed, the code ends below $140000); a league set: PCS_NBASE=6 (the pool must end below $300000: a league's colour photos go past it, mod.json
//   "includeWindow", and the build's lowFill puts the mods' code in the first MB, so the pool starts at $140000; the jersey
//   tables that fit go before it, in the room its 128 KB alignment leaves, and the face-off tables are indexed: 2026-12-12,
//   Recommended current ends at $2FBF9C). A league set also PCS_TABHIGH=1 MAXP=6; its pcsprites.csv picks apply.
const fs = require('fs'), path = require('path');
const { spawnSync } = require('child_process');
const ROOT = path.join(__dirname, '..', '..');
const TOOLS = path.join(__dirname, 'tools');
const first = (l) => l.filter(Boolean).find((p) => fs.existsSync(p));
const iso = first([process.env.NHL95_ISO, path.join(ROOT, 'NHL95.iso'), path.join(ROOT, '..', 'NHL94Genesis-C-Port', 'build', 'NHL95.iso')]);
const rosters = first([process.env.PCS_ROSTERS, ...['NHLClassic', 'nhl-classic'].map((d) => path.join(ROOT, '..', d, 'classic', 'rosters-modern'))]);
// Abdul's fixes to NHL 95 PC's HOMEPALS/AWAYPALS (crests, colours): PCS_PALFIX, else the pcpalfix.c beside the roster sets
// (../draw/pcpalfix.c from them). Without it the 93-94 data uses the disc's stock records (Abdul 2026-12-12).
const palfix = first([process.env.PCS_PALFIX, rosters && path.join(rosters, '..', 'draw', 'pcpalfix.c')]);
const py = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
const die = (t) => { console.error(`pcs:data: ${t}`); process.exit(1); };
if (!iso) die('no NHL 95 PC disc: set NHL95_ISO, or put NHL95.iso in this folder');
if (!rosters) die('no roster sets: set PCS_ROSTERS (a folder with sets/<set>/pcjerseys.csv ...), or clone the roster sets beside this repo');
if (!palfix) console.warn('pcs:data: no PCS_PALFIX: the PC jerseys are the disc\'s own records (without the fixes)');
if (!fs.existsSync(path.join(ROOT, 'Extracted', 'NHL94', 'Graphics'))) die('no Extracted/NHL94/Graphics: npm run build:retail first');
// --banks 6,8,22,56,max: also the data for ROMs with that many SSF2 banks (a 7, 8, 15, 32 MB ROM: (MB - 4) x 2), each in
// output/pcs-<SET>/ssf<N>/ (its jersey tables pick from those templates); 12 (10 MB) is the set's own data.
// --reuse: steps 1-3 are not run again when the work folder has their files (only step 5 for each bank count)
const argv = process.argv.slice(2);
const bi = argv.indexOf('--banks');
const banks = bi >= 0 ? argv[bi + 1].split(',').map((n) => (n === 'max' ? 'max' : Number(n))).filter((n) => n === 'max' || (n > 0 && n !== 12)) : [];   // (max: every template, the unlimited ROM)
const reuse = argv.includes('--reuse');
// --step5: with --reuse, step 5 (rom.py) runs again even when its output is there (freshness.js: only the face-off map
// or fo7.py changed). Every output folder gets INPUTS.json (freshness.js: what it was made from)
const step5 = argv.includes('--step5');
const { writeStamp } = require('./freshness');
// --base4 N: also the data for the 4 MB file alone, N base templates and no SSF2 banks (output/pcs-<SET>/base4/): with no
// banks to page, its pool and tables may pass $300000 (the build's 4 MB size uses it when it is there)
const b4 = argv.indexOf('--base4');
const base4 = b4 >= 0 ? Number(argv[b4 + 1]) : 0;
const sets = argv.filter((a, k) => !a.startsWith('--') && argv[k - 1] !== '--banks' && argv[k - 1] !== '--base4');
if (!sets.length) sets.push('93-94');
const run = (args, env) => {
    console.log(`  ${py} ${args.join(' ')}`);
    const r = spawnSync(py, args, { cwd: TOOLS, stdio: 'inherit', env: { ...process.env, ...env } });
    if (r.status !== 0) die(`${args[0]} failed (${r.error ? r.error.message : 'exit ' + r.status})`);
};
for (const set of sets) {
    const work = path.join(ROOT, 'output', `pcs-work-${set}`), out = path.join(ROOT, 'output', `pcs-${set}`);
    const env = { PCS_ROSTERS: rosters, ...(palfix ? { PCS_PALFIX: palfix } : {}), PCS_SET: set === '93-94' ? '93-94' : 'current', PCS_WORK: work, PCS_OUT: out };
    if (set !== '93-94') {
        const lg = path.join(rosters, 'sets', set);
        if (!fs.existsSync(path.join(lg, 'teams.csv'))) die(`no roster set ${set} in ${rosters}/sets`);
        const { checkFolder } = require('../../tools/league/check');
        const r = checkFolder(lg, { season: true, fourlines: true, out: path.join(work, 'league') });
        if (r.errors || !r.league) die(`the ${set} league could not be made (${r.errors ? r.errors + ' errors' : 'the native port\'s romleague or the NHL 94 ROM is missing'})`);
        Object.assign(env, { PCS_LEAGUE: lg, PCS_NBASE: process.env.PCS_NBASE || '6', PCS_TABHIGH: '1', MAXP: '6',
            PCS_ANY_SEASON: process.env.PCS_ANY_SEASON === '0' ? '0' : '1' });   // (other seasons' jerseys in the selector: base.py other_seasons)
        fs.mkdirSync(work, { recursive: true });
        console.log(`pcs:data ${set}: ${lg}`);
        run(['lgpal.py', r.league], env);
    } else {
        // 6 base templates (packpics, 2026-12-12; 5 before): the pool (about 293 KB a template) must end below $300000 (the SSF2 windows) after a full
        // set's code (Recommended 93/94: $1C0000 to $2E1BA0); 7 (the tools' default) is 2 MB and passes it in every build
        Object.assign(env, { PCS_NBASE: process.env.PCS_NBASE || '6' });
        fs.mkdirSync(work, { recursive: true }); console.log('pcs:data 93-94');
    }
    const done = reuse && ['pc95.pkl', 'groups4.pkl', 'fallback2_1.6.pkl'].every((f) => fs.existsSync(path.join(work, f)));
    if (!done) {
        run(['extract.py', iso, path.join(work, 'pc95.pkl')], env);
        run(['group3.py'], env);
        run(['fallback2.py', '1.6'], env);
    }
    if (!done || step5 || !fs.existsSync(path.join(out, 'pcsbanks.bin'))) run(['rom.py'], env);
    writeStamp(out, set, base4 ? { base4 } : {});
    console.log(`pcs:data ${set}: output/pcs-${set}/`);
    if (base4) {
        run(['rom.py'], { ...env, PCS_NBASE: String(base4), PCS_EXTRA: '0', PCS_OUT: path.join(out, 'base4') });
        writeStamp(path.join(out, 'base4'), set, { base4 });
        console.log(`pcs:data ${set}: output/pcs-${set}/base4/ (${base4} base templates, the 4 MB file)`);
    }
    for (const n of banks) {
        const o = path.join(out, `ssf${n}`);
        run(['rom.py'], { ...env, PCS_EXTRA: n === 'max' ? '999' : String(n), PCS_OUT: o });
        writeStamp(o, set);
        console.log(`pcs:data ${set}: output/pcs-${set}/ssf${n}/ (${n === 'max' ? 'every template, the unlimited ROM' : `${n} SSF2 banks, a ${4 + n / 2} MB ROM`})`);
    }
}
