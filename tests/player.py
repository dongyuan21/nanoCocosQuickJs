"""Check actual exported games, native input, animation, microtasks and class lifetimes."""
import json
import shutil
from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
preview, compiler = (Path(x).resolve() for x in sys.argv[1:])
with TemporaryDirectory() as temp:
    temp = Path(temp)
    package, image = temp/'game.cqj', temp/'frame.ppm'
    def export(project):
        run(['node', root/'tools/export.mjs', project, package, compiler], check=True)
    def play(events=''):
        run([preview, package, image], input=events, text=True, check=True)
        _, dims, _, pixels = image.read_bytes().split(b'\n',3)
        width, height = map(int, dims.split())
        assert len(pixels) == width*height*3
        def pixel(x,y):
            offset = 3*(y*width+x)
            return pixels[offset:offset+3].hex()
        return pixel

    export(root/'examples/instances')
    twins = package.read_bytes()
    # CQJ2 sprite table contains exactly one image for both instances.
    assert twins[12 + int.from_bytes(twins[8:12],'little')] == 1
    def markers(events, *origins):
        pixel = play(events)
        for y in range(48):
            for x in range(64):
                visible = any(px <= x < px+6 and py <= y < py+6 for px,py in origins)
                assert pixel(x,y) == ('37b4ba' if visible else '000000'), (x,y,origins)
    release = 'pointer 8 8 0\nframe 0\n'
    left_drag = 'pointer 12 10 1\npointer 34 5 1\nframe 0\n'
    markers('',(8,8))
    markers(release,(8,8),(40,16))
    markers(release+left_drag,(34,5),(40,16))
    markers(release+left_drag+release+'pointer 52 30 1\nframe 0\n',(34,5),(52,30))

    # Edits to the template propagate to every instance that inherits a property.
    instance_project = temp/'instances'
    shutil.copytree(root/'examples/instances',instance_project)
    instance_scene = instance_project/'assets/Twins.scene'
    linked = json.loads(instance_scene.read_text())
    placements = [n for n in linked if n['__type__'] == 'cc.PrefabInstance']
    placements[0]['propertyOverrides'].pop(0)
    instance_scene.write_text(json.dumps(linked))
    export(instance_project)
    markers('',(35,20))  # Canvas center plus the template's (3,4) local offset.
    last_good = package.read_bytes()
    def reject_instance(message):
        result = run(['node',root/'tools/export.mjs',instance_project,package,compiler],
                     capture_output=True,text=True)
        assert result.returncode and message in result.stderr, result.stderr
        assert package.read_bytes() == last_good
    info = placements[1]
    prop = linked[info['propertyOverrides'][0]['__id__']]
    prop['propertyPath'] = ['_lscale']
    instance_scene.write_text(json.dumps(linked))
    reject_instance('unsupported property override')
    prop['propertyPath'] = ['position']
    target = linked[prop['targetInfo']['__id__']]
    original_id = target['localID']
    target['localID'] = ['unknown-child']
    instance_scene.write_text(json.dumps(linked))
    reject_instance('only overrides on the prefab root')
    target['localID'] = original_id
    info['mountedChildren'] = [{'__id__':0}]
    instance_scene.write_text(json.dumps(linked))
    reject_instance('mounted children/components')
    info['mountedChildren'] = []
    instance_scene.write_text(json.dumps(linked))
    sidecar = instance_project/'assets/Marker.prefab.meta'
    copied = instance_project/'assets/Duplicate.prefab.meta'
    shutil.copyfile(sidecar, copied)
    reject_instance('ambiguous prefab UUID')
    copied.unlink()
    sidecar.unlink()
    reject_instance('missing prefab UUID')

    export(root/'examples/layers')
    def check_pair(events, left, top):
        pixel = play(events)
        for y in range(48):
            for x in range(64):
                color = '000000'
                if left <= x < left+8 and top <= y < top+6:
                    color = 'e9a542'
                if left+4 <= x < left+10 and top+1 <= y < top+7:
                    color = '37b4ba'
                assert pixel(x,y) == color, (x,y,color,pixel(x,y))
    check_pair('',16,16)
    check_pair('pointer 40 32 1\nframe 0\n',40,32)

    static = temp/'static'
    shutil.copytree(root/'examples/layers', static)
    manifest = json.loads((static/'scene.json').read_text())
    del manifest['scripts'], manifest['sceneNodes']
    (static/'scene.json').write_text(json.dumps(manifest))
    export(static)
    check_pair('frame 0\n',16,16)

    # Discovery follows instantiated records. An unused PNG may be unreadable,
    # yet adding its valid sidecar and moving used images must not change output.
    original = package.read_bytes()
    assets = static/'assets'
    meta = json.loads((assets/'amber.png.meta').read_text())
    unused = json.loads(json.dumps(meta).replace(meta['uuid'], '00000000-0000-4000-8000-000000000099'))
    (assets/'unused.png.meta').write_text(json.dumps(unused))
    (assets/'unused.png').write_bytes(b'not a PNG')
    nested = assets/'textures'
    nested.mkdir()
    for suffix in ('.png','.png.meta'):
        (assets/('amber'+suffix)).rename(nested/('renamed'+suffix))
    export(static)
    assert package.read_bytes() == original

    # Duplicate used IDs fail deterministically and do not replace a good package.
    duplicate = assets/'duplicate.png.meta'
    duplicate.write_text(json.dumps(meta))
    def reject(message):
        result = run(['node',root/'tools/export.mjs',static,package,compiler],capture_output=True,text=True)
        assert result.returncode and message in result.stderr, result.stderr
        assert package.read_bytes() == original
    reject('ambiguous SpriteFrame')
    duplicate.unlink()
    used_meta = nested/'renamed.png.meta'
    meta['subMetas']['f9941']['userData']['rotated'] = True
    used_meta.write_text(json.dumps(meta))
    reject('untrimmed standalone PNG')
    used_meta.unlink()
    reject('missing PNG mapping')
    meta['subMetas']['f9941']['userData']['rotated'] = False
    used_meta.write_text(json.dumps(meta))

    # A prefab and a scene can share an image also named explicitly by a script.
    prefab = json.loads((root/'examples/paddle/Beacon.prefab').read_text())
    prefab[4]['_spriteFrame']['__uuid__'] = meta['subMetas']['f9941']['uuid']
    prefab[2]['_contentSize'].update(width=8,height=6)
    (static/'marker.prefab').write_text(json.dumps(prefab))
    mixed = dict(manifest, sprites={'s0':'assets/textures/renamed.png'},
                 prefabs={'marker':'marker.prefab'}, scripts=['probe.js'])
    (static/'scene.json').write_text(json.dumps(mixed))
    (static/'probe.js').write_text('stage.prefabs.marker(stage.root);globalThis.scene={frame(){}};')
    export(static)
    packed = package.read_bytes()
    resource_offset = 12 + int.from_bytes(packed[8:12],'little')
    assert packed[resource_offset] == 2
    assert play()(0,0) == 'e9a542'
    (static/'scene.json').write_text(json.dumps(manifest))
    export(static)

    # A rejected edit must leave the previously exported game playable.
    valid = package.read_bytes()
    scene_path = static/manifest['scene']
    records = json.loads(scene_path.read_text())
    camera = next(item for item in records if item['__type__'] == 'cc.Camera')
    camera['_projection'] = 1
    scene_path.write_text(json.dumps(records))
    rejected = run(['node',root/'tools/export.mjs',static,package,compiler],capture_output=True,text=True)
    assert rejected.returncode and 'Layers.scene: Camera:' in rejected.stderr
    assert package.read_bytes() == valid

    export(root/'examples/paddle')
    assert play()(80,103) == '63debf'
    packed = package.read_bytes()
    assert packed[:4] == b'CQJ2'
    package.write_bytes(packed[:-1])
    assert run([preview,package,image],input='',text=True).returncode != 0
    package.write_bytes(packed)
    moved = play('pointer 28 100 1\nframe 0.1\n')
    assert moved(28,103) == '63debf' and moved(80,103) == '142939'
    assert moved(84,32) == 'ffbc72'
    export(root/'examples/signal')
    assert play()(12,40) == 'ffe9a8'
    wait = 'frame 0.1\n'*7
    assert play(wait)(12,40) == '44776b'
    assert play(wait+'pointer 12 40 1\nframe 0\n')(20,15) == 'ffe9a8'

    (temp/'scene.json').write_text(json.dumps(dict(width=4,height=2,scripts=['main.js'])))
    (temp/'main.js').write_text('''
        for (let i = 0; i < 100000; ++i) {
            let r = new stage.Rect(1,1,2,2);
            r.x = i;
            if (r.x !== i || !r.contains(i+1,2)) throw Error('native rectangle');
        }
        // The numeric fast path accepts detached calls and rejects coercion.
        const rect = stage.rect;
        for (const bad of [[1,2], ['1',0,1,1,0], [0,0,NaN,1,0], [0,0,1,1,-1]]) {
            let rejected = false;
            try { rect(...bad); } catch (e) { rejected = e instanceof TypeError; }
            if (!rejected) throw Error('bad rectangle accepted');
        }
        if (rect(-1,0,6,2,0.5) !== undefined) throw Error('unexpected draw result');
        let flag = 0;
        globalThis.scene = { frame() { stage.rect(0,0,2,2,flag); },
            pointer() { Promise.resolve().then(() => flag=0x4a1234); } };
    ''')
    export(temp)
    assert play('pointer 1 1 1\nframe 0\n')(0,0) == '4a1234'
    package.write_bytes(package.read_bytes()[:-1])
    assert run([preview,package,image], input='', text=True).returncode != 0

    # Render, move, hide, reorder, detach, and reattach a native subtree.
    (temp/'scene.json').write_text(json.dumps(dict(width=12,height=8,scripts=['main.js'])))
    (temp/'main.js').write_text("""
        const bg = stage.root.child().setRect(12,8,0x112233);
        const group = stage.root.child().setPosition(1,1);
        const red = group.child().setRect(3,2,0xff0000);
        const blue = group.child().setPosition(1,0).setRect(3,2,0x0000ff);
        function rejects(f) { try { f(); } catch { return; } throw Error('invalid tree accepted'); }
        rejects(() => group.setParent(red));
        rejects(() => stage.root.setParent(null));
        rejects(() => blue.setSiblingIndex(2));
        globalThis.scene = {
            frame() {},
            pointer(x) {
                if (x === 1) red.setSiblingIndex(1);
                if (x === 2) group.setPosition(4,2);
                if (x === 3) group.setVisible(false);
                if (x === 4) group.setParent(null);
                if (x === 5) group.setParent(bg).setVisible(true);
            }
        };
    """)
    export(temp)
    assert play()(2,1) == '0000ff'
    def steps(*actions):
        return ''.join(f'pointer {x} 0 1\nframe 0\n' for x in actions)
    assert play(steps(1))(2,1) == 'ff0000'
    positions = play(steps(1,2))
    assert positions(5,2) == 'ff0000' and positions(2,1) == '112233'
    assert play(steps(2,3))(5,2) == '112233'
    assert play(steps(2,4))(5,2) == '112233'
    assert play(steps(2,3,4,5))(5,2) == '0000ff'
