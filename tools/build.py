"""Build a self-contained native solver, serially and offline. GNU binutils, Rust and C++17 required."""
from pathlib import Path
import argparse, hashlib, os, shutil, subprocess, tempfile, time
P=Path(__file__).resolve().parents[1]; SRC=P/'src'

def call(args):
    subprocess.run([str(x) for x in args],check=True)

def stamp(files,flags):
    h=hashlib.sha256(str(flags).encode())
    for f in sorted(files):
        h.update(f.name.encode());h.update(f.read_bytes())
    return h.hexdigest()
def build(args):
    work=args.work.resolve();work.mkdir(parents=True,exist_ok=True)
    out=args.output.resolve();out.parent.mkdir(parents=True,exist_ok=True)
    rust=os.environ.get('RUSTC','rustc');cxx=os.environ.get('CXX','g++')
    vers=[subprocess.check_output([x,'--version'],text=True).splitlines()[0] for x in [rust,cxx,'ld','objcopy']]
    cc=[cxx,'-std=c++17','-O3','-DNDEBUG','-march=native','-fPIC','-fno-gnu-unique','-ffunction-sections','-fdata-sections','-include',SRC/'cancellation.hpp']
    if args.asan:cc+=['-O1','-g0','-fsanitize=address,undefined','-fno-omit-frame-pointer']
    if args.no_polls: cc+=['-DRACE_NO_POLLS']
    if args.static_tables:cc+=['-std=c++20','-DRACE_STATIC_TABLES']
    rs=[rust,'--edition=2021','-Copt-level=3','-Ctarget-cpu=native','-Ccodegen-units=1','-Clto=fat','-Cpanic=abort','--cfg','triad_engine','--cfg','method_ufcaplearn','-Adead_code','-Awarnings']
    if args.release_paths or args.source_prefix:
        source_name=args.source_prefix or '/sudoku-race'
        if str(P)!=source_name:
            mapping=str(P)+'='+source_name
            rs+=['--remap-path-prefix',mapping];cc+=['-ffile-prefix-map='+mapping]
    if args.no_polls:rs+=['--cfg','race_no_polls']
    if args.fine:rs+=['--cfg','race_deep_polls'];cc+=['-DRACE_DEEP_POLLS']
    if args.static_cover:
        sources=[P/'tools/emit_cover.cpp',SRC/'challenger/pair_chart_cover.hpp',SRC/'challenger/generic_charts.hpp']
        table_dir=work/('cover-'+stamp(sources,vers)[:16]);table_dir.mkdir(exist_ok=True)
        header=table_dir/'generated_cover.inc'
        if not header.exists():
            exe=table_dir/'emit'
            call([cxx,'-std=c++17','-O3','-I',SRC/'challenger',sources[0],'-o',exe])
            tmp=header.with_suffix('.part')
            with tmp.open('wb') as output:subprocess.run([exe],check=True,stdout=output)
            os.replace(tmp,header)
        cc+=['-DRACE_STATIC_COVER','-I',table_dir]
    objs=[]
    for kernel in ('challenger','old','scalar','tdoku'):
        d=SRC/kernel
        files=[f for f in d.rglob('*') if f.is_file()]
        key=stamp([SRC/'cancellation.hpp',*files],[*vers,*map(str,cc),*map(str,rs),'v2-partial-4' if kernel=='challenger' else 'v2-partial-3'])
        dest=work/(kernel+'-'+key[:16]+'.o')
        if not dest.exists():
            print('Building',kernel,flush=True)
            with tempfile.TemporaryDirectory(dir=work) as tmpname:
                t=Path(tmpname);native=[]
                cpp=sorted(d.glob('*_bridge.cpp')) if kernel!='tdoku' else [d/'entry.cpp',d/'util.cc',d/'solver_dpll_triad_simd.cc']
                for f in cpp:
                    obj=t/(f.stem+'.o');call([*cc,'-I',d,'-c',f,'-o',obj]);native.append(obj)
                if kernel!='tdoku':
                    rlib=t/'libfastdoku.rlib';static=t/'libkernel.a'
                    call([*rs,'--crate-name','fastdoku','--crate-type','rlib',d/'src/lib.rs','-o',rlib])
                    call([*rs,'--crate-name',kernel+'_kernel','--crate-type','staticlib','--extern','fastdoku='+str(rlib),d/'entry.rs','-o',static])
                    native.append(static)
                entry='race_'+kernel
                extras=['count_challenger'] if kernel=='challenger' else []
                raw=t/'kernel.o'
                call(['ld','-r','--gc-sections','-u',entry,*(f'-u{x}' for x in extras),'-o',raw,'--start-group',*native,'--end-group'])
                # Keep the independently compiled kernels' tables, callbacks and Rust symbols private.
                # Undefined external symbols (libc and the common poll routine) retain external linkage.
                cleaned=t/'scoped.o'
                call(['objcopy','--keep-global-symbol='+entry,*('--keep-global-symbol='+x for x in extras),raw,cleaned]);os.replace(cleaned,dest)
        # Resolve COMDAT groups within this kernel before the final link. Identical
        # template names in two source versions may have different implementations.
        scoped=dest.with_suffix('.isolated.o')
        if not scoped.exists():
            provisional=work/(scoped.name+'.part')
            call(['ld','-r','--force-group-allocation',dest,'-o',provisional])
            call(['objcopy','--keep-global-symbol=race_'+kernel,*(['--keep-global-symbol=count_challenger'] if kernel=='challenger' else []),provisional,scoped]);provisional.unlink()
        objs.append(scoped)
    if args.objects_only:return
    front=(P/'variants/queue') if args.queue_experiment else SRC
    cpp=[front/'race.cpp',SRC/'cancellation.cpp',SRC/'verify_codes.cpp']
    if args.testing:cpp += [front/'safety.cpp',SRC/'breed.cpp',P/'oracle.cpp']
    flags=[cxx,'-std=c++17','-O3','-DNDEBUG','-march=native','-pthread','-Wl,--gc-sections','-Wl,-z,noexecstack','-fvisibility=hidden']
    if args.queue_experiment:flags+=['-I',SRC]
    if args.asan:flags+=['-fno-gnu-unique','-fsanitize=address,undefined','-fno-omit-frame-pointer','-g','-no-pie']
    if args.tsan:flags += ['-fsanitize=thread','-g','-fno-omit-frame-pointer','-no-pie']
    if args.testing:flags+=['-DRACE_TESTING']
    if args.no_polls:flags+=['-DRACE_NO_POLLS']
    if args.flavor:flags+=['-DRACE_FLAVOR='+str(args.flavor)]
    temp=work/('link-'+out.name)
    if args.integrated:
        if args.testing or args.queue_experiment:raise ValueError('Use separate kernel/orchestration test builds for testing.')
        align=['-falign-functions='+str(args.front_align)] if args.front_align else []
        isolated=[]
        for folder,entry in [(SRC,'ordinary_entry'),(P/'variants/queue','queue_entry')]:
            obj=work/(entry+'-front.o');partial=work/(entry+'-groups.o');scoped=work/(entry+'-private.o')
            call([*flags,*align,'-I',SRC,'-Dmain='+entry,'-c',folder/'race.cpp','-o',obj])
            call(['ld','-r','--force-group-allocation',obj,'-o',partial])
            symbols=subprocess.check_output(['nm','-g','--defined-only',partial],text=True)
            matches=[line.split()[-1] for line in symbols.splitlines() if entry in line.split()[-1] and line.split()[-2]=='T']
            if len(matches)!=1:raise ValueError((entry,matches))
            call(['objcopy','--keep-global-symbol='+matches[0],partial,scoped]);isolated.append(scoped)
        call([*flags,isolated[0],SRC/'cancellation.cpp',SRC/'verify_codes.cpp',*objs,isolated[1],SRC/'dispatch.cpp',SRC/'independent.cpp','-ldl','-lm','-o',temp])
    else:call([*flags,*cpp,*objs,'-ldl','-lm','-o',temp])
    call(['strip',temp]);shutil.copy2(temp,out)
    print(out,flush=True)
if __name__=='__main__':
    pa=argparse.ArgumentParser();pa.add_argument('--work',type=Path,default=P/'.build');pa.add_argument('--output',type=Path,default=P/'sudoku')
    pa.add_argument('--source-prefix',help='Embed this source root in native compiler diagnostics, independent of the checkout location')
    pa.add_argument('--no-polls',action='store_true');pa.add_argument('--testing',action='store_true');pa.add_argument('--objects-only',action='store_true')
    pa.add_argument('--integrated',action='store_true');pa.add_argument('--front-align',type=int,choices=[0,16,32,64],default=0);pa.add_argument('--queue-experiment',action='store_true');pa.add_argument('--release-paths',action='store_true');pa.add_argument('--asan',action='store_true');pa.add_argument('--tsan',action='store_true');pa.add_argument('--flavor',type=int,default=0);pa.add_argument('--static-tables',action='store_true');pa.add_argument('--static-cover',action='store_true');pa.add_argument('--fine',action='store_true')
    build(pa.parse_args())
