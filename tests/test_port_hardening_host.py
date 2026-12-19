"""Offline regression for experimental port cancellation/recovery and bilingual UI.

Run with Python 3.9+, Node, and a C++17 compiler. For MSVC, use an x64
Native Tools/Developer shell. CXX may select a compiler executable.
No device, serial port, network, flash, or persistent vehicle settings are used.
"""
from pathlib import Path
import hashlib
import os
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
TESTS = ROOT / 'tests'


def run(command, cwd):
    command = list(map(str, command))
    print('>', subprocess.list2cmdline(command), flush=True)
    result = subprocess.run(command, cwd=cwd, timeout=120)
    print('EXIT', result.returncode, flush=True)
    result.check_returncode()


def compile_fixture(temp, name, compiler):
    source = TESTS / (name + '.cpp')
    executable = temp / (name + ('.exe' if os.name == 'nt' else ''))
    if Path(compiler).name.lower() in ('cl', 'cl.exe'):
        command = [compiler, '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                   '/I' + str(ROOT), '/I' + str(temp), source,
                   '/Fe:' + str(executable), '/Fo:' + str(temp / (name + '.obj'))]
    else:
        command = [compiler, '-std=c++17', '-Wall', '-Wextra', '-pthread',
                   '-I', ROOT, '-I', temp, source, '-o', executable]
    run(command, temp)
    run([executable], temp)


def main():
    compiler = os.environ.get('CXX') or shutil.which('cl.exe') or shutil.which('c++')
    if not compiler:
        raise SystemExit('C++17 compiler unavailable. For MSVC, use an x64 Developer shell; or set CXX.')
    if not shutil.which('node'):
        raise SystemExit('Node is required for the bilingual panel regression.')
    if (TESTS / 'sru_instrumented.h').exists():
        raise SystemExit('Refusing a local file that would shadow the generated scheduling fixture.')
    with tempfile.TemporaryDirectory(prefix='t2-port-hardening-') as directory:
        temp = Path(directory)
        production = (ROOT / 'summon_range_unlock.h').read_bytes()
        text, count = re.subn(
            r'(static esp_err_t sruTransmitLocked\([^\n]*\)\s*\{)',
            r'\1\n  auditBeforeTransmit();', production.decode('utf-8-sig'))
        if count != 1:
            raise RuntimeError('Expected exactly one production transmit definition.')
        # Only the test scheduling hook is inserted; all admission logic remains
        # the production header. Neither a real CAN driver nor hardware is linked.
        (temp / 'sru_instrumented.h').write_text(text, encoding='utf-8')
        print('PRODUCTION_HEADER_SHA256', hashlib.sha256(production).hexdigest(), flush=True)
        compile_fixture(temp, 'test_lighting_hardening', compiler)
        compile_fixture(temp, 'test_summon_range_hardening', compiler)
        run(['node', TESTS / 'test_port_ui_edges.js', ROOT], temp)
    print('PASS 25 targeted host/VM scenarios; this is not hardware or vehicle validation.')


if __name__ == '__main__':
    main()
