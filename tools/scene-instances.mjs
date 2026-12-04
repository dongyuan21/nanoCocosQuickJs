import { readFileSync } from 'node:fs';
import { visitMetadata } from './creator-images.mjs';
import { nodeFactory } from './prefabs.mjs';

// Compile a source tree once per UUID. Scene instances retain their own root
// handles; only property overrides are emitted at each placement.
export function sceneInstances(projectFile, resolveFrame, layers) {
    const files = new Map(), compiled = new Map(), declarations = [];
    let indexed = false;
    function source(uuid) {
        if (compiled.has(uuid)) return compiled.get(uuid);
        if (!indexed) {
            visitMetadata(projectFile('assets'), '.prefab.meta', (path, meta) => {
                if (meta?.importer !== 'prefab' || !meta.uuid) return;
                const matches = files.get(meta.uuid) ?? [];
                matches.push(path.slice(0,-5));
                files.set(meta.uuid, matches);
            });
            indexed = true;
        }
        const paths = files.get(uuid);
        if (!paths) throw Error('missing prefab UUID: ' + uuid);
        if (paths.length !== 1) throw Error('ambiguous prefab UUID: ' + uuid);
        const file = projectFile(paths[0]);
        try {
            const asset = JSON.parse(readFileSync(file,'utf8'));
            const ref = asset[0]?.data, root = asset[ref?.__id__];
            const info = asset[root?._prefab?.__id__];
            if (asset[0]?.__type__ !== 'cc.Prefab' || root?.__type__ !== 'cc.Node' ||
                info?.__type__ !== 'cc.PrefabInfo' || !info.fileId)
                throw Error('expected a prefab root with a fileId');
            let height = 0;
            const factory = 'p' + compiled.size;
            const code = nodeFactory(asset,ref,resolveFrame,new Map(),layers,{
                measure(level) { height = Math.max(height,level); }
            });
            declarations.push('const ' + factory + '=' + code + ';');
            const item = {factory, fileId:info.fileId, position:root._lpos, height};
            compiled.set(uuid,item);
            return item;
        } catch (error) { throw Error(file + ': ' + error.message, {cause:error}); }
    }
    function instance(info, node, index, record, level) {
        const data = record(info.instance,'cc.PrefabInstance');
        const uuid = info.asset?.__uuid__;
        const fail = reason => { throw Error((node._name || data.fileId || 'instance') + ': ' + reason); };
        if (!uuid || (info.root && info.root.__id__ !== index)) fail('invalid prefab instance root or asset');
        if (data.mountedChildren?.length || data.mountedComponents?.length || data.removedComponents?.length)
            fail('mounted children/components and removed components are unsupported');
        const asset = source(uuid);
        if (level + asset.height - 1 > 126) fail('excessive prefab hierarchy depth');
        let pos, active;
        for (const ref of data.propertyOverrides ?? []) {
            const prop = record(ref,'CCPropertyOverrideInfo');
            const target = record(prop.targetInfo,'cc.TargetInfo');
            const path = prop.propertyPath, value = prop.value;
            if (target.localID?.length !== 1 || target.localID[0] !== asset.fileId)
                fail('only overrides on the prefab root are supported');
            if (!Array.isArray(path)) fail('invalid override path');
            const [key,axis] = path;
            if ((key === '_lpos' || key === 'position') && path.length === 1) {
                if (!value || !Number.isFinite(value.x) || !Number.isFinite(value.y) || (value.z ?? 0) !== 0)
                    fail('expected a finite 2D position');
                pos = {x:value.x,y:value.y};
            } else if ((key === '_lpos' || key === 'position') && path.length === 2 &&
                (axis === 'x' || axis === 'y') && Number.isFinite(value)) {
                pos ??= {x:asset.position?.x ?? 0,y:asset.position?.y ?? 0};
                pos[axis] = value;
            } else if (path.length === 1 && (key === '_active' || key === 'active') && typeof value === 'boolean') {
                active = value;
            } else {
                // These are common editor overrides with no rendered effect in this profile.
                const nameOnly = ['_name','name'].includes(key) && typeof value === 'string';
                const identityRotation = ['_lrot','rotation'].includes(key) && value?.x === 0 &&
                    value.y === 0 && value.z === 0 && Math.abs(value.w) === 1;
                const scale = ['_lscale','scale'].includes(key), euler = ['_euler','eulerAngles'].includes(key);
                const identityVector = (scale || euler) && ['x','y','z'].every(k => value?.[k] === (scale ? 1 : 0));
                if (path.length !== 1 || !(nameOnly || identityRotation || identityVector))
                    fail('unsupported property override: ' + path.join('.'));
            }
        }
        let settings = '';
        if (pos) {
            if (Math.abs(pos.x) > 16777216 || Math.abs(pos.y) > 16777216) fail('position out of range');
            settings += '.setPosition(' + pos.x + ',' + (-pos.y) + ')';
        }
        if (active !== undefined) settings += '.setVisible(' + active + ')';
        return {factory:asset.factory,settings,id:data.fileId};
    }
    return {instance,declarations};
}
