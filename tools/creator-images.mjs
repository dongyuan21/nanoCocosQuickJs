// Creator UUIDs live in sidecars. Index metadata once, then load pixels only
// when a reachable Sprite or an explicit script resource needs them.
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';

function indexFrames(directory) {
    const frames = new Map();
    visitMetadata(directory, '.png.meta', (path, meta) => {
        if (meta?.importer !== 'image') return;
        for (const sub of Object.values(meta.subMetas ?? {})) {
            if (sub?.importer !== 'sprite-frame' || typeof sub.uuid !== 'string') continue;
            const matches = frames.get(sub.uuid) ?? [];
            matches.push({file:path.slice(0,-5), data:sub.userData, meta});
            frames.set(sub.uuid, matches);
        }
    });
    return frames;
}

export function visitMetadata(directory, suffix, accept) {
    function visit(dir) {
        for (const entry of readdirSync(dir, {withFileTypes:true})) {
            const path = join(dir, entry.name);
            if (entry.isDirectory()) { visit(path); continue; }
            if (!entry.isFile() || !entry.name.toLowerCase().endsWith(suffix)) continue;
            let meta;
            try { meta = JSON.parse(readFileSync(path, 'utf8')); }
            catch (error) { throw Error(path + ': ' + error.message); }
            accept(path, meta);
        }
    }
    visit(directory);
}

export function collectSprites(manifest, projectFile) {
    const names = new Map(), files = new Map();
    const entries = [];
    const mapped = new Map(Object.entries(manifest.spriteFrames ?? {}));
    function add(key, file) {
        if (entries.length >= 255) throw Error('at most 255 sprites per package');
        const png = readFileSync(file);
        if (png.length < 24) throw Error('truncated PNG: ' + file);
        const sprite = {key, width:png.readUInt32BE(16), height:png.readUInt32BE(20)};
        entries.push([key,png]);
        names.set(key,sprite);
        if (!files.has(file)) files.set(file,sprite);
        return sprite;
    }
    for (const [key, path] of Object.entries(manifest.sprites ?? {}))
        add(key,projectFile(path));

    let index, serial = 0;
    const resolved = new Map();
    function resolveFrame(uuid) {
        if (mapped.has(uuid)) return names.get(mapped.get(uuid));
        if (resolved.has(uuid)) return resolved.get(uuid);
        if (typeof uuid !== 'string' || !uuid) return undefined;
        if (!index) {
            let directory;
            try { directory = projectFile('assets'); }
            catch (error) { if (error.code === 'ENOENT') return undefined; throw error; }
            index = indexFrames(directory);
        }
        const matches = index.get(uuid);
        if (!matches) return undefined;
        if (matches.length !== 1)
            throw Error('ambiguous SpriteFrame ' + uuid + ': ' + matches.map(m => m.file).sort().join(', '));
        const {file, data, meta} = matches[0];
        const image = projectFile(file);
        let sprite = files.get(image);
        if (!sprite) {
            let key;
            do { key = 's' + serial++; } while (names.has(key));
            sprite = add(key,image);
        }
        const texture = Object.values(meta.subMetas).find(sub =>
            sub?.importer === 'texture' && sub.uuid === data?.imageUuidOrDatabaseUri);
        if (!texture || texture.userData?.imageUuidOrDatabaseUri !== meta.uuid ||
            data.rotated || data.atlasUuid || data.trimX || data.trimY || data.offsetX || data.offsetY ||
            data.width !== sprite.width || data.height !== sprite.height ||
            data.rawWidth !== sprite.width || data.rawHeight !== sprite.height)
            throw Error(file + ': expected an untrimmed standalone PNG SpriteFrame: ' + uuid);
        resolved.set(uuid,sprite);
        return sprite;
    }
    return {entries, resolveFrame};
}
