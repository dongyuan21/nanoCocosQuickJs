// Bundle classic game scripts in declaration order into a trusted CQJ1 package.
import { readFile, writeFile, mkdtemp, mkdir, rename, rm, realpath } from 'node:fs/promises';
import { dirname, resolve, join, relative, isAbsolute, sep } from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { prefabFactory } from './prefabs.mjs';
import { packSprites } from './sprites.mjs';
import { minify } from 'terser';

async function exportGame(projectDir, destination, compiler) {
    const root = await realpath(projectDir);
    const scene = JSON.parse(await readFile(join(root, 'scene.json'), 'utf8'));
    if (![scene.width, scene.height].every(n => Number.isInteger(n) && n > 0 && n <= 1024))
        throw Error('width and height must be integers in [1, 1024]');
    if (!Array.isArray(scene.scripts) || !scene.scripts.length) throw Error('scripts must list at least one file');
    async function projectFile(name) {
        const source = await realpath(resolve(root, name));
        const rel = relative(root, source);
        if (rel.startsWith('..' + sep) || rel === '..' || isAbsolute(rel))
            throw Error('file outside project: ' + name);
        return source;
    }
    const scripts = [];
    for (const name of scene.scripts)
        scripts.push(await readFile(await projectFile(name), 'utf8'));
    const sprites = [];
    for (const [name,file] of Object.entries(scene.sprites ?? {}))
        sprites.push([name,await readFile(await projectFile(file))]);
    const resources = sprites.length ? packSprites(sprites) : Buffer.alloc(0);
    const prefabs = Object.entries(scene.prefabs ?? {});
    if (prefabs.length) {
        const sizes = new Map(sprites.map(([name, png]) => [name, {
            width: png.readUInt32BE(16), height: png.readUInt32BE(20)
        }]));
        const frameMap = new Map(Object.entries(scene.spriteFrames ?? {}));
        const factories = ['stage.prefabs=Object.create(null);'];
        for (const [name,file] of prefabs) {
            try {
                const records = JSON.parse(await readFile(await projectFile(file), 'utf8'));
                factories.push('stage.prefabs[' + JSON.stringify(name) + ']=' + prefabFactory(records, frameMap, sizes) + ';');
            } catch (error) {
                throw Error(file + ': ' + error.message, {cause: error});
            }
        }
        scripts.unshift(factories.join('\n'));
    }
    const {code} = await minify(scripts.join('\n;\n'), {toplevel: true});
    const directory = dirname(resolve(destination));
    await mkdir(directory, {recursive: true});
    const temp = await mkdtemp(join(directory, '.cqj-export-'));
    try {
        await writeFile(join(temp, 'bundle.js'), code);
        execFileSync(compiler, [join(temp, 'bundle.js'), join(temp, 'bundle.jsc')], {stdio: 'inherit'});
        const bytecode = await readFile(join(temp, 'bundle.jsc'));
        if (bytecode.length > 4 * 1024 * 1024) throw Error('bytecode exceeds player limit');
        const header = Buffer.alloc(12);
        header.write(sprites.length ? 'CQJ2' : 'CQJ1');
        header.writeUInt16LE(scene.width, 4);
        header.writeUInt16LE(scene.height, 6);
        header.writeUInt32LE(bytecode.length, 8);
        await writeFile(join(temp, 'game.cqj'), Buffer.concat([header, bytecode, resources]));
        await rename(join(temp, 'game.cqj'), destination);
        console.log(destination + ' (' + (header.length + bytecode.length + resources.length) + ' bytes)');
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
