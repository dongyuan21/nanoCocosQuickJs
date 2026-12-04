"""Check actual exported games, native input, animation, microtasks and class lifetimes."""
import json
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
        let flag = 0;
        globalThis.scene = { frame() { stage.rect(0,0,2,2,flag); },
            pointer() { Promise.resolve().then(() => flag=0x4a1234); } };
    ''')
    export(temp)
    assert play('pointer 1 1 1\nframe 0\n')(0,0) == '4a1234'
    package.write_bytes(package.read_bytes()[:-1])
    assert run([preview,package,image], input='', text=True).returncode != 0
