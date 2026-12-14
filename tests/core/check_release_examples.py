"""Verify the README map, both quick starts and the write policies (GCC, Python 3.10+)."""
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CC = os.environ.get('CC', 'gcc')
CXX = os.environ.get('CXX', 'g++')
CORE = 'yambex mb_frame mb_map mb_register_pipeline mb_bit_pipeline mb_access'.split()
FLAGS = ['-Isrc', '-Wall', '-Wextra', '-Werror']


def blocks(path):
    return re.findall(r'^```c\n(.*?)^```',
                      (ROOT/path).read_text(encoding='utf-8'), re.M | re.S)


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True, timeout=90)


def check(tmp):
    snippets = blocks('README.md')
    if len(snippets) != 2 or snippets[0] != snippets[1]:
        raise ValueError('Different RU/EN README channel maps')
    snippet = snippets[0]
    demo = (ROOT / 'examples/15_channel_map/main.c').read_text(encoding='utf-8')
    if snippet.split('#define NCH', 1)[1].strip() != demo.split('#define NCH', 1)[1].split('/* In-memory')[0].strip():
        raise ValueError('README differs from example 15')
    source = tmp/'channels.c'
    source.write_text(snippet, encoding='utf-8')
    for compiler, mode, std in [(CC, 'c', 'c99'), (CC, 'c', 'c11'), (CXX, 'c++', 'c++11')]:
        run(compiler, *FLAGS, '-x', mode, '-std='+std, '-c', source, '-o', tmp/'map.o')
    master = blocks('docs/ru/01-master-quick-start.md')
    if master != blocks('docs/en/01-master-quick-start.md'):
        raise ValueError('Different Master examples')
    config, program = master
    (tmp/'app_master_config.h').write_text(config, encoding='utf-8')
    (tmp/'first_master.c').write_text(program, encoding='utf-8')
    run(CC, *FLAGS, '-std=c99', '-I'+str(tmp), '-DYAMBEX_MASTER_CONFIG_HEADER=app_master_config.h',
        tmp/'first_master.c', 'src/mb_master.c', 'src/mb_crc.c', '-o', tmp/'master.exe')
    run(tmp/'master.exe')
    run(tmp/'master.exe', 'exception')
    pc = Path('examples/01_minimal_registers/PC')
    objects = []
    for path in [*(Path('src')/(n+'.c') for n in CORE), pc/'pc_example_transport.c']:
        obj = tmp/(path.stem+'.o')
        run(CC, *FLAGS, '-std=c11', '-I'+str(pc), '-c', path, '-o', obj)
        objects.append(obj)
    run(CXX, *FLAGS, '-std=c++11', '-I'+str(pc), pc/'minimal_registers_pc.cpp',
        *objects, '-o', tmp/'slave.exe')
    run(tmp/'slave.exe')
    for policy in ('DIRECT', 'PREVALIDATE', 'BUFFERED'):
        run(CC, *FLAGS, '-O2', '-std=c99', '-Itests/core', '-DMB_WRITE_POLICY=MB_WRITE_POLICY_'+policy,
            *('src/'+module+'.c' for module in CORE), 'tests/core/test_log_stub.c',
            'tests/core/test_write_policy.c', '-o', tmp/'policy.exe')
        run(tmp/'policy.exe')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as directory:
        check(Path(directory))
