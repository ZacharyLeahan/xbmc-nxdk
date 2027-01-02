from pathlib import Path
import os, subprocess as sp, re, concurrent.futures as cf
root=Path("xbox/build/sunshine").resolve()
here=Path(__file__).resolve().parent
sdk=Path(os.environ["XODK_SDK"])/"include"
llvm=Path(os.environ["LLVM_BIN"])
flux=Path(os.environ["FLUX_SOURCE"])
gs=flux/"tools/gs"
out=root/"native"
out.mkdir(exist_ok=True)
m=root/"mbedtls"
c=root/"moon"
op=root/"opus"
flags=["--target=i686-pc-windows-gnu","-march=pentium3","-mstackrealign","-femulated-tls","-U__MINGW32__","-U__MINGW64__","-U_WIN32","-UWIN32","-DXODK=1","-D_XBOX=1","-nostdlibinc","-isystem",sdk,"-isystem",sdk/"stdlib","-isystem",sdk/"stdlib/c","-std=gnu17","-O2","-ffunction-sections","-fdata-sections","-w","-I",here/"compat"]
tls=["-I",m/"include","-I",m/"library","-I",gs,'-DMBEDTLS_CONFIG_FILE="flux_mbedtls.h"']
moon=tls+["-DNO_MSGAPI","-DUSE_MBEDTLS","-DHAS_SOCKLEN_T=1","-DHAS_FCNTL=1","-DHAS_POLL=1","-I",c/"enet/include","-I",c/"nanors","-I",c/"nanors/deps/obl","-I",c/"src"]
jobs=[]
def add(group,files,opts):
    for path in files:
        obj=out/(group+"_"+path.stem+".o")
        jobs.append((path,obj,opts))
add("mb",[f for f in (m/"library").glob("*.c") if f.stem not in ("net_sockets","psa_its_file","timing")],tls)
add("ml",[f for f in (c/"src").glob("*.c") if f.stem not in ("Pairing","ServerIdent")],moon)
add("enet",[c/"enet"/(x+".c") for x in "callbacks compress host list packet peer protocol unix".split()],moon)
add("rs",[c/"nanors/rs.c",c/"nanors/deps/obl/oblas_common.c",c/"nanors/deps/obl/oblas_lite.c"],moon+["-DOBLAS_X"])
for mk,var in (("celt","CELT_SOURCES"),("silk","SILK_SOURCES"),("silk","SILK_SOURCES_FIXED"),("opus","OPUS_SOURCES")):
    txt=(op/(mk+"_sources.mk")).read_text().replace("\\\n"," ")
    files=re.search("^"+var+r"\s*=\s*(.*)$",txt,re.M).group(1).split()
    add(mk,[op/f for f in files],["-DOPUS_BUILD","-DFIXED_POINT","-DDISABLE_FLOAT_API","-DUSE_ALLOCA","-DHAVE_LRINT=0",'-DOPUS_VERSION="1.5.2"',"-I",op/"include","-I",op/"celt","-I",op/"silk","-I",op/"silk/fixed"])
# Adapt the release source in the private build directory. Do not alter Flux.
src=flux/"xbox/src"
def emit(name,text):
    path=out/name
    if not path.exists() or path.read_text()!=text: path.write_text(text)
emit("gs_net.h",(src/"gs_net.h").read_text())
stream=(src/"gs_stream.h").read_text().replace('#include "plat.h"', 'typedef struct PlatPad PlatPad;')
emit("gs_stream.h",stream)
net=(src/"gs_net.c").read_text()
def replace_range(start,end,body):
    global net
    a=net.index(start)
    net=net[:a]+body+net[net.index(end,a):]
replace_range('#include "api.h"','#include <Limelight.h>','#include "control.h"\n')
replace_range('static uint8_t pool[32];','static int rng_up','')
net=net.replace('mbedtls_sha256((uint8_t *)seed, sizeof seed, pool, 0);','')
replace_range('static const char *cover_file','void gs_forget','static void cover_start(void) {}\n')
net=net.replace('SDL_CreateThreadWithStackSize(run, "pc", 256 << 10, NULL)','SDL_CreateThread(run, "pc", NULL)')
net=net.replace('if (gs.running && gs.running != app && !quit_game()) return 0;', 'if (gs.running && gs.running != app) return fail("A different game is running.");')
net=re.sub(r'#ifndef NXDK\n.*?#endif','',net,flags=re.S)
emit("gs_net.c",net)
add("flux",[out/"gs_net.c"],moon+["-DDASH"])
def compile(job):
    src,obj,opts=job
    if obj.exists() and obj.stat().st_mtime>src.stat().st_mtime: return True
    result=sp.run([llvm/"clang",*flags,*opts,"-c",src,"-o",obj],capture_output=True)
    if result.returncode: print(result.stderr.decode(errors="replace"),flush=True)
    return result.returncode==0
with cf.ThreadPoolExecutor(5) as pool:
    ok=list(pool.map(compile,jobs))
print("built",sum(ok),len(jobs))
if not all(ok): raise SystemExit(1)
sp.run([llvm/"llvm-ar","rcs",out/"native.a",*[j[1] for j in jobs]],check=True)
