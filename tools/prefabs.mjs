// Translate the static, unscaled 2D subset of Creator 3.8's indexed prefab
// records into construction calls. Only these calls ship in the bytecode.
export function prefabFactory(records, resolveFrame) {
    if (!Array.isArray(records) || records[0]?.__type__ !== 'cc.Prefab')
        throw Error('expected a Creator 3.8 cc.Prefab');
    return nodeFactory(records, records[0].data, resolveFrame);
}

export function nodeFactory(records, rootRef, resolveFrame, bindings = new Map(), visibleLayers, options = {}) {
    const fail = message => { throw Error(message); };
    const bound = new Set();
    const visited = new Set();
    const lines = [];
    function record(ref, type) {
        const index = ref?.__id__;
        const data = Number.isInteger(index) && records[index];
        if (!data || (type && data.__type__ !== type))
            fail('invalid reference to ' + (type || 'component'));
        return data;
    }
    function scalar(value, fallback) {
        const n = value === undefined ? fallback : value;
        if (!Number.isFinite(n) || Math.abs(n) > 16777216) fail('invalid coordinate');
        return n;
    }
    function visit(ref, parent, parentIndex, level) {
        const node = record(ref, 'cc.Node');
        const index = ref.__id__;
        const label = node._name || 'node ' + index;
        if (visited.has(index) || level > 126) fail(label + ': repeated node or excessive depth');
        visited.add(index);
        if ((node._parent?.__id__ ?? null) !== parentIndex) fail(label + ': inconsistent parent');
        const info = node._prefab && record(node._prefab, 'cc.PrefabInfo');
        const name = 'n' + index;
        function bind(id) {
            if (!bindings.has(id)) return;
            if (bound.has(id)) fail(label + ': duplicate bound node ID ' + id);
            bound.add(id);
            lines.push('stage.nodes[' + JSON.stringify(bindings.get(id)) + ']=' + name + ';');
        }
        if (options.measure) options.measure(level);
        if (info?.targetOverrides?.length || info?.nestedPrefabInstanceRoots?.length)
            fail(label + ': nested prefab or target overrides are unsupported');
        if (info?.instance) {
            if (!options.instance || parentIndex === null) fail(label + ': nested prefab instances are unsupported');
            const instance = options.instance(info, node, index, record, level);
            lines.push('const ' + name + '=' + instance.factory + '(' + parent + ')' + instance.settings + ';');
            bind(node._id || instance.id);
            return name;
        }
        const pos = node._lpos ?? {}, rot = node._lrot ?? {}, scale = node._lscale ?? {};
        if ((pos.z ?? 0) !== 0 || ['x','y','z'].some(k => (rot[k] ?? 0) !== 0 ||
            (scale[k] ?? 1) !== 1) || Math.abs(rot.w ?? 1) !== 1)
            fail(label + ': only untranslated Z, identity rotation and unit scale are supported');
        const x = scalar(pos.x, 0), y = -scalar(pos.y, 0);
        if (parentIndex !== null) lines.push('const ' + name + '=' + parent + '.child();');
        bind(node._id);
        if (x || y) lines.push(name + '.setPosition(' + x + ',' + y + ');');
        if (node._active === false) lines.push(name + '.setVisible(false);');
        let ui, sprite;
        for (const item of node._components ?? []) {
            const component = record(item);
            if (component.node?.__id__ !== index) fail(label + ': mismatched component owner');
            if (component._enabled === false) continue;
            if (component.__type__ === 'cc.UITransform' && !ui) ui = component;
            else if (component.__type__ === 'cc.Sprite' && !sprite) sprite = component;
            else fail(label + ': unsupported or duplicate ' + component.__type__);
        }
        if (sprite && sprite._spriteFrame) {
            if (visibleLayers !== undefined && !(visibleLayers & node._layer))
                fail(label + ': sprite layer is outside the Canvas camera visibility mask');
            const size = resolveFrame(sprite._spriteFrame.__uuid__);
            if (!size) fail(label + ': missing PNG mapping for ' + sprite._spriteFrame.__uuid__);
            if (!ui || ui._contentSize?.width !== size.width || ui._contentSize?.height !== size.height)
                fail(label + ': UITransform size must match the mapped standalone PNG');
            if ((sprite._type ?? 0) !== 0 || sprite._atlas || sprite._customMaterial ||
                sprite._sharedMaterial || sprite._useGrayscale ||
                (sprite._srcBlendFactor ?? 2) !== 2 || (sprite._dstBlendFactor ?? 4) !== 4 ||
                ['r','g','b','a'].some(k => (sprite._color?.[k] ?? 255) !== 255))
                fail(label + ': expected a simple, untinted sprite with default blending');
            const left = -scalar(ui._anchorPoint?.x, .5) * size.width;
            const top = -(1 - scalar(ui._anchorPoint?.y, .5)) * size.height;
            if (Math.abs(left) > 16777216 || Math.abs(top) > 16777216) fail(label + ': anchor out of range');
            // Draw relative to the pivot; its offset must never move child nodes.
            const offset = left || top ? '.setPosition(' + left + ',' + top + ')' : '';
            lines.push(name + '.child()' + offset + '.setSprite(' + JSON.stringify(size.key) + ');');
        }
        for (const child of node._children ?? []) visit(child, name, index, level + 1);
        return name;
    }
    const root = visit(rootRef, 'parent', null, 1);
    for (const [id, alias] of bindings) {
        if (!bound.has(id)) fail('sceneNodes.' + alias + ': node ID not found in Canvas: ' + id);
    }
    return '(parent)=>{const ' + root + '=parent.child();try{' + lines.join('') +
           'return ' + root + '}catch(error){' + root + '.setParent(null);throw error}}';
}
