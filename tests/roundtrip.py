from pathlib import Path
from subprocess import run
import sys
from tempfile import TemporaryDirectory

compiler, player = sys.argv[1:]
with TemporaryDirectory() as directory:
    source = Path(directory) / "test.js"
    binary = source.with_suffix(".jsc")
    source.write_text('console.log("ok")')
    run([compiler, source, binary], check=True)
    source.write_text("if (6 * 7 !== 42) throw Error('arithmetic')")
    run([compiler, source, binary], check=True)
    run([player, binary], check=True)
    previous = binary.read_bytes()
    source.write_text("if (")
    assert run([compiler, source, binary]).returncode != 0
    assert binary.read_bytes() == previous
    source.write_text("throw Error('intentional')")
    run([compiler, source, binary], check=True)
    assert run([player, binary]).returncode != 0
