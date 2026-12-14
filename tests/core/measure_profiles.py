"""Link Cortex-M4 probes with IAR. Run from a checkout or unpacked kit, Python 3.10+."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[2]
SLAVE = "yambex mb_frame mb_map mb_register_pipeline mb_bit_pipeline mb_access mb_crc"
MASTER = "mb_master mb_crc"
RTU = "MB_FEATURE_MASTER MB_FEATURE_MASTER_RTU"
BOTH = RTU + " MB_FEATURE_MASTER_TCP"
FC03 = " ".join(f"MB_MASTER_DISABLE_FC{fc}" for fc in "01 02 04 05 06 15 16".split())
GROUPS = BOTH + " MB_FEATURE_MASTER_GROUPS"
EXEC = GROUPS + " MB_FEATURE_EXECUTOR"
POLL = EXEC + " MB_FEATURE_MASTER_POLL"
BUFFERED = "MB_WRITE_POLICY=MB_WRITE_POLICY_BUFFERED"
PROFILES = {
    "empty": "",
    "holding": "MB_DISABLE_INPUT_REGS MB_DISABLE_COILS MB_DISABLE_DISCRETE_INPUTS",
    "slave": "MB_WRITE_POLICY=MB_WRITE_POLICY_DIRECT",
    "prevalidate": "MB_WRITE_POLICY=MB_WRITE_POLICY_PREVALIDATE",
    "buffered": BUFFERED,
    "slave_tcp_rtu": "MB_ENABLE_TCP",
    "master_rtu03": RTU + " " + FC03,
    "master_tcp03": "MB_FEATURE_MASTER MB_FEATURE_MASTER_TCP " + FC03,
    "master_rtu": RTU,
    "master": BOTH,
    "groups": GROUPS,
    "executor": EXEC,
    "poller": POLL,
    "combined": POLL + " MB_ENABLE_TCP " + BUFFERED,
}
FLAGS = ["--cpu=Cortex-M4", "--endian=little", "-e", "-On", "-DNDEBUG", "--warnings_are_errors"]
ICF = """define memory mem with size = 4G;
define region ROM = mem:[from 0x08000000 size 1M];
define region RAM = mem:[from 0x20000000 size 128K];
place in ROM { readonly };
place in RAM { readwrite };
do not initialize { readwrite };
"""


def sections(path):
    data = path.read_bytes()
    if data[:6] != b'\x7fELF\x01\x01':
        raise ValueError(f"Expected ELF32 LE: {path}")
    offset = struct.unpack_from('<I', data, 32)[0]
    step, count, table = struct.unpack_from('<HHH', data, 46)
    rows = [struct.unpack_from('<10I', data, offset + i*step) for i in range(count)]
    names = data[rows[table][4]:][:rows[table][5]]
    for pos, kind, flags, _, start, size, *_ in rows:
        label = names[pos:names.index(b'\0', pos)].decode('ascii')
        yield label, flags, size, data[start:start+size] if kind != 8 else b''


def measure(cc, src, dest, name, defs):
    dest.mkdir(exist_ok=True, parents=True)
    symbols, modules, types, headers = [], [], ['void *'], []
    def add(files, keep, sizes, header):
        modules.extend(files.split())
        symbols.extend(keep.split())
        types.extend(sizes.split())
        headers.append(header)
    if name in ('holding', 'slave', 'prevalidate', 'buffered', 'slave_tcp_rtu', 'combined'):
        add(SLAVE, 'mbInit mbBuildMap mbBindMap mbProcessFrame',
            'MbBase MbTableMap MbHoldingRegItem', 'yambex')
        if name != 'holding':
            types.append('MbCoilItem')
    if 'MB_FEATURE_MASTER' in defs:
        add(MASTER, 'mbMasterInit mbMasterStart mbMasterStartPdu mbMasterGetTx mbMasterOnTx '
            'mbMasterOnRtuRx mbMasterOnTcpFrame mbMasterRetainsTcpFrame mbMasterPoll '
            'mbMasterCancel mbMasterOnTransportReady mbMasterTakeResult mbMasterReleaseResult '
            'mbMasterFunctionEnabled', 'MbMaster MbMasterResult', 'yambex_master')
    if 'MB_FEATURE_MASTER_GROUPS' in defs:
        add('mb_master_groups', 'mbMasterGroupPrepare mbMasterGroupBegin '
            'mbMasterGroupStartNext mbMasterGroupPoll mbMasterGroupCancel mbMasterProfileGroup',
            'MbMasterGroupRun MbMasterGroupPart', 'yambex_master_groups')
    if 'MB_FEATURE_EXECUTOR' in defs:
        add('mb_master_executor mb_executor', 'mbMasterGroupProtocol mbExecutorInit mbExecutorSubmit '
            'mbExecutorPoll mbExecutorEvent mbExecutorCancelActive mbExecutorDrain',
            'MbExecutor MbMasterGroupJob', 'yambex_master_executor')
    if 'MB_FEATURE_MASTER_POLL' in defs:
        add('mb_master_poll', 'mbMasterPollerInit mbMasterPollerStep mbMasterPollerComplete mbMasterPollerRequest',
            'MbMasterPoller MbPollTask', 'yambex_master_poll')
    flags = [*FLAGS, '-I'+str(src), *['-D'+d+('' if '=' in d else '=') for d in defs.split()]]
    def run(*cmd):
        subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    (dest/'entry.c').write_text('void entry(void) {}\n', encoding='ascii')
    (dest/'probe.icf').write_text(ICF, encoding='ascii')
    sizes = [f'sizeof({t})' for t in types]
    if BUFFERED in defs:
        sizes.append('MB_WRITE_TRANSACTION_WINDOW_BYTES')
        types.append('window_in_MbBase')
    code = ''.join(f'#include "{h}.h"\n' for h in headers)
    code += '__root const unsigned int sizes[]={' + ','.join(sizes) + '};\n'
    (dest/'sizes.c').write_text(code, encoding='ascii')
    run(cc, dest/'sizes.c', *flags, '-o', dest/'sizes.o')
    raw = next(x for key, _, _, x in sections(dest/'sizes.o') if key == '.rodata')
    values = struct.unpack('<'+'I'*len(types), raw)
    objects = []
    for source in [dest/'entry.c', *(src/(m+'.c') for m in dict.fromkeys(modules))]:
        obj = dest/(source.stem+'.o')
        run(cc, source, *flags, '-o', obj)
        objects.append(obj)
    run(cc.with_name('ilinkarm.exe'), *objects, '--entry', 'entry',
        *[a for s in symbols for a in ('--keep', s)], '--config', dest/'probe.icf',
        '--map', dest/'probe.map', '-o', dest/'probe.elf')
    report = (dest/'probe.map').read_text(encoding='utf-8-sig')
    def amount(category):
        match = re.search(r"([\d']+) bytes of " + category + r" memory", report)
        return int(match[1].replace("'", "")) if match else 0
    code_bytes = amount(r'readonly\s+code')
    const_bytes = amount(r'readonly\s+data')
    ram = amount(r'readwrite\s+data')
    allocated = [(k, n) for k, f, n, _ in sections(dest/'probe.elf') if f & 2]
    if ram or sum(n for k, n in allocated) != code_bytes + const_bytes:
        raise ValueError('Check initialized data or ELF/map mismatch in '+name)
    return dict(defines=defs.split(), keep=symbols, modules=list(dict.fromkeys(modules)),
                code=code_bytes, rodata=const_bytes, static_ram=ram, sections=allocated,
                sizes=dict(zip(types, values)), flash=code_bytes+const_bytes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--iar', required=True, type=Path)
    parser.add_argument('--src', type=Path, default=ROOT/'src')
    parser.add_argument('--out', type=Path, default=ROOT/'build/profiles')
    parser.add_argument('profiles', nargs='*')
    parser.add_argument('--size', action='store_true', help='Use -Ohz instead of -On')
    args = parser.parse_args()
    if args.size:
        FLAGS[FLAGS.index('-On')] = '-Ohz'
    cc, src = args.iar.resolve(), args.src.resolve()
    tree = {p.relative_to(src).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(src.rglob('*')) if p.is_file()}
    sha = hashlib.sha256(json.dumps(tree, sort_keys=True).encode()).hexdigest()
    result = dict(compiler=subprocess.check_output([cc, '--version'], text=True).strip(),
                  flags=FLAGS, src_sha256=sha, profiles={})
    rows = result['profiles']
    for name in dict.fromkeys(['empty', *(args.profiles or PROFILES)]):
        try:
            row = measure(cc, src, args.out/name, name, PROFILES[name])
        except subprocess.CalledProcessError as err:
            print(err.output.decode(errors='replace'))
            raise
        rows[name] = row
        row['delta_flash'] = row['flash']-rows['empty']['flash']
        print(name, row['delta_flash'], row['sizes'], flush=True)
    (args.out/'profiles.json').write_text(json.dumps(result, indent=2)+'\n', encoding='ascii')


if __name__ == '__main__':
    main()
