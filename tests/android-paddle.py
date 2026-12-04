"""Check the installed Ferry Light APK's NativeActivity display and touch path."""
import argparse
import os
import struct
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--adb', default='adb')
parser.add_argument('--serial', default=os.environ.get('ANDROID_SERIAL'))
parser.add_argument('--app-id', default='org.nanocqj.paddle')
args = parser.parse_args()
adb = [args.adb] + (['-s', args.serial] if args.serial else [])


def command(*arguments):
    return subprocess.check_output(adb + list(arguments), timeout=60)


def locate_bar():
    data = command('exec-out', 'screencap')
    width, height, fmt = struct.unpack_from('<III', data)
    # Android's raw screencap header acquired a colorspace field after API 25.
    header = len(data) - 4 * width * height
    if fmt not in (1, 2) or header not in (12, 16):
        raise RuntimeError(f'Unsupported screencap format {fmt}, header {header}')
    xs, ys = [], []
    color = bytes.fromhex('63debf')
    offset = data.find(color, header)
    while offset >= 0:
        if (offset - header) % 4 == 0:
            row, column = divmod((offset - header) // 4, width)
            xs.append(column)
            ys.append(row)
        offset = data.find(color, offset + len(color))
    if len(xs) >= 8:
        return (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, max(xs) - min(xs) + 1


def wait_for_bar(near=None):
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        bar = locate_bar()
        if bar and (near is None or abs(bar[0] - near) < max(4, bar[2] * .12)):
            return bar
        time.sleep(.3)
    raise RuntimeError(f'Could not locate the visible paddle near {near}')


command('shell', 'am', 'force-stop', args.app_id)
print(command('shell', 'am', 'start', '-W', '-n',
              args.app_id + '/android.app.NativeActivity').decode().strip())
before, y, distance = wait_for_bar()
# Drag one displayed paddle width so the target stays inside the game canvas.
target = round(before) - distance
command('shell', 'input', 'swipe', str(round(before)), str(round(y)),
        str(target), str(round(y)), '250')
after, _, _ = wait_for_bar(target)
if after >= before - distance / 2:
    raise RuntimeError(f'Paddle stayed at {before} -> {after}')
print(f'Paddle center moved from {before:g} to {after:g} screen pixels.')
