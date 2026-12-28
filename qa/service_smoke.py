from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    flags=[]
    cc,cxx="clang","clang++"
    if os.name=='nt':
        kit=next((root/'native/.cache').glob("llvm-mingw-*"))
        cc,cxx=[kit/'bin'/f"{n}.exe" for n in ('clang','clang++')]
        flags=['--sysroot='+str(root/'qa/.deps'/kit.name),'-static']
    def run(args):
        subprocess.run(args,cwd=tmp,check=True)
    run([cc,*flags,'-c',root/'vendor/miniz.c','-o','miniz.o'])
    run([cxx,*flags,'-std=c++20','-I',root,'-I',root/'vendor',root/'qa/service_fake.cpp','miniz.o','-o','service.exe'])
    run([Path(tmp)/'service.exe'])
    run([cxx,*flags,'-std=c++20',root/'native/console.cpp',root/'native/console_test.cpp','-o','console.exe'])
    run([Path(tmp)/'console.exe'])
