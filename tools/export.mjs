// Bundle classic game scripts in declaration order into a trusted CQJ package.
import { readFile, writeFile, mkdtemp, mkdir, rename, rm, realpath } from 'node:fs/promises';
import { dirname, resolve, join, relative, isAbsolute, sep } from 'node:path';
import { deflateRawSync } from 'node:zlib';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { sceneScript } from './scenes.mjs';
import { prefabFactory } from './prefabs.mjs';
import { packSprites } from './sprites.mjs';
import { minify } from 'terser';

async function exportGame(projectDir, destination, compiler) {
    const root = await realpath(projectDir);
    const scene = JSON.parse(await readFile(join(root, 'scene.json'), 'utf8'));
    if (![scene.width, scene.height].every(n => Number.isInteger(n) && n > 0 && n <= 1024))
        throw Error('width and height must be integers in [1, 1024]');
    const hasScene = scene.scene !== undefined;
    if (hasScene && (typeof scene.scene !== 'string' || !scene.scene.length))
        throw Error('scene must name a Creator .scene file');
    const scriptFiles = scene.scripts === undefined && hasScene ? [] : scene.scripts;
    if (!Array.isArray(scriptFiles) || (!scriptFiles.length && !hasScene))
        throw Error('scripts must list at least one file for a script-only project');
    if (scene.sceneNodes !== undefined && (!hasScene || !scene.sceneNodes ||
        typeof scene.sceneNodes !== 'object' || Array.isArray(scene.sceneNodes)))
        throw Error('sceneNodes requires a scene and a map of aliases to Creator node IDs');
    async function projectFile(name) {
        const source = await realpath(resolve(root, name));
        const rel = relative(root, source);
        if (rel.startsWith('..' + sep) || rel === '..' || isAbsolute(rel))
            throw Error('file outside project: ' + name);
        return source;
    }
    const scripts = [];
    for (const name of scriptFiles)
        scripts.push(await readFile(await projectFile(name), 'utf8'));
    if (!scripts.length) scripts.push('globalThis.scene={frame(){}};');
    const sprites = [];
    for (const [name,file] of Object.entries(scene.sprites ?? {}))
        sprites.push([name,await readFile(await projectFile(file))]);
    const resources = sprites.length ? packSprites(sprites) : Buffer.alloc(0);
    const prefabs = Object.entries(scene.prefabs ?? {});
    if (prefabs.length || hasScene) {
        const sizes = new Map(sprites.map(([name, png]) => [name, {
            width: png.readUInt32BE(16), height: png.readUInt32BE(20)
        }]));
        const frameMap = new Map(Object.entries(scene.spriteFrames ?? {}));
        const factories = prefabs.length ? ['stage.prefabs=Object.create(null);'] : [];
        for (const [name,file] of prefabs) {
            try {
                const records = JSON.parse(await readFile(await projectFile(file), 'utf8'));
                factories.push('stage.prefabs[' + JSON.stringify(name) + ']=' + prefabFactory(records, frameMap, sizes) + ';');
            } catch (error) {
                throw Error(file + ': ' + error.message, {cause: error});
            }
        }
        if (hasScene) {
            try {
                const records = JSON.parse(await readFile(await projectFile(scene.scene), 'utf8'));
                factories.push(sceneScript(records, scene, frameMap, sizes));
            } catch (error) {
                throw Error(scene.scene + ': ' + error.message, {cause: error});
            }
        }
        scripts.unshift(factories.join('\n'));
    }
    const source = scripts.join('\n;\n');
    const directory = dirname(resolve(destination));
    await mkdir(directory, {recursive: true});
    const temp = await mkdtemp(join(directory, '.cqj-export-'));
    try {
        const input = join(temp, 'bundle.js');
        const output = join(temp, 'bundle.jsc');
        let best;
        // Source-level rewrites can expand QuickJS bytecode. Measure both results
        // with the same resource bytes and ZIP compression used by Android.
        for (const compress of [true, false]) {
            const {code} = await minify(source, {toplevel: true, compress});
            await writeFile(input, code);
            try {
                execFileSync(compiler, [input, output], {stdio: 'inherit'});
            } catch (error) {
                if (best && error.status > 0) continue;
                throw error;
            }
            const bytecode = await readFile(output);
            if (bytecode.length > 4 * 1024 * 1024) continue;
            const header = Buffer.alloc(12);
            header.write(sprites.length ? 'CQJ2' : 'CQJ1');
            header.writeUInt16LE(scene.width, 4);
            header.writeUInt16LE(scene.height, 6);
            header.writeUInt32LE(bytecode.length, 8);
            const bytes = Buffer.concat([header, bytecode, resources]);
            if (best && bytes.length > best.bytes.length) continue;
            const packedSize = deflateRawSync(bytes, {level: 9}).length;
            if (!best || (packedSize <= best.packedSize &&
                (bytes.length < best.bytes.length || packedSize < best.packedSize))) {
                best = {bytes, packedSize};
            }
        }
        if (!best) throw Error('bytecode exceeds player limit');
        await writeFile(join(temp, 'game.cqj'), best.bytes);
        await rename(join(temp, 'game.cqj'), destination);
        console.log(destination + ' (' + best.bytes.length + ' bytes)');
    } finally {
        await rm(temp, {recursive: true, force: true});
    }
}

const [, , project, output, compiler = fileURLToPath(new URL('../build/host/qjs-compile', import.meta.url))] = process.argv;
if (!project || !output) {
    console.error('usage: node tools/export.mjs PROJECT OUTPUT.cqj [qjs-compile]');
    process.exitCode = 2;
} else {
    await exportGame(project, output, compiler);
}
