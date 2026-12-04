import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { sceneScript } from '../tools/scenes.mjs';
import { prefabFactory } from '../tools/prefabs.mjs';

const upstream = fileURLToPath(new URL('../upstream/cocos-engine/', import.meta.url));
const file = 'editor/assets/default_prefab/ui/Sprite.prefab';
const prefab = JSON.parse(execFileSync('git', ['-C',upstream,'show','HEAD:' + file], {encoding:'utf8'}));
const uuid = prefab[4]._spriteFrame.__uuid__;
const frames = new Map([[uuid,'icon']]);
const sizes = new Map([['icon',{width:40,height:36}]]);
const compile = data => prefabFactory(data,frames,sizes);

// Use the upstream template verbatim, including UUID, centered pivot and metadata.
const make = new Function('return '+compile(prefab))();
class TraceNode {
    constructor() { this.children = []; this.at = [0,0]; }
    child() { const n = new TraceNode(); this.children.push(n); return n; }
    setPosition(x,y) { this.at=[x,y]; return this; }
    setSprite(key) { this.sprite=key; return this; }
    setVisible(v) { this.visible=v; return this; }
}
const root = make(new TraceNode());
assert.deepEqual(root.children[0].at,[-20,-18]);
assert.equal(root.children[0].sprite,'icon');

const nested = structuredClone(prefab);
nested[1]._children.push({__id__:7});
nested.push({__type__:'cc.Node', _parent:{__id__:1}, _lpos:{x:2,y:7,z:0}, _active:false});
const child = new Function('return '+compile(nested))()(new TraceNode()).children[1];
assert.deepEqual(child.at,[2,-7]);
assert.equal(child.visible,false);
for (const mutate of [
    p => { p[1]._children.push({__id__:1}); },
    p => { p[1]._lscale.x=2; },
    p => { p[4]._type=1; },
    p => { p[4]._color.r=0; },
    p => { p[4]._spriteFrame.__uuid__='missing'; },
    p => { p[2]._contentSize.width=10; },
    p => { p[4].node.__id__=4; }
]) {
    const copy=structuredClone(prefab);
    mutate(copy);
    assert.throws(()=>compile(copy));
}

// Import the complete, unmodified Creator 3.8 two-dimensional scene scaffold.
const template = JSON.parse(execFileSync('git', ['-C',upstream,'show',
    'HEAD:editor/assets/default_file_content/scene/scene-2d.scene'], {encoding:'utf8'}));
const sceneManifest = {width:960,height:640,sceneNodes:{canvas:template[2]._id}};
const buildScene = data => sceneScript(data,sceneManifest,frames,sizes);
const stage = {root:new TraceNode()};
new Function('stage',buildScene(template))(stage);
assert.deepEqual(stage.nodes.canvas.at,[480,320]);
assert.equal(stage.nodes.canvas.children.length,0);
for (const [change, expected] of [
    [p => { p[2]._lscale.x=2; }, /Canvas.*scale/],
    [p => { p[2]._lpos.x=12; }, /Canvas.*centered/],
    [p => { p[4]._projection=1; }, /Camera.*orthographic/],
    [p => { p[7]._left=12; }, /Canvas.*Widget/],
    [p => { p[2]._components.push({__id__:p.length}); p.push({__type__:'cc.Mask',node:{__id__:2}}); }, /Canvas.*cc.Mask/],
    [p => { p[2]._id='other'; }, /node ID not found/],
    [p => { p[1]._children.push({__id__:3}); }, /single screen-space Canvas/]
]) {
    const copy=structuredClone(template);
    change(copy);
    assert.throws(()=>buildScene(copy),expected);
}
