"""Build a self-contained native solver, serially and offline. GNU binutils, Rust and C++17 required."""
from pathlib import Path
from contextlib import nullcontext
import argparse, hashlib, os, re, shutil, subprocess, tempfile, time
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
    pgo=args.pgo
    if args.no_polls and not args.objects_only:
        raise ValueError('--no-polls is for objects-only benchmarks; an executable still needs race cancellation')
    if pgo and args.kernel_lto!='off':raise ValueError('PGO and cross-language LTO were validated separately; do not combine the modes')
    if pgo and (args.asan or args.tsan or args.testing or args.queue_experiment or not args.integrated):
        raise ValueError('PGO requires the normal integrated build without sanitizer/test/queue options')
    prof=args.profile_dir.resolve() if args.profile_dir else None
    if pgo and prof is None:raise ValueError('--pgo requires --profile-dir')
    gcc_pgo=pgo and args.pgo_language in ('both','gcc')
    split_driver=gcc_pgo or args.split_driver
    if args.split_driver and (not args.integrated or args.testing or args.queue_experiment or args.asan or args.tsan):
        raise ValueError('--split-driver requires a standard integrated build')
    rust_pgo=pgo and args.pgo_language in ('both','rust')
    pgo_id=''
    cf=[];rf=[]
    if pgo:
        gcc_data=prof/'gcc'
        if gcc_pgo and 'free software' not in subprocess.check_output([cxx,'--version'],text=True).lower():
            raise ValueError('This PGO recipe requires GNU g++')
        if pgo=='generate':
            if gcc_pgo:gcc_data.mkdir(parents=True,exist_ok=True)
            if rust_pgo:(prof/'rust-raw').mkdir(parents=True,exist_ok=True)
            if gcc_pgo:cf=[f'-fprofile-generate={gcc_data}','-fprofile-update=atomic',f'-fprofile-prefix-path={work}']
            if rust_pgo:rf=[f'-Cprofile-generate={prof/"rust-raw"}']
        else:
            data=sorted(gcc_data.rglob('*.gcda')) if gcc_pgo else []
            rust_data=prof/'rust.profdata'
            if (gcc_pgo and not data) or (rust_pgo and not rust_data.is_file()):
                raise ValueError('Compile and train the instrumented executable first')
            if rust_pgo:data.append(rust_data)
            pgo_id=stamp(data,[])
            if gcc_pgo:cf=[f'-fprofile-use={gcc_data}',f'-fprofile-prefix-path={work}','-Werror=missing-profile','-Werror=coverage-mismatch']
            if rust_pgo:rf=[f'-Cprofile-use={rust_data}','-Cllvm-args=-pgo-warn-missing-function']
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
    cc+=cf;rs+=rf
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
    kcc=list(cc)
    krs=list(rs)
    klink=['ld']
    kcopy='objcopy'
    if args.kernel_lto != 'off':
        if not args.integrated or args.asan or args.tsan:
            raise ValueError('--kernel-lto requires an integrated unsanitized build')
        clang=os.environ.get('KERNEL_CLANGXX','clang++')
        lld=os.environ.get('KERNEL_LLD','ld.lld')
        kcopy=os.environ.get('KERNEL_OBJCOPY','llvm-objcopy')
        clangv=subprocess.check_output([clang,'--version'],text=True).splitlines()[0]
        lldv=subprocess.check_output([lld,'--version'],text=True).splitlines()[0]
        rustv=subprocess.check_output([rust,'-vV'],text=True)
        versions=[re.search(pattern,v) for pattern,v in [(r'clang version (\d+)',clangv),(r'LLD (\d+)',lldv),(r'LLVM version: (\d+)',rustv)]]
        if not all(versions) or len({m.group(1) for m in versions})!=1:
            raise ValueError('Pick the same LLVM major version for Clang, LLD, and rustc')
        copyv=subprocess.check_output([kcopy,'--version'],text=True).splitlines()
        vers.extend([clangv,lldv,rustv,*copyv,args.kernel_lto])
        kcc=[clang,*[a for a in cc[1:] if a!='-fno-gnu-unique'],'--target=x86_64-unknown-linux-gnu','-fconstexpr-steps=30000000','-fno-addrsig']
        klink=[lld,'--threads=1','--lto-O3']
        if args.kernel_lto == 'full':
            kcc+=['-flto=full']
            krs+=['-Clinker-plugin-lto']
    # Keep compiler-experiment controls and existing standalone objects comparable.
    # A production executable links two isolated Challenger copies: only the
    # specialized one removes polls, and only non-racing callers may use it.
    solo_enabled=(not (args.single_core_polls or args.objects_only or args.testing or
                        args.queue_experiment or pgo) and args.kernel_lto=='off')
    objs=[]
    kernels=[('challenger',False),('old',False),('scalar',False),('tdoku',False)]
    if solo_enabled:kernels.append(('challenger',True))
    for kernel,solo in kernels:
        d=SRC/kernel
        object_name='solo-challenger' if solo else kernel
        kernel_cc=[*kcc,'-DRACE_NO_POLLS'] if solo else kcc
        kernel_rs=[*krs,'--cfg','race_no_polls'] if solo else krs
        files=[f for f in d.rglob('*') if f.is_file()]
        key=stamp([SRC/'cancellation.hpp',*files],[*vers,*map(str,kernel_cc),*map(str,kernel_rs),*([pgo_id] if pgo else []),*(klink if args.kernel_lto!='off' else []),'v2-partial-4' if kernel=='challenger' else 'v2-partial-3'])
        dest=work/(object_name+'-'+key[:16]+'.o')
        if not dest.exists():
            print('Building',object_name,flush=True)
            if gcc_pgo:
                stable=work/'profile-objects'/kernel
                stable.mkdir(parents=True,exist_ok=True)
                scratch=nullcontext(stable)
            else:scratch=tempfile.TemporaryDirectory(dir=work)
            with scratch as tmpname:
                t=Path(tmpname);native=[]
                cpp=sorted(d.glob('*_bridge.cpp')) if kernel!='tdoku' else [d/'entry.cpp',d/'util.cc',d/'solver_dpll_triad_simd.cc']
                for f in cpp:
                    obj=t/(f.stem+'.o');call([*kernel_cc,'-I',d,'-c',f,'-o',obj]);native.append(obj)
                if kernel!='tdoku':
                    rlib=t/'libfastdoku.rlib';static=t/'libkernel.a'
                    call([*kernel_rs,'--crate-name','fastdoku','--crate-type','rlib',d/'src/lib.rs','-o',rlib])
                    call([*kernel_rs,'--crate-name',kernel+'_kernel','--crate-type','staticlib','--extern','fastdoku='+str(rlib),d/'entry.rs','-o',static])
                    native.append(static)
                entry='race_'+kernel
                extras=['count_challenger'] if kernel=='challenger' else []
                raw=t/'kernel.o'
                remarks=['--opt-remarks-filename',work/(kernel+'-lto-inline.yml'),'--opt-remarks-passes','inline'] if args.kernel_lto=='full' else []
                call([*klink,*remarks,'-r','--gc-sections','-u',entry,*(f'-u{x}' for x in extras),'-o',raw,'--start-group',*native,'--end-group'])
                # Keep the independently compiled kernels' tables, callbacks and Rust symbols private.
                # Undefined external symbols (libc and the common poll routine) retain external linkage.
                cleaned=t/'scoped.o'
                # GNU objcopy 2.42 rejects some LLD partial ELF files. LLVM objcopy
                # localizes and rewrites them to a form that GNU ld accepts.
                try:
                    call([kcopy,'--keep-global-symbol='+entry,*('--keep-global-symbol='+x for x in extras),raw,cleaned])
                except subprocess.CalledProcessError:
                    if args.kernel_lto != 'off':
                        shutil.copy2(raw,work/(kernel+'-debug-unlocal.o'))
                    raise
                os.replace(cleaned,dest)
        # Resolve COMDAT groups within this kernel before the final link. Identical
        # template names in two source versions may have different implementations.
        scoped=dest.with_suffix('.isolated.o')
        if not scoped.exists():
            provisional=work/(scoped.name+'.part')
            call(['ld','-r','--force-group-allocation',dest,'-o',provisional])
            exports=['--keep-global-symbol=race_'+kernel,*(['--keep-global-symbol=count_challenger'] if kernel=='challenger' else [])]
            if solo:
                # Keep the original names global before renaming. GNU objcopy
                # applies a rename before symbol filtering if given both at once.
                call(['objcopy',*exports,provisional])
                call(['objcopy','--redefine-sym=race_challenger=solve_challenger_solo',
                      '--redefine-sym=count_challenger=count_challenger_solo',provisional,scoped])
            else:
                call(['objcopy',*exports,provisional,scoped])
            provisional.unlink()
        if solo and 'sudoku_race_poll' in subprocess.check_output(['nm','-u',scoped],text=True):
            raise RuntimeError('The solo challenger references a cancellation poll')
        objs.append(scoped)
    if args.objects_only:return
    front=(P/'variants/queue') if args.queue_experiment else SRC
    cpp=[front/'race.cpp',SRC/'cancellation.cpp',SRC/'verify_codes.cpp']
    if args.testing:cpp += [front/'safety.cpp',SRC/'breed.cpp',P/'oracle.cpp']
    flags=[cxx,'-std=c++17','-O3','-DNDEBUG','-march=native','-pthread','-Wl,--gc-sections','-Wl,-z,noexecstack','-fvisibility=hidden']
    if solo_enabled:flags+=['-DSUDOKU_SOLO_CHALLENGER']
    if split_driver:flags+=['-fno-gnu-unique']
    if args.bolt_ready:flags+=['-Wl,--emit-relocs']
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
            call([*flags,*cf,*align,'-I',SRC,'-Dmain='+entry,'-c',folder/'race.cpp','-o',obj])
            call(['ld','-r','--force-group-allocation',obj,'-o',partial])
            symbols=subprocess.check_output(['nm','-g','--defined-only',partial],text=True)
            matches=[line.split()[-1] for line in symbols.splitlines() if entry in line.split()[-1] and line.split()[-2]=='T']
            if len(matches)!=1:raise ValueError((entry,matches))
            call(['objcopy','--keep-global-symbol='+matches[0],partial,scoped]);isolated.append(scoped)
        runtime=[]
        if pgo=='generate' and rust_pgo:
            libdir=Path(subprocess.check_output([rust,'--print','target-libdir'],text=True).strip())
            builtins=list(libdir.glob('libprofiler_builtins-*.rlib'))
            if len(builtins)!=1:raise ValueError('Exactly one Rust profiler_builtins archive must be installed')
            runtime=[P/'tools/profile_runtime.cpp',builtins[0]]
        if split_driver:
            # GCC names profiles after output objects. Split every translation unit
            # and keep the object paths identical for both build phases.
            native=[]
            for f in ['cancellation','verify_codes','dispatch','independent']:
                obj=work/(f+'-driver.o')
                call([*flags,*cf,'-c',SRC/(f+'.cpp'),'-o',obj])
                native.append(obj)
            link=[f'-fprofile-generate={prof/"gcc"}'] if gcc_pgo and pgo=='generate' else []
            call([*flags,*link,isolated[0],*native,*objs,isolated[1],*runtime,'-ldl','-lm','-o',temp])
        else:
            call([*flags,isolated[0],SRC/'cancellation.cpp',SRC/'verify_codes.cpp',*objs,isolated[1],SRC/'dispatch.cpp',SRC/'independent.cpp',*runtime,'-ldl','-lm','-o',temp])
    else:call([*flags,*cpp,*objs,'-ldl','-lm','-o',temp])
    if not args.bolt_ready:call(['strip',temp])
    shutil.copy2(temp,out)
    print(out,flush=True)
if __name__=='__main__':
    pa=argparse.ArgumentParser();pa.add_argument('--work',type=Path,default=P/'.build');pa.add_argument('--output',type=Path,default=P/'sudoku')
    pa.add_argument('--source-prefix',help='Embed this source root in native compiler diagnostics, independent of the checkout location')
    pa.add_argument('--no-polls',action='store_true');pa.add_argument('--testing',action='store_true');pa.add_argument('--objects-only',action='store_true')
    pa.add_argument('--integrated',action='store_true');pa.add_argument('--front-align',type=int,choices=[0,16,32,64],default=0);pa.add_argument('--queue-experiment',action='store_true');pa.add_argument('--release-paths',action='store_true');pa.add_argument('--asan',action='store_true');pa.add_argument('--tsan',action='store_true');pa.add_argument('--flavor',type=int,default=0);pa.add_argument('--static-tables',action='store_true');pa.add_argument('--static-cover',action='store_true');pa.add_argument('--fine',action='store_true')
    pa.add_argument('--split-driver',action='store_true',help='Match GCC PGO link layout without requiring PGO')
    pa.add_argument('--pgo',choices=['generate','use'],help='GCC and Rust profile instrumentation / application')
    pa.add_argument('--pgo-language',choices=['both','gcc','rust'],default='both')
    pa.add_argument('--profile-dir',type=Path,help='PGO profile directory for both phases')
    pa.add_argument('--kernel-lto',choices=['off','control','full'],default='off',
                    help='internal experimental Clang Rust link-time control or LTO (default: GNU kernels)')
    pa.add_argument('--bolt-ready',action='store_true',help='Retain ELF symbols and relocations for optional BOLT processing')
    pa.add_argument('--single-core-polls',action='store_true',
                    help='Use the poll-capable kernel everywhere as a benchmark control')
    build(pa.parse_args())
