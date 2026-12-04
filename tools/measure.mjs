import { readFile, writeFile, mkdir } from 'node:fs/promises';
import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { execFileSync } from 'node:child_process';
import { brotliCompressSync, constants } from 'node:zlib';
import { runInNewContext } from 'node:vm';
import { minify } from 'terser';

const root = fileURLToPath(new URL('../', import.meta.url));
const path = (...parts) => resolve(root, ...parts);
const read = file => readFile(path(file), 'utf8');
const out = path('build/measure');
await mkdir(out, { recursive: true });
const compiler = path('build/host/qjs-compile');
const player = process.env.CQJ_TEST_PLAYER || path('build/host/cqj-run');
const android = process.env.CQJ_ANDROID_BUILD || path('build/android');
const game = await read('benchmarks/tiles/game.js');
const browser = await read('benchmarks/tiles/browser.js');
const template = await read('benchmarks/tiles/page.html');
const replay = await read('tests/tiles-replay.js');

// Retain the entry point that a native or browser host would call.
const rules = (await minify(game, { mangle: { toplevel: true, reserved: ['newBoard'] } })).code;
const fullScript = (await minify(game + '\n' + browser, { toplevel: true })).code;
const html = template.replace('/* GAME */', () => fullScript);
await writeFile(path(out, 'index.html'), html);
const script = path(out, 'rules.js');
const bytecode = path(out, 'rules.jsc');
await writeFile(script, rules);
execFileSync(compiler, [script, bytecode]);
const replayScript = rules + '\n' + replay;
runInNewContext(replayScript);
await writeFile(path(out, 'replay.js'), replayScript);
execFileSync(compiler, [path(out, 'replay.js'), path(out, 'replay.jsc')]);
execFileSync(player, [path(out, 'replay.jsc')]);

function sizes(value) {
    const bytes = Buffer.from(value);
    return { raw: bytes.length, brotli11: brotliCompressSync(bytes, {
        params: { [constants.BROTLI_PARAM_QUALITY]: 11 }
    }).length };
}
const archive = await readFile(path(android, 'quickjs/libqjs.a'));
const archiveLimit = 450000;
const report = {
    units: 'bytes',
    androidArchive: { raw: archive.length, exclusiveLimit: archiveLimit,
        pass: archive.length < archiveLimit },
    androidVmOnly: sizes(await readFile(path(android, 'libcqj_vm.so'))),
    sameGameRules: { javascript: sizes(rules), quickjsBytecode: sizes(await readFile(bytecode)) },
    singleFilePlayableH5: sizes(html),
};
await writeFile(path(out, 'sizes.json'), JSON.stringify(report, null, 2) + '\n');
console.log(JSON.stringify(report, null, 2));
if (process.argv.includes('--check') && !report.androidArchive.pass) process.exitCode = 1;
