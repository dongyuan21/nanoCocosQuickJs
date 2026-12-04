"""Assemble a test or release APK from an exported game and the shared player."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
android = '{http://schemas.android.com/apk/res/android}'
ET.register_namespace('android', android[1:-1])
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('game', type=Path)
parser.add_argument('output', type=Path)
parser.add_argument('--app-id', required=True)
parser.add_argument('--label', required=True)
parser.add_argument('--library', type=Path, default=ROOT / 'build/android/native/player/libcqj.so')
parser.add_argument('--build-tools', type=Path, required=True)
parser.add_argument('--android-jar', type=Path, required=True)
parser.add_argument('--ndk', type=Path, required=True)
parser.add_argument('--keystore', type=Path, required=True)
parser.add_argument('--alias', required=True)
args = parser.parse_args()
if not re.fullmatch(r'[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+', args.app_id):
    parser.error('invalid Android package name')
elf = args.library.read_bytes()
if elf[:6] != b'\x7fELF\x02\x01' or int.from_bytes(elf[18:20], 'little') != 183:
    parser.error('player must be an arm64 ELF library')
game = args.game.read_bytes()
if len(game) <= 12 or game[:4] not in (b'CQJ1', b'CQJ2') or not 0 < int.from_bytes(game[8:12], 'little') <= len(game)-12:
    parser.error('invalid CQJ game')
args.output.parent.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
    temp = Path(temp)
    manifest = ET.parse(ROOT / 'android/AndroidManifest.xml')
    manifest.getroot().set('package', args.app_id)
    manifest.find('application').set(android+'label', args.label)
    manifest.write(temp/'AndroidManifest.xml', encoding='utf-8', xml_declaration=True)
    base = temp/'base.apk'
    def tool(name, *arguments):
        subprocess.run([str(args.build_tools/name), *map(str, arguments)], check=True)
    tool('aapt2', 'link', '-I', args.android_jar, '--manifest', temp/'AndroidManifest.xml', '-o', base)
    with ZipFile(base, 'a', compression=ZIP_DEFLATED, compresslevel=9) as archive:
        archive.writestr('assets/game.cqj', game)
        archive.writestr('lib/arm64-v8a/libcqj.so', elf)
        for name, source in {
            'Cocos': ROOT/'upstream/cocos-engine/LICENSE.md',
            'QuickJS': ROOT/'native/external/sources/quickjs-ng/LICENSE',
            'Android-NDK': args.ndk/'NOTICE',
        }.items():
            archive.write(source, 'META-INF/licenses/'+name+'.txt')
    tool('zipalign', '-f', '4', base, temp/'aligned.apk')
    password = ['--ks-pass', 'env:CQJ_KS_PASS'] if 'CQJ_KS_PASS' in os.environ else []
    tool('apksigner', 'sign', '--ks', args.keystore, '--ks-key-alias', args.alias, *password,
         '--v4-signing-enabled', 'false', '--out', temp/'signed.apk', temp/'aligned.apk')
    tool('apksigner', 'verify', '--verbose', temp/'signed.apk')
    os.replace(temp/'signed.apk', args.output)
