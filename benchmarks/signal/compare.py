"""Compare logical CPU frames in a real browser and the native Release player."""
import argparse
from pathlib import Path
import re
import statistics
import subprocess

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--chrome', required=True, help='Chromium or Chrome Headless Shell binary')
parser.add_argument('--chrome-arg', action='append', default=[])
parser.add_argument('--native', type=Path, default=root/'build/host/native/player/cqj-frame-bench')
parser.add_argument('--runs', type=int, default=7)
args = parser.parse_args()
if args.runs < 1:
    parser.error('--runs must be positive')

page = Path(__file__).with_name('index.html').resolve().as_uri() + '?bench'
commands = {
    'H5': [args.chrome, '--headless', '--disable-dev-shm-usage', *args.chrome_arg, '--dump-dom', page],
    'native': [args.native, root/'examples/exports/signal.cqj'],
}
samples = {name: [] for name in commands}
checksum = None
print(subprocess.check_output([args.chrome,'--version'],text=True).strip(), flush=True)
for run in range(args.runs):
    order = ['native','H5'] if run % 2 == 0 else ['H5','native']
    for name in order:
        output = subprocess.run(commands[name], capture_output=True, text=True, timeout=90)
        match = re.search(r'checksum=(\d+) batch_us_per_frame_p50=([\d.]+) p95=([\d.]+)',output.stdout)
        if output.returncode or not match:
            raise RuntimeError(name + ' failed: ' + output.stderr[-3000:])
        digest, p50, p95 = match.groups()
        if checksum is not None and digest != checksum:
            raise RuntimeError(f'Frame checksums differ: {checksum} vs {digest}')
        checksum = digest
        samples[name].append((float(p50),float(p95)))
        print(run+1,name,match[0],flush=True)
for name, values in samples.items():
    p50, p95 = zip(*values)
    print(f'{name} median across runs, batch us/frame: P50 {statistics.median(p50):.2f}, '
          f'P95 {statistics.median(p95):.2f}')
