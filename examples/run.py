"""Build and run the Yambex host examples. Python 3.10+, GCC/G++ or compatible compilers."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CC = os.environ.get('CC', 'gcc')
CXX = os.environ.get('CXX', 'g++')
SLAVE = ['src/' + n + '.c' for n in ('yambex', 'mb_frame', 'mb_map', 'mb_bit_pipeline', 'mb_register_pipeline', 'mb_access')]
MASTER = ['src/mb_crc.c', 'src/mb_master.c', 'src/mb_master_groups.c']
LINES = 'examples/11_master_integration'
USER = '-DYAMBEX_USER_TYPES_HEADER=yambex_user_types.h'
PROJECT = '-DYAMBEX_PROJECT_CONFIG_HEADER='
def cases():
    cases = {}
    def add(key, files, flags=(), core=SLAVE):
        cases[key] = (core + files, tuple(flags))
    for i in range(1,9):
        key = f'{i:02d}'
        folder = next((ROOT/'examples').glob(key + '_*/PC'))
        files = [p.relative_to(ROOT).as_posix() for p in sorted(folder.glob('*')) if p.suffix in ('.c','.cpp')]
        flags = ['-I' + folder.relative_to(ROOT).as_posix()]
        if i in (2,7):
            flags.append(USER)
        add(key,files,flags)
    d = 'examples/09_custom_function_codes/template'
    add('09',[d+'/custom_functions.c','tests/core/test_custom_functions.c'],
        ['-I'+d]+['-D'+flag+'=' for flag in ('MB_FEATURE_CUSTOM_FUNCTIONS','MB_ENABLE_TCP','MB_FEATURE_FRAME_READER','MB_FEATURE_SERVICE_STATE','MB_SHARED_FRAME_BUFFER')])
    for name in ('minimal','structured'):
        d = 'examples/10_project_generator/'+name
        ext = '.c' if name == 'minimal' else '.cpp'
        prefix = 'generated_'+name+'_'
        files = [d+'/main'+ext,d+'/application'+ext]+[d+'/generated/'+prefix+part+ext for part in ('init','maps')]
        add('10-'+name,files,['-I'+d,'-I'+d+'/generated',PROJECT+prefix+'config.h'])
    add('11',[LINES+'/main.c'],['-I'+LINES,PROJECT+'master_config.h'],MASTER)
    add('11-async',[LINES+'/async_line.c','tests/core/test_async_example.c'],
        ['-I'+LINES]+['-D'+v+'=' for v in ('MB_FEATURE_MASTER','MB_FEATURE_MASTER_RTU','MB_FEATURE_MASTER_GROUPS','MB_FEATURE_EXECUTOR')],
        MASTER+['src/mb_executor.c','src/mb_master_executor.c'])
    d='examples/12_static_map'
    add('12',[d+'/main.c',d+'/device_map.cpp'],['-I'+d,PROJECT+'static_map_config.h'])
    d='examples/13_master_fields'
    add('13',[d+'/main.c'],['-I'+d,'-DYAMBEX_MASTER_CONFIG_HEADER=master_options.h'],MASTER)
    d='examples/14_xmacro'
    add('14',[d+'/main.c'],['-I'+d,PROJECT+'xmacro_config.h'],SLAVE+['src/mb_crc.c'])
    for name in ('minimal_datatypes','multi_instance','structure_array_callbacks'):
        add('pc-'+name,['examples/pc/pc_master_side.c','examples/pc/'+name+'_pc.cpp'],['-Iexamples/pc',USER])
    add('fields',['tests/core/test_field_arrays.c'])
    add('bits',['tests/core/test_bit_fields_and_repeated_rules.c'],['-DMB_FEATURE_POST_WRITE_HOOKS=','-DMB_FEATURE_BROADCAST_RANGES='])
    add('types',['tests/core/test_user_field_arrays.c'],['-Itests/core','-DYAMBEX_USER_TYPES_HEADER=user_types_field_arrays.h','-DMB_LONGEST_TYPE_BYTES=16'])
    add('sync',['examples/reference/mb_sync_patterns.c','tests/core/test_sync_patterns.c'],['-Iexamples/reference'])
    add('15',['examples/15_channel_map/main.c'])
    add('tcp',['examples/reference/mb_sync_patterns.c','examples/reference/mb_tcp_accumulator.c','tests/core/test_reference_integration.c'],['-Iexamples/reference','-DMB_ENABLE_TCP='])
    master_flags=['-DMB_FEATURE_'+name+'=' for name in
                  ('MASTER','MASTER_RTU','MASTER_TCP','MASTER_CUSTOM_FUNCTIONS','MASTER_STATS')]
    add('framer',['tests/core/test_tcp_framer.c'],core=[])
    add('master',['tests/core/test_master.c'],master_flags,MASTER[:2])
    add('groups',['tests/core/test_master_groups.c'],master_flags+[
        '-DMB_FEATURE_MASTER_GROUPS=','-DMB_LONGEST_TYPE_BYTES=16','-Itests/core',
        '-DYAMBEX_USER_TYPES_HEADER=user_types_field_arrays.h'],MASTER)
    add('poll',['tests/core/test_master_services.c'],master_flags+[
        '-DMB_FEATURE_MASTER_GROUPS=','-DMB_FEATURE_EXECUTOR=',
        '-DMB_FEATURE_MASTER_POLL=','-DMB_FEATURE_MASTER_DISCOVERY='],
        MASTER+['src/mb_executor.c','src/mb_master_executor.c',
                'src/mb_master_poll.c','src/mb_master_discovery.c'])
    add('coexist',['tests/core/test_master_coexist.c'],
        master_flags+['-DMB_ENABLE_TCP=','-DMB_FEATURE_EXTERNAL_BUSY='],SLAVE+MASTER[:2])
    return cases

def execute(command):
    subprocess.run(command, cwd=ROOT, timeout=90, check=True, stdin=subprocess.DEVNULL)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('examples',nargs='*',help='IDs from --list. Default: all')
    parser.add_argument('--list',action='store_true',help='List IDs and application files')
    args=parser.parse_args()
    catalog=cases()
    if args.list:
        for key,(files,_) in catalog.items():
            print(key,*(p for p in files if not p.startswith('src/')))
        return 0
    selected=args.examples or list(catalog)
    unknown=set(selected)-set(catalog)
    if unknown:
        parser.error('unknown IDs: '+', '.join(sorted(unknown)))
    failed=[]
    with tempfile.TemporaryDirectory(prefix='yambex-') as tmp:
        cache={}
        for key in selected:
            print('RUN',key,flush=True)
            files,flags=catalog[key]
            objects=[]
            try:
                for path in files:
                    cpp=path.endswith('.cpp')
                    mode=[CXX,'-std=c++11'] if cpp else [CC,'-std=c11']
                    identity=(path,flags)
                    if identity not in cache:
                        obj=Path(tmp)/f'{len(cache)}.o'
                        execute([*mode,'-Wall','-Wextra','-Werror','-Isrc',*flags,'-c',path,'-o',obj])
                        cache[identity]=obj
                    objects.append(cache[identity])
                exe=Path(tmp)/(key+'.exe')
                linker=CXX if any(p.endswith('.cpp') for p in files) else CC
                execute([linker,*objects,'-o',exe])
                execute([exe])
                print('PASS',key,flush=True)
            except (subprocess.CalledProcessError,subprocess.TimeoutExpired,OSError) as exc:
                print('FAIL',key,exc,flush=True)
                failed.append(key)
    print('Passed',len(selected)-len(failed),'of',len(selected))
    return int(bool(failed))

if __name__=='__main__':
    raise SystemExit(main())
