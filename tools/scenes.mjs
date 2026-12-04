// Import a fixed-resolution screen-space Canvas. Validate the editor's camera
// and layout scaffold before replacing it with the player's viewport.
import { sceneInstances } from './scene-instances.mjs';
import { nodeFactory } from './prefabs.mjs';

export function sceneScript(records, manifest, resolveFrame, projectFile) {
    function fail(node, reason) { throw Error((node?._name || node?.__type__ || 'scene') + ': ' + reason); }
    function read(ref, type) {
        const index = ref?.__id__;
        const obj = Number.isSafeInteger(index) && index >= 0 && records[index];
        if (!obj || (type && obj.__type__ !== type)) fail(obj, 'invalid reference to ' + (type || 'component'));
        return obj;
    }
    function components(node, index) {
        return (node._components ?? []).map(ref => {
            const data = read(ref);
            if (data.node?.__id__ !== index) fail(node, 'mismatched component owner');
            return data;
        }).filter(c => c._enabled !== false);
    }
    function single(node, list, type) {
        const found = list.filter(c => c.__type__ === type);
        if (found.length !== 1) fail(node, 'expected one active ' + type);
        return found[0];
    }
    const near = (value, target) => Number.isFinite(value) && Math.abs(value - target) <= 1e-6;
    function identityRotationAndScale(n) {
        return ['x','y','z'].every(k => (n._lrot?.[k] ?? 0) === 0 && (n._lscale?.[k] ?? 1) === 1)
            && Math.abs(n._lrot?.w ?? 1) === 1;
    }
    if (!Array.isArray(records) || records[0]?.__type__ !== 'cc.SceneAsset')
        throw Error('expected a Creator 3.8 cc.SceneAsset');
    const rootRef = records[0].scene;
    const root = read(rootRef, 'cc.Scene');
    const rootInfo = root._prefab && read(root._prefab, 'cc.PrefabInfo');
    if (rootInfo?.targetOverrides?.length || rootInfo?.instance) fail(root, 'scene-level target overrides are unsupported');
    const rootComponents = components(root, rootRef.__id__);
    if (rootComponents.length) fail(root, 'unsupported scene component ' + rootComponents[0].__type__);
    if (root._parent || root._active === false || root._children?.length !== 1 ||
        !identityRotationAndScale(root) ||
        ['x','y','z'].some(k => (root._lpos?.[k] ?? 0) !== 0))
        fail(root, 'expected a single screen-space Canvas under an untransformed scene root');
    const canvasRef = root._children[0], canvas = read(canvasRef, 'cc.Node');
    if (canvas._parent?.__id__ !== rootRef.__id__) fail(canvas, 'inconsistent Canvas parent');
    const active = components(canvas, canvasRef.__id__);
    const ui = single(canvas, active, 'cc.UITransform');
    const screen = single(canvas, active, 'cc.Canvas');
    const {width, height} = manifest;
    if (screen._alignCanvasWithScreen === false || ui._contentSize?.width !== width ||
        ui._contentSize?.height !== height || ui._anchorPoint?.x !== .5 || ui._anchorPoint?.y !== .5 ||
        !near(canvas._lpos?.x, width/2) ||
        !near(canvas._lpos?.y, height/2) || (canvas._lpos?.z ?? 0) !== 0)
        fail(canvas, 'expected a centered Canvas matching the logical width and height');
    const widgets = active.filter(c => c.__type__ === 'cc.Widget');
    if (widgets.length > 1 || widgets.some(c => c._alignFlags !== 45 || c._target ||
        ['_left','_right','_top','_bottom'].some(k => !near(c[k] ?? 0, 0))))
        fail(canvas, 'only the default edge-aligned Canvas Widget is supported');

    const camera = read(screen._cameraComponent, 'cc.Camera');
    const cameraNode = read(camera.node, 'cc.Node');
    const children = canvas._children ?? [];
    const cameraIndex = camera.node.__id__;
    if (children.filter(ref => ref?.__id__ === cameraIndex).length !== 1 ||
        cameraNode._parent?.__id__ !== canvasRef.__id__ || cameraNode._active === false ||
        cameraNode._children?.length || cameraNode._prefab ||
        !identityRotationAndScale(cameraNode) || (cameraNode._lpos?.x ?? 0) || (cameraNode._lpos?.y ?? 0))
        fail(cameraNode, 'expected a dedicated centered Canvas camera child');
    const cameraComponents = components(cameraNode, cameraIndex);
    const rect = camera._rect;
    const extra = cameraComponents.find(c => c !== camera);
    if (extra) fail(cameraNode, 'unsupported camera component ' + extra.__type__);
    if (cameraComponents.length !== 1 ||
        camera._projection !== 0 || camera._targetTexture || camera._clearFlags !== 7 ||
        !rect || rect.x !== 0 || rect.y !== 0 || rect.width !== 1 || rect.height !== 1 ||
        !Number.isInteger(camera._visibility) || ['r','g','b'].some(k => camera._color?.[k] !== 0) ||
        camera._color?.a !== 255)
        fail(cameraNode, 'expected a full-viewport orthographic camera with opaque black clear color');

    const bindings = new Map();
    for (const [alias, id] of Object.entries(manifest.sceneNodes ?? {})) {
        if (!alias || typeof id !== 'string' || !id || bindings.has(id))
            throw Error('invalid or duplicate sceneNodes binding: ' + alias);
        bindings.set(id, alias);
    }
    const nodes = records.slice();
    nodes[canvasRef.__id__] = {
        ...canvas, _parent:null, _lpos:{x:width/2, y:-height/2, z:0},
        _children:children.filter(ref => ref.__id__ !== cameraIndex),
        _components:canvas._components.filter(ref => read(ref) !== screen && !widgets.includes(read(ref)))
    };
    const instances = sceneInstances(projectFile, resolveFrame, camera._visibility);
    const factory = nodeFactory(nodes, canvasRef, resolveFrame, bindings, camera._visibility, instances);
    const setup = bindings.size ? 'stage.nodes=Object.create(null);' : '';
    const mount = setup + '(' + factory + ')(stage.root);';
    return instances.declarations.length ? '(()=>{' + instances.declarations.join('') + mount + '})();' : mount;
}
