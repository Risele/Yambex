"""Run from the repository root with Windows Python and GCC on PATH."""
import csv
from pathlib import Path
import statistics
import subprocess

root = Path.cwd()
work = root / "build" / "policy-timing"
work.mkdir(parents=True, exist_ok=True)
fixture = (root / "tests/core/test_write_policy_max.c").read_text(encoding="utf-8")
setup = fixture[:fixture.index("static int check(")]
source = work / "timing.c"
source.write_text("#include <windows.h>\n" + setup + r"""
#include <assert.h>

int main(void) {
    MbBase mb;
    MbTableMap map;
    MbTableRefs refs = mbTableRefsInit();
    uint8_t frames[4][256] = {{1,6,0,0,0x60,0}};
    uint16_t length[4];
    unsigned loops[] = {200000, 90000, 12000, 2500};
    LARGE_INTEGER hz, a, b;
    DWORD_PTR allowed, system;
    if (GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system) && allowed)
        SetThreadAffinityMask(GetCurrentThread(), allowed & -allowed);
    assert(QueryPerformanceFrequency(&hz));
    mbTableRefsSetHoldingRegs(&refs, MB_TABLE_ARRAY(g_holdings), NULL, 0, NULL, 0);
    mbTableRefsSetCoils(&refs, MB_TABLE_ARRAY(g_coil_items), NULL, 0, NULL, 0);
    assert(mbBuildMap(&map, &refs) == 0);
    assert(mbInit(&mb, 1, g_output, sizeof(g_output), send_response, NULL, NULL) == 0);
    mbBindMap(&mb, &map);
    length[0]=append_crc(frames[0],6);
    make_max_fc16(frames[1]); frames[1][5]=8; frames[1][6]=16;
    length[1]=append_crc(frames[1],23);
    length[2]=make_max_fc16(frames[2]);
    length[3]=make_max_fc15(frames[3]);
    for(unsigned c=0;c<4;++c) {
        for(unsigned j=0;j<600;++j) mbProcessFrame(&mb,frames[c],length[c]);
        assert(g_tx_len==8 && g_tx[1]==frames[c][1]);
        assert(QueryPerformanceCounter(&a));
        for(unsigned j=0;j<loops[c];++j) mbProcessFrame(&mb,frames[c],length[c]);
        assert(QueryPerformanceCounter(&b));
        assert(g_tx_len==8 && g_tx[1]==frames[c][1]);
        if(c<3) {
            unsigned last=(c==0?0:(c==1?7:122));
            assert(g_registers[last]==0x6000+last);
        } else {
            assert(g_coils[1967]==1 && g_coils[1]==0);
        }
        printf("%.6f\n", (b.QuadPart-a.QuadPart)*1e6/hz.QuadPart/loops[c]);
    }
    return 0;
}
""", encoding="utf-8")
modules = ['yambex', 'mb_frame', 'mb_map', 'mb_register_pipeline', 'mb_bit_pipeline', 'mb_access']
policies = ['DIRECT','PREVALIDATE','BUFFERED']
cases = ['FC06_1','FC16_8','FC16_123','FC15_1968']
for p in policies:
    subprocess.run(['gcc','-std=c99','-O2','-Isrc','-DMB_WRITE_POLICY=MB_WRITE_POLICY_'+p,
                    source,*['src/'+m+'.c' for m in modules],'-o',work/(p+'.exe')],check=True)
results = {p:[] for p in policies}
with (work/'samples.csv').open('w',newline='') as f:
    writer=csv.writer(f)
    writer.writerow(['round','policy',*cases])
    for n in range(9):
        for p in policies[n%3:]+policies[:n%3]:
            vals=list(map(float,subprocess.check_output([work/(p+'.exe')],text=True).splitlines()))
            results[p].append(vals)
            writer.writerow([n+1,p,*vals])
for i,case in enumerate(cases):
    med=[statistics.median(r[i] for r in results[p]) for p in policies]
    print(case,*(round(x,3) for x in med),'buffered/direct',round(med[2]/med[0],3))
